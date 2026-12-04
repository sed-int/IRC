#include "PrivmsgCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

PrivmsgCommand::PrivmsgCommand(ChatService& chat)
    : mChat(chat) {}

void PrivmsgCommand::Execute(const CommandContext& context)
{
    mChat.Privmsg(context.userId, Protocol::DecodePrivmsg(context.message));
}
