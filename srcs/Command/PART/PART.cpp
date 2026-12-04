#include "PartCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

PartCommand::PartCommand(ChatService& chat)
    : mChat(chat) {}

void PartCommand::Execute(const CommandContext& context)
{
    mChat.Part(context.userId, context.message.GetParameters());
}
