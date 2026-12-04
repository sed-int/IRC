#include <cassert>
#include <iostream>
#include "IrcMessageParser.hpp"

int main()
{
    IrcMessageParser parser;
    auto first = parser.Parse(":sender privmsg #room :hello  ");
    assert(first && first->GetPrefix() == "sender");
    assert(first->GetCommand() == "PRIVMSG");
    assert(first->GetParameters() == std::vector<std::string>{"#room"});
    assert(first->GetTrailing() == ":hello  ");
    Message copy = *first;
    first.reset();
    assert(copy.GetCommand() == "PRIVMSG" && copy.GetTrailing() == ":hello  ");
    assert(copy.GetParameters() == std::vector<std::string>{"#room"});
    Message assigned;
    assigned = copy;
    Message moved = std::move(assigned);
    assert(moved.GetPrefix() == "sender" && moved.GetParameters()[0] == "#room");
    assert(moved.GetMessage() == "#room :hello  ");
    assert(moved.GetRawMessageData() == ":sender privmsg #room :hello  ");
    auto next = parser.Parse("PING token");
    assert(next && next->GetParameters() == std::vector<std::string>{"token"});
    assert(next->GetPrefix().empty() && next->GetTrailing().empty());
    for (const char* invalid : {"", " ", " PING token", ":sender", ":sender  PING", ":sender :bad"})
        assert(!parser.Parse(invalid));
    for (const char* token : {"token", "token ", "token  ", "", " ", "a :b  c"}) {
        const std::string line = std::string("PONG :") + token;
        const auto parsed = parser.Parse(line);
        assert(parsed && parsed->GetTrailing() == std::string(":") + token);
    }
    const auto spaced = parser.Parse("join  #one,#two   key1,key2  ");
    assert(spaced && spaced->GetCommand() == "JOIN");
    assert((spaced->GetParameters() == std::vector<std::string>{"#one,#two", "key1,key2"}));
    const auto bare = parser.Parse("CAP");
    assert(bare && bare->GetMessage().empty() && bare->GetParameters().empty());
    auto owned = parser.Parse(std::string("PRIVMSG alice :temporary input"));
    assert(owned && owned->GetTrailing() == ":temporary input");
    const std::string highByte = std::string("x") + char(0xff);
    const auto ascii = parser.Parse(highByte);
    assert(ascii && ascii->GetCommand() == std::string("X") + char(0xff));
    std::cout << "owning stateless IRC parser tests passed\n";
}
