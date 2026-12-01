#include "PrivmsgCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

PrivmsgCommand::PrivmsgCommand(ChatService& chat)
    : mChat(chat) {}

void PrivmsgCommand::Execute(const Message& message)
{
    mChat.Privmsg(message.GetUserId(), message.GetParameters(), message.GetTrailing());
}
