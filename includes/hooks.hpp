#ifndef HOOKS_HPP
#define HOOKS_HPP
class Message;
struct CommandContext;
void HookFunctionCap(const Message& message, CommandContext& context);
void HookFunctionInvite(const Message& message, CommandContext& context);
void HookFunctionJoin(const Message& message, CommandContext& context);
void HookFunctionKick(const Message& message, CommandContext& context);
void HookFunctionMode(const Message& message, CommandContext& context);
void HookFunctionNick(const Message& message, CommandContext& context);
void HookFunctionPart(const Message& message, CommandContext& context);
void HookFunctionPass(const Message& message, CommandContext& context);
void HookFunctionPing(const Message& message, CommandContext& context);
void HookFunctionPrivmsg(const Message& message, CommandContext& context);
void HookFunctionQuit(const Message& message, CommandContext& context);
void HookFunctionTopic(const Message& message, CommandContext& context);
void HookFunctionUser(const Message& message, CommandContext& context);
#endif
