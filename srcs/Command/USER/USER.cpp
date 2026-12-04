#include "UserCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

UserCommand::UserCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void UserCommand::Execute(const CommandContext& context)
{
    mChat.User(context.userId, context.message.GetParameters());
    if (mChat.IsUserAuthorized(context.userId))
        mServer.AuthorizeUser(context.userId);
}
