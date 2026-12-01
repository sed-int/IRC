#include "QuitCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

QuitCommand::QuitCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void QuitCommand::Execute(const Message& message)
{
    mChat.SendQuit(message.GetUserId(), message.GetTrailing());
    mServer.DisconnectUser(message.GetUserId());
}
