#ifndef TOPICCOMMAND_HPP
#define TOPICCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class TopicCommand : public ICommand
{
public:
    TopicCommand(ChatService& chat);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    TopicCommand(const TopicCommand&);
    TopicCommand& operator=(const TopicCommand&);
};
#endif
