#include "KickCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

KickCommand::KickCommand(ChatService& chat)
    : mChat(chat) {}

void KickCommand::Execute(const CommandContext& context)
{
    mChat.Kick(context.userId, context.message.GetParameters(), context.message.GetTrailing());
}
