#include "PartCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

PartCommand::PartCommand(ChatService& chat)
    : mChat(chat) {}

void PartCommand::Execute(const CommandContext& context)
{
    mChat.Part(context.userId, Protocol::DecodePart(context.message));
}
