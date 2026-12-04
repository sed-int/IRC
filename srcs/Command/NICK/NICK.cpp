#include "NickCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"
#include "Server.hpp"

NickCommand::NickCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void NickCommand::Execute(const CommandContext& context)
{
    mChat.Nick(context.userId, Protocol::DecodeNick(context.message));
    if (mChat.IsUserAuthorized(context.userId))
        mServer.AuthorizeUser(context.userId);
}
