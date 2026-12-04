#include "QuitCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

QuitCommand::QuitCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void QuitCommand::Execute(const CommandContext& context)
{
    mChat.SendQuit(context.userId, context.message.GetTrailing());
    mServer.DisconnectUser(context.userId);
}
