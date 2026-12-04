#include "JoinCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

JoinCommand::JoinCommand(ChatService& chat)
    : mChat(chat) {}

void JoinCommand::Execute(const CommandContext& context)
{
    mChat.Join(context.userId, context.message.GetParameters());
}
