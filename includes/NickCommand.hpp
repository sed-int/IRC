#ifndef NICKCOMMAND_HPP
#define NICKCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;
class Server;

class NickCommand : public ICommand
{
public:
    NickCommand(ChatService& chat, Server& server);
    virtual void Execute(const Message& message);
private:
    ChatService& mChat;
    Server& mServer;
    NickCommand(const NickCommand&);
    NickCommand& operator=(const NickCommand&);
};
#endif
