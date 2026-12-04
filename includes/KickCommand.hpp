#ifndef KICKCOMMAND_HPP
#define KICKCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class KickCommand : public ICommand
{
public:
    KickCommand(ChatService& chat);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    KickCommand(const KickCommand&);
    KickCommand& operator=(const KickCommand&);
};
#endif
