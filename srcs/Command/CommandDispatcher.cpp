#include "CommandDispatcher.hpp"
#include "ICommand.hpp"
#include "Message.hpp"

void CommandDispatcher::Register(const std::string& name, ICommand& command)
{ mCommands[name] = &command; }

bool CommandDispatcher::Dispatch(const CommandContext& context)
{
    std::map<std::string, ICommand*>::iterator it = mCommands.find(context.message.GetCommand());
    if (it == mCommands.end()) return false;
    it->second->Execute(context);
    return true;
}
