#ifndef JOINCOMMAND_HPP
#define JOINCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class JoinCommand : public ICommand
{
public:
    JoinCommand(ChatService& chat);
    virtual void Execute(const Message& message);
private:
    ChatService& mChat;
    JoinCommand(const JoinCommand&);
    JoinCommand& operator=(const JoinCommand&);
};
#endif
