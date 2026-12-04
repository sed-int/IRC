#include "PrivmsgCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

PrivmsgCommand::PrivmsgCommand(ChatService& chat)
    : mChat(chat) {}

void PrivmsgCommand::Execute(const CommandContext& context)
{
    mChat.Privmsg(context.userId, context.message.GetParameters(), context.message.GetTrailing());
}
