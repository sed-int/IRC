#include "ModeCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

ModeCommand::ModeCommand(ChatService& chat)
    : mChat(chat) {}

void ModeCommand::Execute(const CommandContext& context)
{
    mChat.Mode(context.userId, Protocol::DecodeMode(context.message));
}
