#include "QuitCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"
#include "Server.hpp"

QuitCommand::QuitCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void QuitCommand::Execute(const CommandContext& context)
{
    mChat.SendQuit(context.userId, Protocol::DecodeQuit(context.message));
    mServer.DisconnectUser(context.userId);
}
