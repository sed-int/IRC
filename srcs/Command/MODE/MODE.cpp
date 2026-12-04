#include "ModeCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

ModeCommand::ModeCommand(ChatService& chat)
    : mChat(chat) {}

void ModeCommand::Execute(const CommandContext& context)
{
    mChat.Mode(context.userId, context.message.GetParameters());
}
