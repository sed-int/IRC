#ifndef USERCOMMAND_HPP
#define USERCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;
class Server;

class UserCommand : public ICommand
{
public:
    UserCommand(ChatService& chat, Server& server);
    virtual void Execute(const CommandContext& context);
private:
    ChatService& mChat;
    Server& mServer;
    UserCommand(const UserCommand&);
    UserCommand& operator=(const UserCommand&);
};
#endif
