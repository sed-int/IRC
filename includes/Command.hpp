#ifndef COMMAND_HPP
#define COMMAND_HPP
#include <map>
#include <string>
class Message;
struct CommandContext;
class Command
{
public:
    typedef void (*CommandFunction)(const Message&, CommandContext&);
    static void RegisterCommand(const std::string& name, CommandFunction function);
    static bool ExecuteCommand(const Message& message, CommandContext& context);
private:
    static std::map<std::string, CommandFunction> mHookList;
};
#endif
