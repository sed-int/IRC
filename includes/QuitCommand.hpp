#ifndef QUITCOMMAND_HPP
#define QUITCOMMAND_HPP
#include "ICommand.hpp"
class ChatService;
class Server;

class QuitCommand : public ICommand
{
public:
    QuitCommand(ChatService& chat, Server& server);
    virtual void Execute(const Message& message);
private:
    ChatService& mChat;
    Server& mServer;
    QuitCommand(const QuitCommand&);
    QuitCommand& operator=(const QuitCommand&);
};
#endif
