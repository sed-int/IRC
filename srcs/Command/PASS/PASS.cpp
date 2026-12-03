#include "PassCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"
#include "Server.hpp"

PassCommand::PassCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void PassCommand::Execute(const Message& message)
{
    const auto result = mChat.Pass(message.GetUserId(), message.GetParameters(), mServer.GetServerPassword());
    if (result == ChatService::PassResult::WrongPassword)
        mServer.RecordPassFailure(message.GetUserId());
    if (mChat.IsUserAuthorized(message.GetUserId()))
        mServer.AuthorizeUser(message.GetUserId());
}
