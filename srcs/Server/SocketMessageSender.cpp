#include <iostream>
#include "SocketMessageSender.hpp"
#include "OutgoingMessageQueue.hpp"
#include "UserRepository.hpp"

SocketMessageSender::SocketMessageSender(const UserRepository& users, OutgoingMessageQueue& output)
    : mUsers(users), mOutput(output) {}

bool SocketMessageSender::SendToUser(int userId, const std::string& message)
{
    if (message.find_first_of("\r\n") != std::string::npos) return false;
    const int socketFd = mUsers.GetSocketIdByUserId(userId);
    if (!mOutput.Enqueue(socketFd, message + "\r\n")) return false;
#ifdef LOG_ON
    std::cout << "\033[32m<send> " << message << "\033[0m" << std::endl;
#endif
    return true;
}
