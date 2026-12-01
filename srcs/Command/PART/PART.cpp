#include "PartCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

PartCommand::PartCommand(ChatService& chat)
    : mChat(chat) {}

void PartCommand::Execute(const Message& message)
{
    mChat.Part(message.GetUserId(), message.GetParameters());
}
