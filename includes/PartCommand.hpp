#ifndef PARTCOMMAND_HPP
#define PARTCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class PartCommand : public ICommand
{
public:
    PartCommand(ChatService& chat);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    PartCommand(const PartCommand&);
    PartCommand& operator=(const PartCommand&);
};
#endif
