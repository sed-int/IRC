#!/usr/bin/env python3
"""Check configurable registration, heartbeat and PASS policy over TCP."""
import os
from pathlib import Path
import runpy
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


class ConnectionTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='irc-policy-')
        self.root = Path(self.temp.name)
        self.clients = []
        self.process = None

    def tearDown(self):
        for client in self.clients:
            client.close()
        if self.process:
            if self.process.poll() is None:
                self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
            error = self.process.stderr.read()
            self.process.stderr.close()
            self.assertEqual(self.process.returncode, 0, error)
            self.assertFalse(error)
        self.temp.cleanup()

    def start(self, *args, config=None):
        if config is not None:
            (self.root / 'ircserv.toml').write_text(config)
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            self.port = probe.getsockname()[1]
        self.process = subprocess.Popen([BINARY, str(self.port), 'secret', '--no-banner', *args],
                                        cwd=self.root, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                self.fail(self.process.stderr.read().decode())
            try:
                return self.client()
            except ConnectionRefusedError:
                time.sleep(.01)
        self.fail('Server did not start')

    def client(self, nick=None):
        client = Client(self.port)
        self.clients.append(client)
        if nick:
            client.register(nick)
        return client

    def eof(self, client, timeout=3):
        client.socket.settimeout(timeout)
        while client.socket.recv(4096):
            pass

    def test_file_registration_deadline_and_cli_override(self):
        client = self.start('--registration-timeout', '2', config='[connection]\nregistration_timeout=1\n')
        good = self.client('good')
        started = time.monotonic()
        self.eof(client)
        self.assertGreaterEqual(time.monotonic() - started, 1.7)
        good.send('PING alive')
        good.expect('PONG')

    def test_matching_pong_rearms_heartbeat_and_colon_ping_works(self):
        client = self.start('--ping-interval', '1', '--pong-timeout', '2')
        client.register('alice')
        first = client.expect('PING :').split(b':')[-1].decode()
        client.send('PONG :' + first)
        second = client.expect('PING :').split(b':')[-1].decode()
        self.assertNotEqual(first, second)
        client.send('PONG server :' + second)
        client.send('PING :colon-token')
        client.expect('colon-token')
        client.expect('PING :')

    def test_wrong_pong_and_other_commands_do_not_extend_deadline(self):
        client = self.start('--ping-interval', '1', '--pong-timeout', '1')
        client.register('alice')
        client.expect('PING :')
        started = time.monotonic()
        client.send('PONG wrong\r\nPING activity')
        client.expect('PONG')
        self.eof(client)
        self.assertLess(time.monotonic() - started, 2.5)

    def test_no_pong_closes_connection(self):
        client = self.start('--ping-interval', '1', '--pong-timeout', '1')
        client.register('alice')
        client.expect('PING :')
        self.eof(client)

    def test_pass_limit_flushes_error_and_blocks_pipelined_registration(self):
        client = self.start()
        client.send('PASS wrong\r\nPASS wrong\r\nPASS wrong\r\nPASS secret\r\nNICK bypass\r\nUSER bypass 0 * :Bypass')
        for _ in range(3):
            client.expect(' 464 ')
        client.expect('ERROR :')
        self.eof(client)
        self.assertNotIn(b' 001 ', b'\n'.join(client.observed) + client.pending)

    def test_missing_and_duplicate_pass_do_not_count_as_bad_passwords(self):
        client = self.start('--max-pass-failures', '1')
        client.send('PASS')
        client.expect(' 461 ')
        client.send('PASS secret\r\nPASS wrong')
        client.expect(' 462 ')
        client.send('NICK alice\r\nUSER alice 0 * :Alice')
        client.expect(' 001 ')

    def test_pass_limit_flushes_error_after_client_write_half_close(self):
        client = self.start('--max-pass-failures', '1')
        client.send('PASS wrong')
        client.socket.shutdown(socket.SHUT_WR)
        client.expect(' 464 ')
        client.expect('ERROR :')
        self.eof(client)

    def test_ip_ban_survives_reconnect_then_expires_without_killing_registered_users(self):
        good = self.start(config='[connection]\nmax_pass_failures=1\nip_max_pass_failures=2\npass_failure_window=5\nip_ban_time=1\n')
        good.register('good')
        for _ in range(2):
            bad = self.client()
            bad.send('PASS wrong')
            bad.expect(' 464 ')
            bad.expect('ERROR :')
            self.eof(bad)
        blocked = self.client()
        self.eof(blocked)
        good.send('PING unaffected')
        good.expect('PONG')
        time.sleep(1.1)
        self.client('afterban')


if __name__ == '__main__':
    unittest.main()
