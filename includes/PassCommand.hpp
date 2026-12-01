#ifndef PASSCOMMAND_HPP
#define PASSCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;
class Server;

class PassCommand : public ICommand
{
public:
    PassCommand(ChatService& chat, Server& server);
    virtual void Execute(const Message& message);
private:
    ChatService& mChat;
    Server& mServer;
    PassCommand(const PassCommand&);
    PassCommand& operator=(const PassCommand&);
};
#endif
