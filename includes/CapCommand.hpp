#ifndef CAPCOMMAND_HPP
#define CAPCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class CapCommand : public ICommand
{
public:
    CapCommand(ChatService& chat);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    CapCommand(const CapCommand&);
    CapCommand& operator=(const CapCommand&);
};
#endif
