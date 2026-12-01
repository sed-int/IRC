#ifndef SOCKETMESSAGESENDER_HPP
#define SOCKETMESSAGESENDER_HPP
#include "MessageSender.hpp"
class UserRepository;
class OutgoingMessageQueue;
class SocketMessageSender : public MessageSender
{
public:
    SocketMessageSender(const UserRepository& users, OutgoingMessageQueue& output);
    virtual bool SendToUser(int userId, const std::string& message);
private:
    const UserRepository& mUsers;
    OutgoingMessageQueue& mOutput;
};
#endif
