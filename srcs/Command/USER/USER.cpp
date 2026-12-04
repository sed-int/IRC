#include "UserCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"
#include "Server.hpp"

UserCommand::UserCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void UserCommand::Execute(const CommandContext& context)
{
    mChat.User(context.userId, Protocol::DecodeUser(context.message));
    if (mChat.IsUserAuthorized(context.userId))
        mServer.AuthorizeUser(context.userId);
}
