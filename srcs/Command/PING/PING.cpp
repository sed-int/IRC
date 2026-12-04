#include "PingCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

PingCommand::PingCommand(ChatService& chat)
    : mChat(chat) {}

void PingCommand::Execute(const CommandContext& context)
{
    mChat.Ping(context.userId, Protocol::DecodePing(context.message));
}
