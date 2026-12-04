#include "KickCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

KickCommand::KickCommand(ChatService& chat)
    : mChat(chat) {}

void KickCommand::Execute(const CommandContext& context)
{
    mChat.Kick(context.userId, Protocol::DecodeKick(context.message));
}
