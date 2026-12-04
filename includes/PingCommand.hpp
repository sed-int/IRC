#ifndef PINGCOMMAND_HPP
#define PINGCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class PingCommand : public ICommand
{
public:
    PingCommand(ChatService& chat);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    PingCommand(const PingCommand&);
    PingCommand& operator=(const PingCommand&);
};
#endif
