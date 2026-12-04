#include "NickCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

NickCommand::NickCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void NickCommand::Execute(const CommandContext& context)
{
    mChat.Nick(context.userId, context.message.GetParameters());
    if (mChat.IsUserAuthorized(context.userId))
        mServer.AuthorizeUser(context.userId);
}
