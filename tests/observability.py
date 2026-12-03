#!/usr/bin/env python3
"""Check observable startup and logging behavior through the real server CLI."""
import os
from pathlib import Path
import runpy
import signal
import socket
import subprocess
import sys
import tempfile
import time
import unittest

BINARY = os.path.abspath(sys.argv.pop(1))
saved = sys.argv[:]
sys.argv = ['integration.py', BINARY]
Client = runpy.run_path(str(Path(__file__).with_name('integration.py')))['Client']
sys.argv = saved


class ObservabilityTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='irc-observe-')
        self.root = Path(self.temp.name)
        self.process = None
        self.clients = []
        self.stdout = (self.root / 'stdout.txt').open('w+')
        self.stderr = (self.root / 'stderr.txt').open('w+')
        self.log = self.root / 'server.log'

    def tearDown(self):
        for client in self.clients:
            client.close()
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=4)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.stdout.close()
        self.stderr.close()
        self.temp.cleanup()

    def output(self, stream):
        stream.flush()
        stream.seek(0)
        return stream.read()

    def start(self, *options, log_file=None):
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            self.port = probe.getsockname()[1]
        env = os.environ.copy()
        env['NO_COLOR'] = '1'
        self.process = subprocess.Popen([
            BINARY, str(self.port), 'server-secret-marker', '--log-file',
            str(log_file or self.log), *options
        ], cwd=self.root, stdout=self.stdout, stderr=self.stderr, env=env)
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                self.fail(self.output(self.stderr))
            try:
                return self.client()
            except ConnectionRefusedError:
                time.sleep(0.02)
        self.fail('Server did not start')

    def client(self):
        client = Client(self.port)
        self.clients.append(client)
        return client

    def register(self, client, nick):
        client.send('PASS server-secret-marker\r\nNICK ' + nick + '\r\nUSER ' + nick + ' 0 * :Real Name')
        client.expect(' 001 ' + nick)

    def stop(self):
        self.process.send_signal(signal.SIGTERM)
        self.assertEqual(self.process.wait(timeout=4), 0)

    def test_help_and_version_do_not_create_logs(self):
        for flag in ['--help', '--version']:
            result = subprocess.run([BINARY, flag], cwd=self.root, capture_output=True, text=True, timeout=4)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(result.stdout)
        self.assertIn('Build UTC:', result.stdout)
        self.assertFalse((self.root / 'logs').exists())

    def test_banner_and_dual_logs_hide_credentials_and_chat(self):
        alice = self.start('--dev')
        alice.send('PASS wrong-secret-marker')
        alice.expect(' 464 ')
        self.register(alice, 'alice')
        bob = self.client()
        self.register(bob, 'bob')
        alice.join('#private')
        alice.send('MODE #private +k channel-secret-marker')
        alice.expect('has set mode +k')
        bob.join('#private channel-secret-marker')
        alice.send('PRIVMSG #private :private-message-marker')
        bob.expect('private-message-marker')
        alice.send('UNKNOWN unknown-payload-marker')
        alice.send('PING barrier')
        alice.expect('PONG')
        self.stop()
        stdout = self.output(self.stdout)
        file = self.log.read_text()
        for text in [stdout, file]:
            for event in ['server_started', 'connection_opened', 'request_received',
                          'auth_failed', 'auth_completed', 'unknown_command',
                          'connection_closed', 'server_stopped']:
                self.assertIn('event="' + event + '"', text)
            for secret in ['server-secret-marker', 'wrong-secret-marker', 'channel-secret-marker',
                           'private-message-marker', 'unknown-payload-marker']:
                self.assertNotIn(secret, text)
            self.assertNotIn('\x1b', text)
            self.assertIn('[debug]', text)
        for field in ['FT IRC', 'Version', 'Build UTC', 'developer', str(self.port), str(self.log)]:
            self.assertIn(field, stdout)
        self.assertNotIn('FT IRC / Internet Relay Chat', file)
        self.assertEqual(file.count('event="auth_completed"'), 2)
        self.assertEqual(self.output(self.stderr), '')

    def test_explicit_level_overrides_dev_and_banner_can_be_disabled(self):
        client = self.start('--dev', '--log-level', 'warn', '--no-banner')
        client.send('PASS wrong-secret-marker')
        client.expect(' 464 ')
        self.stop()
        stdout = self.output(self.stdout)
        file = self.log.read_text()
        self.assertNotIn('FT IRC', stdout)
        for text in [stdout, file]:
            self.assertIn('auth_failed', text)
            self.assertNotIn('[info]', text)
            self.assertNotIn('[debug]', text)

    def test_file_rotation_keeps_requested_backups(self):
        client = self.start('--log-max-size', '512', '--log-backups', '2', '--no-banner')
        self.register(client, 'alice')
        for i in range(40):
            client.send('PING ' + str(i))
            client.expect('PONG')
        self.stop()
        self.assertTrue((self.root / 'server.1.log').exists())
        self.assertTrue((self.root / 'server.2.log').exists())
        self.assertFalse((self.root / 'server.3.log').exists())
        self.assertIn('server_stopped', self.log.read_text())

    def test_bind_exception_is_logged_and_reported(self):
        self.start('--no-banner')
        file = self.root / 'failed.log'
        result = subprocess.run([BINARY, str(self.port), 'secret', '--log-file', str(file)],
                                cwd=self.root, capture_output=True, text=True, timeout=4)
        self.assertEqual(result.returncode, 1)
        self.assertIn('Bind failed', result.stderr)
        self.assertIn('server_error', file.read_text())
        self.assertIn('Bind failed', file.read_text())
        self.assertIn('operation="Bind failed"', file.read_text())
        self.assertRegex(file.read_text(), r'fd="\d+"')
        self.assertNotIn('errno="n/a"', file.read_text())
        self.assertNotIn('FT IRC', result.stdout)

    def test_initial_log_file_failure_prevents_startup(self):
        result = subprocess.run([BINARY, '0', 'secret', '--log-file', str(self.root)],
                                cwd=self.root, capture_output=True, text=True, timeout=4)
        self.assertEqual(result.returncode, 1)
        self.assertTrue(result.stderr)
        self.assertNotIn('server_started', result.stdout)

    def test_startup_diagnostic_escapes_control_characters(self):
        path = self.root / 'bad\n\x1b[31m-path'
        path.mkdir()
        result = subprocess.run([BINARY, '0', 'secret', '--log-file', str(path)],
                                cwd=self.root, capture_output=True, timeout=4)
        self.assertEqual(result.returncode, 1)
        self.assertNotIn(b'\x1b', result.stderr)
        self.assertEqual(result.stderr.count(b'\n'), 1)
        self.assertIn(b'bad\\x0a\\x1b[31m-path', result.stderr)

    @unittest.skipUnless(sys.platform.startswith('linux'), '/dev/full is a Linux failure fixture')
    def test_runtime_file_sink_failure_keeps_stdout_and_server_alive(self):
        client = self.start('--no-banner', log_file='/dev/full')
        self.register(client, 'alice')
        client.send('PING alive')
        client.expect('PONG')
        self.stop()
        self.assertIn('server_started', self.output(self.stdout))
        self.assertIn('LOG ERROR', self.output(self.stderr))


if __name__ == '__main__':
    unittest.main()
