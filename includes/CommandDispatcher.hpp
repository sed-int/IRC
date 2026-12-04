#ifndef COMMANDDISPATCHER_HPP
#define COMMANDDISPATCHER_HPP
#include <map>
#include <string>
class ICommand;
struct CommandContext;
class CommandDispatcher
{
public:
    CommandDispatcher() {}
    // Borrows command; its owner must outlive dispatch operations.
    void Register(const std::string& name, ICommand& command);
    bool Dispatch(const CommandContext& context);
private:
    std::map<std::string, ICommand*> mCommands;
    CommandDispatcher(const CommandDispatcher&);
    CommandDispatcher& operator=(const CommandDispatcher&);
};
#endif
