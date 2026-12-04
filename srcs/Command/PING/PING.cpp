#include "PingCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

PingCommand::PingCommand(ChatService& chat)
    : mChat(chat) {}

void PingCommand::Execute(const CommandContext& context)
{
    auto parameters = context.message.GetParameters();
    if (parameters.empty() && !context.message.GetTrailing().empty())
        parameters.push_back(context.message.GetTrailing().substr(1));
    mChat.Ping(context.userId, parameters);
}
