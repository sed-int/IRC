#include <cassert>
#include <iostream>
#include "ICommand.hpp"
#include "CommandDispatcher.hpp"
#include "Message.hpp"

class CountingCommand : public ICommand
{
public:
    int calls;
    CountingCommand() : calls(0) {}
    virtual void Execute(const Message&) { ++calls; }
};

int main()
{
    for (const char* token : {"token", "token ", "token  ", "", " "}) {
        Message parsed;
        std::string raw = std::string("PONG :") + token;
        assert(parsed.ParseMessage(1, raw));
        assert(parsed.GetTrailing() == std::string(":") + token);
    }
    CountingCommand join, other;
    Message message;
    message.GetCommand() = "JOIN";
    {
        CommandDispatcher first, second;
        first.Register("JOIN", join);
        second.Register("JOIN", other);
        assert(first.Dispatch(message));
        assert(join.calls == 1 && other.calls == 0);
        assert(second.Dispatch(message));
        assert(other.calls == 1);
        message.GetCommand() = "UNKNOWN";
        assert(!first.Dispatch(message));
        assert(join.calls == 1);
    }
    join.Execute(message); // Registry did not destroy the borrowed object.
    assert(join.calls == 2);
    std::cout << "dispatcher tests passed\n";
}
