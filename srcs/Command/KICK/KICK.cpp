#include "KickCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

KickCommand::KickCommand(ChatService& chat)
    : mChat(chat) {}

void KickCommand::Execute(const Message& message)
{
    mChat.Kick(message.GetUserId(), message.GetParameters(), message.GetTrailing());
}
