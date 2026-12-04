#include "InviteCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

InviteCommand::InviteCommand(ChatService& chat)
    : mChat(chat) {}

void InviteCommand::Execute(const CommandContext& context)
{
    mChat.Invite(context.userId, context.message.GetParameters());
}
