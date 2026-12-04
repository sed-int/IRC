#include "JoinCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

JoinCommand::JoinCommand(ChatService& chat)
    : mChat(chat) {}

void JoinCommand::Execute(const CommandContext& context)
{
    mChat.Join(context.userId, Protocol::DecodeJoin(context.message));
}
