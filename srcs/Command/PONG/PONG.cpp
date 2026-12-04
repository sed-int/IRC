#include "PongCommand.hpp"
#include "Server.hpp"
#include "Message.hpp"

void PongCommand::Execute(const CommandContext& context) {
    const auto& trailing = context.message.GetTrailing();
    const auto& parameters = context.message.GetParameters();
    if (!trailing.empty()) server_.ReceivePong(context.userId, trailing.substr(1));
    else if (!parameters.empty()) server_.ReceivePong(context.userId, parameters.back());
}
