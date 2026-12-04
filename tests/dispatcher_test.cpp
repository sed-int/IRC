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
    virtual void Execute(const CommandContext&) { ++calls; }
};

int main()
{
    CountingCommand join, other;
    Message message;
    message.command = "JOIN";
    {
        CommandDispatcher first, second;
        first.Register("JOIN", join);
        second.Register("JOIN", other);
        assert(first.Dispatch(CommandContext{1, message}));
        assert(join.calls == 1 && other.calls == 0);
        assert(second.Dispatch(CommandContext{1, message}));
        assert(other.calls == 1);
        message.command = "UNKNOWN";
        assert(!first.Dispatch(CommandContext{1, message}));
        assert(join.calls == 1);
    }
    join.Execute(CommandContext{1, message}); // Registry did not destroy the borrowed object.
    assert(join.calls == 2);
    std::cout << "dispatcher tests passed\n";
}
