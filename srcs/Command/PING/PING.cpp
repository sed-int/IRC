#include "PingCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

PingCommand::PingCommand(ChatService& chat)
    : mChat(chat) {}

void PingCommand::Execute(const Message& message)
{
    auto parameters = message.GetParameters();
    if (parameters.empty() && !message.GetTrailing().empty())
        parameters.push_back(message.GetTrailing().substr(1));
    mChat.Ping(message.GetUserId(), parameters);
}
