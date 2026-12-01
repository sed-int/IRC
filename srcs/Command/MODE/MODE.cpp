#include "ModeCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

ModeCommand::ModeCommand(ChatService& chat)
    : mChat(chat) {}

void ModeCommand::Execute(const Message& message)
{
    mChat.Mode(message.GetUserId(), message.GetParameters());
}
