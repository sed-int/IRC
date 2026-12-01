#!/usr/bin/env python3
"""Exercise the server over real TCP connections using only the standard library."""
import os
import signal
import socket
import subprocess
import sys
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
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            self.port = probe.getsockname()[1]
        self.process = subprocess.Popen([BINARY, str(self.port), 'secret'],
                                        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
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
        attempt = subprocess.run([BINARY, str(self.port), 'secret'], capture_output=True, timeout=3)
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


if __name__ == '__main__':
    unittest.main()
