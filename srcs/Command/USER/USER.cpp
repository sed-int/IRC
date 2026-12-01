#include "UserCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

UserCommand::UserCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void UserCommand::Execute(const Message& message)
{
    mChat.User(message.GetUserId(), message.GetParameters());
    if (mChat.IsUserAuthorized(message.GetUserId()))
        mServer.AuthorizeUser(message.GetUserId());
}
