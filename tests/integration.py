#!/usr/bin/env python3
"""Exercise the server over real TCP connections using only the standard library."""
import os
import select
import signal
import socket
import subprocess
import sys
import threading
import tempfile
import time
import unittest

BINARY = os.path.abspath(sys.argv.pop(1))


class Client:
    def __init__(self, port):
        self.socket = socket.create_connection(('127.0.0.1', port), timeout=2)
        self.pending = b''
        self.observed = []

    def send(self, text):
        self.socket.sendall(text.encode() + b'\r\n')

    def expect(self, text):
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            while b'\r\n' in self.pending:
                line, self.pending = self.pending.split(b'\r\n', 1)
                self.observed.append(line)
                if text in line.decode(errors='replace'):
                    return line
            self.socket.settimeout(max(0.01, deadline - time.monotonic()))
            data = self.socket.recv(4096)
            if not data:
                raise AssertionError('Connection closed waiting for ' + text)
            self.pending += data
        raise AssertionError('No reply containing ' + text)

    def register(self, nick):
        self.send('PASS secret\r\nNICK ' + nick + '\r\nUSER ' + nick + ' 0 * :' + nick)
        self.expect(' 001 ' + nick + ' ')

    def join(self, channel):
        self.send('JOIN ' + channel)
        self.expect(' 366 ')

    def close(self):
        self.socket.close()


class ServerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='irc-integration-')
        self.addCleanup(self.temp.cleanup)
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            self.port = probe.getsockname()[1]
        self.process = subprocess.Popen([BINARY, str(self.port), 'secret', '--registration-timeout', '2'],
                                        cwd=self.temp.name, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        self.clients = []
        deadline = time.monotonic() + 3
        while True:
            if self.process.poll() is not None:
                self.fail(self.process.stderr.read().decode())
            try:
                self.alice = self.client('alice')
                break
            except ConnectionRefusedError:
                if time.monotonic() > deadline:
                    raise
                time.sleep(0.02)

    def tearDown(self):
        for client in self.clients:
            client.close()
        if self.process.poll() is None:
            self.process.send_signal(signal.SIGINT)
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
                self.fail('Server did not shut down')
        errors = self.process.stderr.read().decode()
        self.process.stderr.close()
        self.assertEqual(errors, '')
        self.assertGreaterEqual(self.process.returncode, 0, 'Server crashed')

    def client(self, nick=None):
        client = Client(self.port)
        self.clients.append(client)
        if nick:
            client.register(nick)
        return client

    def test_lf_registration_and_capability_reply(self):
        client = self.client()
        client.socket.sendall(b'PASS secret\nNICK bob\nUSER bob host localhost\nCAP LS\n')
        client.expect(' 001 bob ')
        client.expect('CAP * LS :None')
        client.socket.sendall(b'PING :lf-token\n')
        self.assertTrue(client.expect('PONG').endswith(b' lf-token'))

    def test_mixed_line_endings_preserve_command_payloads(self):
        self.alice.socket.sendall(b'PING :first\nPING :second\r\nPING :third  \n')
        for token in (b'first', b'second', b'third  '):
            self.assertTrue(self.alice.expect('PONG').endswith(b' ' + token))
        bob = self.client('bob')
        # Only the CR belonging to CRLF is removed; other CRs remain invalid output.
        self.alice.socket.sendall(b'PRIVMSG bob :keep\rcarriage\n'
                                 b'PRIVMSG bob :extra-cr\r\r\n'
                                 b'PRIVMSG bob :valid  \n')
        self.assertTrue(bob.expect('PRIVMSG bob :valid').endswith(b':valid  '))
        self.assertFalse(any(b'carriage' in line or b'extra-cr' in line
                             for line in bob.observed))

    def test_fragmented_lines_wait_for_lf(self):
        for ending in (b'\n', b'\r\n'):
            with self.subTest(ending=ending):
                self.alice.socket.sendall(b'PING :frag')
                self.assertFalse(select.select([self.alice.socket], [], [], 0.1)[0])
                self.alice.socket.sendall(b'mented' + ending[:-1])
                self.assertFalse(select.select([self.alice.socket], [], [], 0.1)[0])
                self.alice.socket.sendall(ending[-1:] + b'PING :next\n')
                self.assertTrue(self.alice.expect('PONG').endswith(b' fragmented'))
                self.assertTrue(self.alice.expect('PONG').endswith(b' next'))

    def test_blank_lines_and_lf_quit_do_not_dispatch_later_commands(self):
        bob = self.client('bob')
        bob.socket.sendall(b'\n\r\nPING :after-blanks\n')
        self.assertTrue(bob.expect('PONG').endswith(b' after-blanks'))
        bob.socket.sendall(b'QUIT :bye\nPRIVMSG alice :must-not-arrive\r\n')
        self.assertEqual(bob.socket.recv(4096), b'')
        self.alice.send('PING barrier')
        self.alice.expect('PONG')
        self.assertFalse(any(b'must-not-arrive' in line for line in self.alice.observed))

    def test_line_length_limit_excludes_either_terminator(self):
        for index, ending in enumerate((b'\n', b'\r\n')):
            with self.subTest(ending=ending):
                client = self.client('limit' + str(index))
                # Preserve the existing 512-byte payload limit for both endings.
                token = b'x' * 506
                client.socket.sendall(b'PING :' + token + ending)
                self.assertTrue(client.expect('PONG').endswith(b' ' + token))
                client.socket.sendall(b'PING :' + token + b'x' + ending)
                self.assertEqual(client.socket.recv(4096), b'')

    def test_registration_and_ping(self):
        client = self.client()
        client.send('PASS wrong')
        client.expect(' 464 ')
        client.register('bob')
        client.send('PING hello')
        client.expect('PONG')
        duplicate = self.client()
        duplicate.send('NICK alice')
        duplicate.expect(' 433 ')

    def test_channel_and_private_messages(self):
        bob = self.client('bob')
        self.alice.join('#room')
        bob.join('#room')
        self.alice.send('PRIVMSG #room :channel-message')
        bob.expect('PRIVMSG #room :channel-message')
        bob.send('PRIVMSG alice :private-message')
        self.alice.expect('PRIVMSG alice :private-message')
        bob.send('PART #room')
        self.alice.expect('PART :#room')

    def test_operator_commands(self):
        bob = self.client('bob')
        self.alice.join('#room')
        self.alice.send('MODE #room +i')
        self.alice.expect('has set mode +i')
        bob.send('JOIN #room')
        bob.expect(' 473 ')
        self.alice.send('INVITE bob #room')
        bob.expect('INVITE')
        bob.join('#room')
        self.alice.send('TOPIC #room :a topic')
        bob.expect('TOPIC')
        self.alice.send('MODE #room +o bob')
        self.alice.expect('has given channel operator status to bob')
        self.alice.send('KICK #room bob :test')
        bob.expect('KICK #room bob :test')

    def test_channel_key_limit_and_topic_permissions(self):
        bob = self.client('bob')
        self.alice.join('#room')
        self.alice.send('MODE #room +k channelpass')
        self.alice.expect('has set mode +k')
        bob.send('JOIN #room wrong')
        bob.expect(' 475 ')
        self.alice.send('MODE #room +l 1')
        self.alice.expect('has set mode +l')
        bob.send('JOIN #room channelpass')
        bob.expect(' 471 ')
        self.alice.send('MODE #room +l 2')
        self.alice.expect('has set mode +l')
        bob.join('#room channelpass')
        self.alice.send('MODE #room +t')
        self.alice.expect('has set mode +t')
        bob.send('TOPIC #room :not-allowed')
        bob.expect(' 482 ')
        self.alice.send('TOPIC #room :operator-topic')
        bob.expect('TOPIC #room :operator-topic')

    def test_multi_channel_quit_is_sent_once(self):
        bob = self.client('bob')
        for channel in ('#one', '#two'):
            self.alice.join(channel)
            bob.join(channel)
        bob.send('QUIT :both-channels')
        self.alice.expect('QUIT :both-channels')
        self.alice.send('PING barrier')
        self.alice.expect('PONG')
        self.assertEqual(sum(b'QUIT :both-channels' in line for line in self.alice.observed), 1)

    def test_capability_reply(self):
        self.alice.send('CAP LS')
        self.alice.expect('CAP * LS :None')

    def test_quit_and_nickname_reuse(self):
        bob = self.client('bob')
        self.alice.join('#room')
        bob.join('#room')
        bob.send('QUIT :leaving')
        self.alice.expect('QUIT :leaving')
        self.client('bob')

    def test_missing_command_arguments_do_not_stop_server(self):
        self.alice.send('KICK')
        self.alice.expect(' 461 ')
        self.alice.send('PING alive')
        self.alice.expect('PONG')

    def test_quit_ignores_following_buffered_commands(self):
        bob = self.client('bob')
        self.alice.join('#room')
        bob.join('#room')
        bob.send('QUIT :bye\r\nPRIVMSG #room :must-not-arrive')
        self.alice.expect('QUIT :bye')
        self.alice.send('PING alive')
        self.alice.expect('PONG')
        self.assertFalse(any(b'must-not-arrive' in line for line in self.alice.observed))

    def test_quit_immediately_followed_by_eof(self):
        bob = self.client('bob')
        self.alice.join('#room')
        bob.join('#room')
        bob.send('QUIT :last-message')
        bob.close()
        self.alice.expect('QUIT :last-message')

    def test_rapid_connection_reuse(self):
        for number in range(25):
            client = self.client('guest' + str(number))
            client.send('QUIT :done')
            client.close()
        self.alice.send('PING alive')
        self.alice.expect('PONG')

    def test_busy_port_fails_without_stopping_existing_server(self):
        attempt = subprocess.run([BINARY, str(self.port), 'secret', '--log-file', 'failed.log'],
                                 cwd=self.temp.name, capture_output=True, timeout=3)
        self.assertEqual(attempt.returncode, 1)
        self.assertIn(b'Bind failed', attempt.stderr)
        self.alice.send('PING alive')
        self.alice.expect('PONG')

    def test_abrupt_disconnect(self):
        bob = self.client('bob')
        self.alice.join('#room')
        bob.join('#room')
        bob.close()
        # Allow the EOF event to be processed before reusing the nickname.
        time.sleep(0.1)
        self.client('bob')
        self.alice.send('PING still-alive')
        self.alice.expect('PONG')

    def test_authentication_deadlines_and_cancelled_connection(self):
        # Closed unauthenticated connections must not expire a later occupant.
        previous = self.client()
        previous.close()
        replacement = self.client('replacement')
        idle = self.client()
        active = self.client()
        started = time.monotonic()
        waiting = {idle.socket, active.socket}
        while waiting and time.monotonic() - started < 4:
            if active.socket in waiting:
                try:
                    active.send('PING unregistered')
                except (BrokenPipeError, ConnectionResetError):
                    pass  # Observe closure below, just as for the idle client.
            readable, _, _ = select.select(list(waiting), [], [], 0.05)
            for connection in readable:
                try:
                    data = connection.recv(4096)
                except ConnectionResetError:
                    data = b''
                if not data:
                    self.assertGreaterEqual(time.monotonic() - started, 1.8)
                    waiting.remove(connection)
        self.assertFalse(waiting, 'Unauthenticated connections did not expire')
        for registered in (replacement, self.alice):
            registered.send('PING survived-deadline')
            registered.expect('PONG')

    def test_slow_receiver_gets_all_messages_in_order(self):
        bob = self.client('bob')
        bob.socket.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 65536)
        self.alice.join('#slow')
        bob.join('#slow')
        payloads = [('%05d: ' % i) + 'x' * 380 for i in range(12000)]
        # Pause bob while several MB accumulate, exceeding usual send buffers.
        self.alice.socket.settimeout(10)
        self.alice.send('\r\n'.join('PRIVMSG #slow :' + text for text in payloads))
        self.alice.send('PING queued')
        self.alice.expect('PONG')
        for text in payloads:
            bob.expect('PRIVMSG #slow :' + text)
        bob.send('PING drained')
        bob.expect('PONG')
        delivered = [line.split(b'PRIVMSG #slow :', 1)[1].decode()
                     for line in bob.observed
                     if line.startswith(b':alice!') and b'PRIVMSG #slow :' in line]
        self.assertEqual(len(delivered), len(payloads))
        for index, text in enumerate(delivered):
            self.assertEqual(text, payloads[index], 'message %d' % index)

    def test_disconnect_discards_pending_output_before_reuse(self):
        bob = self.client('bob')
        self.alice.join('#reuse')
        bob.join('#reuse')
        self.alice.send('\r\n'.join('PRIVMSG bob :old-connection-only' for _ in range(200)))
        self.alice.send('PING output-queued')
        self.alice.expect('PONG')
        bob.send('QUIT :leaving')
        bob.socket.shutdown(socket.SHUT_WR)
        self.alice.expect('QUIT :leaving')
        bob.close()
        replacement = self.client('bob')
        replacement.send('PING fresh')
        replacement.expect('fresh')
        self.assertFalse(any(b'old-connection-only' in line for line in replacement.observed))

    def test_sigterm_exits_cleanly(self):
        self.alice.send('PING before-stop')
        self.alice.expect('PONG')
        self.process.send_signal(signal.SIGTERM)
        self.assertEqual(self.process.wait(timeout=3), 0)

    def test_sigint_exits_during_incoming_traffic(self):
        started = threading.Event()
        finished = threading.Event()

        def send_traffic():
            try:
                while not finished.is_set():
                    self.alice.send('\r\n'.join(['PING busy'] * 128))
                    started.set()
            except OSError:
                pass  # Server closure or a bounded socket timeout ends the sender.

        worker = threading.Thread(target=send_traffic)
        worker.start()
        try:
            self.assertTrue(started.wait(2), 'Traffic did not start')
            self.process.send_signal(signal.SIGINT)
            self.assertEqual(self.process.wait(timeout=3), 0)
        finally:
            finished.set()
            worker.join(timeout=4)
            self.assertFalse(worker.is_alive(), 'Traffic sender did not stop')


if __name__ == '__main__':
    unittest.main()
