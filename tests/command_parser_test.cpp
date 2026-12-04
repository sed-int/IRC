#include <cassert>
#include <iostream>
#include <limits>
#include "CommandParser.hpp"
#include "IrcMessageParser.hpp"

Message line(const char* text) { return *IrcMessageParser{}.Parse(text); }

int main()
{
    using namespace Protocol;
    auto join = DecodeJoin(line("JOIN #one,,#two, first,,third,"));
    assert(!join.missing && join.targets.size() == 4);
    assert(join.targets[0].name == "#one" && join.targets[0].key == "first");
    assert(!join.targets[1].validName && join.targets[1].key.empty());
    assert(join.targets[2].name == "#two" && join.targets[2].key == "third");
    assert(!join.targets[3].validName);
    assert(DecodeJoin(line("JOIN #one first ignored")).targets[0].key.empty());
    assert(DecodeJoin(line("JOIN :#one")).missing); // Keep the current middle/trailing distinction.
    auto part = DecodePart(line("PART ,#one,,"));
    assert((part.channels == std::vector<std::string>{"", "#one", ""}));
    auto kick = DecodeKick(line("KICK #one ,bob,, :reason  "));
    assert(!kick.missing && kick.channel == "#one");
    assert((kick.nicknames == std::vector<std::string>{"", "bob", ""}));
    assert(kick.reason == ":reason  ");
    auto privmsg = DecodePrivmsg(line("PRIVMSG ,bob,, :body"));
    assert((privmsg.targets == std::vector<std::string>{"", "bob", ""}));
    assert(privmsg.body == ":body");
    assert(!DecodeNick(line("NICK #bad")).validName);
    assert(DecodeNick(line("NICK good")).nickname == "good");
    assert(!DecodePass(line("PASS :secret")).password);
    assert(DecodePass(line("PASS secret ignored")).password == "secret");
    assert(DecodeUser(line("USER name host address :Real Name")).hostAddress == "address");
    assert(DecodeUser(line("USER name host")).missing);
    assert(DecodeInvite(line("INVITE bob #one")).channel == "#one");
    assert(DecodeInvite(line("INVITE bob")).missing);
    assert(DecodeTopic(line("TOPIC #one")).topic.empty());
    assert(DecodeTopic(line("TOPIC #one :")).topic == ":");
    assert(DecodePing(line("PING first :second")).token == "first");
    assert(DecodePing(line("PING :")).token == "");
    assert(!DecodePing(line("PING")).token);
    assert(DecodePong(line("PONG server :token  ")).token == "token  ");
    assert(DecodePong(line("PONG server token")).token == "token");
    assert(DecodeQuit(line("QUIT :bye  ")).reason == ":bye  ");

    assert(DecodeMode(line("MODE")).missing);
    assert(DecodeMode(line("MODE #one")).query);
    assert(!DecodeMode(line("MODE alice +i")).channelTarget);
    auto mode = DecodeMode(line("MODE #one +iklo key +02 bob extra"));
    assert(mode.syntaxError == ModeSyntaxError::None && mode.operations.size() == 4);
    assert(mode.operations[0].mode == "+i" && mode.operations[0].argument.empty());
    assert(mode.operations[1].argument == "key");
    assert(mode.operations[2].limit == 2 && mode.operations[2].argument == "+02");
    assert(mode.operations[3].argument == "bob");
    mode = DecodeMode(line("MODE #one -oo missing bob"));
    assert(mode.operations[0].argument == "missing" && mode.operations[1].argument == "bob");
    mode = DecodeMode(line("MODE #one -ko bob"));
    assert(mode.operations[0].argument.empty() && mode.operations[1].argument == "bob");
    assert(DecodeMode(line("MODE #one +i-t")).unknownMode == '-');
    assert(DecodeMode(line("MODE #one i")).syntaxError == ModeSyntaxError::InvalidSign);
    assert(DecodeMode(line("MODE #one +")).operations.empty());
    mode = DecodeMode(line("MODE #one +ol bob"));
    assert(mode.operations[0].error == ModeArgumentError::None);
    assert(mode.operations[1].error == ModeArgumentError::Missing);
    for (const char* invalid : {"0", "-1", "4294967296", "2x", "18446744073709551616"}) {
        auto parsed = IrcMessageParser{}.Parse(std::string("MODE #one +l ") + invalid);
        assert(DecodeMode(*parsed).operations[0].error == ModeArgumentError::InvalidLimit);
    }
    assert(DecodeMode(line("MODE #one +l 4294967295")).operations[0].limit
           == std::numeric_limits<unsigned int>::max());
    std::cout << "typed command argument parser tests passed\n";
}
