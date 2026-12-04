#include "TopicCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

TopicCommand::TopicCommand(ChatService& chat)
    : mChat(chat) {}

void TopicCommand::Execute(const CommandContext& context)
{
    mChat.Topic(context.userId, context.message.GetParameters(), context.message.GetTrailing());
}
