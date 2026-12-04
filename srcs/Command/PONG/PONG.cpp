#include "PongCommand.hpp"
#include "Server.hpp"
#include "CommandParser.hpp"

void PongCommand::Execute(const CommandContext& context) {
    const auto request = Protocol::DecodePong(context.message);
    if (request.token) server_.ReceivePong(context.userId, *request.token);
}
