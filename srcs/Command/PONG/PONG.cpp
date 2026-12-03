#include "PongCommand.hpp"
#include "Server.hpp"
#include "Message.hpp"

void PongCommand::Execute(const Message& message) {
    const auto& trailing = message.GetTrailing();
    const auto& parameters = message.GetParameters();
    if (!trailing.empty()) server_.ReceivePong(message.GetUserId(), trailing.substr(1));
    else if (!parameters.empty()) server_.ReceivePong(message.GetUserId(), parameters.back());
}
