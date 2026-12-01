#include "JoinCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

JoinCommand::JoinCommand(ChatService& chat)
    : mChat(chat) {}

void JoinCommand::Execute(const Message& message)
{
    mChat.Join(message.GetUserId(), message.GetParameters());
}
