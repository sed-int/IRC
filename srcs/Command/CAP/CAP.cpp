#include "CapCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

CapCommand::CapCommand(ChatService& chat)
    : mChat(chat) {}

void CapCommand::Execute(const Message& message)
{
    mChat.Cap(message.GetUserId());
}
