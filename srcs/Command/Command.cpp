#include "Command.hpp"
#include "Message.hpp"
#include "CommandContext.hpp"

std::map<std::string, Command::CommandFunction> Command::mHookList;

void Command::RegisterCommand(const std::string& name, CommandFunction function)
{ mHookList[name] = function; }

bool Command::ExecuteCommand(const Message& message, CommandContext& context)
{
    std::map<std::string, CommandFunction>::iterator it = mHookList.find(message.GetCommand());
    if (it == mHookList.end()) return true;
    it->second(message, context);
    return false;
}
