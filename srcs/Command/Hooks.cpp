#include "hooks.hpp"
#include "CommandContext.hpp"
#include "ChatService.hpp"
#include "Server.hpp"
#include "Message.hpp"

void HookFunctionCap(const Message& message, CommandContext& context)
{
    context.chat.Cap(message.GetUserId());
}

void HookFunctionInvite(const Message& message, CommandContext& context)
{
    context.chat.Invite(message.GetUserId(), message.GetParameters());
}

void HookFunctionJoin(const Message& message, CommandContext& context)
{
    context.chat.Join(message.GetUserId(), message.GetParameters());
}

void HookFunctionKick(const Message& message, CommandContext& context)
{
    context.chat.Kick(message.GetUserId(), message.GetParameters(), message.GetTrailing());
}

void HookFunctionMode(const Message& message, CommandContext& context)
{
    context.chat.Mode(message.GetUserId(), message.GetParameters());
}

void HookFunctionNick(const Message& message, CommandContext& context)
{
    context.chat.Nick(message.GetUserId(), message.GetParameters());
    if (context.chat.IsUserAuthorized(message.GetUserId()))
        context.server.AuthorizeUser(message.GetUserId());
}

void HookFunctionPart(const Message& message, CommandContext& context)
{
    context.chat.Part(message.GetUserId(), message.GetParameters());
}

void HookFunctionPass(const Message& message, CommandContext& context)
{
    context.chat.Pass(message.GetUserId(), message.GetParameters(), context.server.GetServerPassword());
    if (context.chat.IsUserAuthorized(message.GetUserId()))
        context.server.AuthorizeUser(message.GetUserId());
}

void HookFunctionPing(const Message& message, CommandContext& context)
{
    context.chat.Ping(message.GetUserId(), message.GetParameters());
}

void HookFunctionPrivmsg(const Message& message, CommandContext& context)
{
    context.chat.Privmsg(message.GetUserId(), message.GetParameters(), message.GetTrailing());
}

void HookFunctionQuit(const Message& message, CommandContext& context)
{
    context.chat.SendQuit(message.GetUserId(), message.GetTrailing());
    context.server.DisconnectUser(message.GetUserId());
}

void HookFunctionTopic(const Message& message, CommandContext& context)
{
    context.chat.Topic(message.GetUserId(), message.GetParameters(), message.GetTrailing());
}

void HookFunctionUser(const Message& message, CommandContext& context)
{
    context.chat.User(message.GetUserId(), message.GetParameters());
    if (context.chat.IsUserAuthorized(message.GetUserId()))
        context.server.AuthorizeUser(message.GetUserId());
}
