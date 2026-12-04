#ifndef INVITECOMMAND_HPP
#define INVITECOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class InviteCommand : public ICommand
{
public:
    InviteCommand(ChatService& chat);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    InviteCommand(const InviteCommand&);
    InviteCommand& operator=(const InviteCommand&);
};
#endif
