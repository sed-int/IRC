#ifndef MODECOMMAND_HPP
#define MODECOMMAND_HPP
#include "ICommand.hpp"
class ChatService;

class ModeCommand : public ICommand
{
public:
    ModeCommand(ChatService& chat);
    virtual void Execute(const Message& message);
private:
    ChatService& mChat;
    ModeCommand(const ModeCommand&);
    ModeCommand& operator=(const ModeCommand&);
};
#endif
