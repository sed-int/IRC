#include "InviteCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

InviteCommand::InviteCommand(ChatService& chat)
    : mChat(chat) {}

void InviteCommand::Execute(const CommandContext& context)
{
    mChat.Invite(context.userId, Protocol::DecodeInvite(context.message));
}
