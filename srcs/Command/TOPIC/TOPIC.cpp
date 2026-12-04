#include "TopicCommand.hpp"
#include "ChatService.hpp"
#include "CommandParser.hpp"

TopicCommand::TopicCommand(ChatService& chat)
    : mChat(chat) {}

void TopicCommand::Execute(const CommandContext& context)
{
    mChat.Topic(context.userId, Protocol::DecodeTopic(context.message));
}
