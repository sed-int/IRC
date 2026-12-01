#include "PingCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

PingCommand::PingCommand(ChatService& chat)
    : mChat(chat) {}

void PingCommand::Execute(const Message& message)
{
    mChat.Ping(message.GetUserId(), message.GetParameters());
}
