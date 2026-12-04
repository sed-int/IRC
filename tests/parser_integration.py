#!/usr/bin/env python3
"""Wire compatibility for the parser/service boundary; reuse the TCP harness."""
import unittest
import integration


class ParserTests(integration.ServerTests):
    def test_error_priority_before_registration(self):
        guest = self.client()
        for command, code in [('JOIN', 451), ('KICK', 451), ('MODE', 461),
                              ('PART', 461), ('PRIVMSG', 461), ('INVITE', 461),
                              ('TOPIC', 461), ('PING', 461), ('PASS', 461)]:
            guest.send(command)
            line = guest.expect(' %d ' % code)
            self.assertIn((' %d ' % code).encode(), line, (command, line))
        guest.send('MODE #room +z')
        guest.expect(' 451 ')

    def test_mode_validation_order_and_no_partial_changes(self):
        bob = self.client('bob')
        self.alice.join('#room')
        bob.join('#room')
        bob.send('MODE #room +z')
        bob.expect(' 472 ')
        bob.send('MODE #room +l invalid')
        bob.expect(' 482 ')
        self.alice.send('MODE #room -io')
        self.alice.expect('Invite only mode is not set')
        self.alice.send('MODE #room +il 0')
        self.alice.expect(' 461 ')
        carol = self.client('carol')
        carol.join('#room')  # +i must not have been applied.
        self.alice.send('MODE #room +i-t')
        self.alice.expect(' 472 ')
        self.alice.send('MODE #room +')
        self.alice.send('PING still-alive')
        self.alice.expect('still-alive')

    def test_join_keys_and_list_partial_success(self):
        self.alice.join('#one')
        self.alice.join('#two')
        for room, key in [('#one', 'first'), ('#two', 'second')]:
            self.alice.send('MODE ' + room + ' +k ' + key)
            self.alice.expect('has set mode +k')
        bob = self.client('bob')
        bob.send('JOIN #one,#two wrong,second')
        bob.expect(' 475 bob #one ')
        bob.expect(' 366 bob #two ')
        bob.send('JOIN invalid,#one, ,first,')
        bob.expect(' 476 bob invalid ')
        bob.expect(' 366 bob #one ')
        bob.expect(' 476 bob  ')

    def test_list_empty_entries_and_part_stop(self):
        bob = self.client('bob')
        self.alice.send('PRIVMSG ,bob,, :exact  ')
        line = bob.expect('PRIVMSG bob :exact')
        self.assertTrue(line.endswith(b':exact  '))
        self.alice.join('#one')
        self.alice.join('#two')
        self.alice.send('PART #one,#missing,#two')
        self.alice.expect('PART :#one')
        self.alice.expect(' 403 ')
        self.alice.send('TOPIC #two :still joined')
        self.alice.expect('TOPIC #two :still joined')
        self.alice.send('PART #two,')
        self.alice.expect('PART :#two')
        self.alice.send('PING barrier')
        self.alice.expect('barrier')
        self.assertFalse(any(b' 403 alice  ' in line for line in self.alice.observed))

    def test_mode_numeric_boundaries(self):
        self.alice.join('#room')
        for value in ('0', '-1', '4294967296', '2x'):
            self.alice.send('MODE #room +l ' + value)
            self.alice.expect('Invalid parameter value for +l')
        for value in ('+02', '4294967295'):
            self.alice.send('MODE #room +l ' + value)
            self.alice.expect('has set mode +l ' + value)

    def test_prefix_cannot_spoof_sender_and_empty_topic(self):
        bob = self.client('bob')
        self.alice.send(':bob PRIVMSG bob :real sender')
        line = bob.expect('PRIVMSG bob :real sender')
        self.assertTrue(line.startswith(b':alice!'))
        self.alice.join('#room')
        self.alice.send('TOPIC #room :')
        self.alice.expect('TOPIC #room :')
        self.alice.send('TOPIC #room')
        self.alice.expect(' 332 alice #room :')

    def test_missing_mode_target_does_not_reuse_argument(self):
        bob = self.client('bob')
        self.alice.join('#room')
        bob.join('#room')
        self.alice.send('MODE #room +o bob')
        self.alice.expect('has given channel operator status to bob')
        self.alice.send('MODE #room -oo missing bob')
        self.alice.expect(' 401 alice missing ')
        self.alice.expect('has taken channel operator status to bob')
        bob.send('MODE #room +i')
        bob.expect(' 482 ')


if __name__ == '__main__':
    # Run only these cases, not the inherited base suite a second time.
    import sys
    names = [name for name in ParserTests.__dict__ if name.startswith('test_')]
    if '--characterize' in sys.argv:
        names.remove('test_missing_mode_target_does_not_reuse_argument')
    result = unittest.TextTestRunner(verbosity=2).run(
        unittest.TestSuite(ParserTests(name) for name in names))
    sys.exit(not result.wasSuccessful())
