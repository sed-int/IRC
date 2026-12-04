#ifndef PRIVMSGCOMMAND_HPP
#define PRIVMSGCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class PrivmsgCommand : public ICommand
{
public:
    PrivmsgCommand(ChatService& chat);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    PrivmsgCommand(const PrivmsgCommand&);
    PrivmsgCommand& operator=(const PrivmsgCommand&);
};
#endif
