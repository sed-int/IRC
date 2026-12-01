#include "NickCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

NickCommand::NickCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void NickCommand::Execute(const Message& message)
{
    mChat.Nick(message.GetUserId(), message.GetParameters());
    if (mChat.IsUserAuthorized(message.GetUserId()))
        mServer.AuthorizeUser(message.GetUserId());
}
