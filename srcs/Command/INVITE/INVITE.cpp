#include "InviteCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

InviteCommand::InviteCommand(ChatService& chat)
    : mChat(chat) {}

void InviteCommand::Execute(const Message& message)
{
    mChat.Invite(message.GetUserId(), message.GetParameters());
}
