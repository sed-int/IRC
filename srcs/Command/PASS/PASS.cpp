#include "PassCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"
#include "Server.hpp"

PassCommand::PassCommand(ChatService& chat, Server& server)
    : mChat(chat), mServer(server) {}

void PassCommand::Execute(const CommandContext& context)
{
    const auto result = mChat.Pass(context.userId, Protocol::DecodePass(context.message), mServer.GetServerPassword());
    if (result == ChatService::PassResult::WrongPassword)
        mServer.RecordPassFailure(context.userId);
    if (mChat.IsUserAuthorized(context.userId))
        mServer.AuthorizeUser(context.userId);
}
