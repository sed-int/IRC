#include "TopicCommand.hpp"
#include "ChatService.hpp"
#include "Message.hpp"

TopicCommand::TopicCommand(ChatService& chat)
    : mChat(chat) {}

void TopicCommand::Execute(const Message& message)
{
    mChat.Topic(message.GetUserId(), message.GetParameters(), message.GetTrailing());
}
