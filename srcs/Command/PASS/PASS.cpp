#include "PassCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

PassCommand::PassCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void PassCommand::Execute(const Message& message)
{
    mChat.Pass(message.GetUserId(), message.GetParameters(), mServer.GetServerPassword());
    if (mChat.IsUserAuthorized(message.GetUserId()))
        mServer.AuthorizeUser(message.GetUserId());
}
