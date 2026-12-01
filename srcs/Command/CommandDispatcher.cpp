#include "CommandDispatcher.hpp"
#include "ICommand.hpp"
#include "Message.hpp"

void CommandDispatcher::Register(const std::string& name, ICommand& command)
{ mCommands[name] = &command; }

bool CommandDispatcher::Dispatch(const Message& message)
{
    std::map<std::string, ICommand*>::iterator it = mCommands.find(message.GetCommand());
    if (it == mCommands.end()) return false;
    it->second->Execute(message);
    return true;
}
