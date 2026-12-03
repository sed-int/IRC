#include <iostream>
#include "SocketMessageSender.hpp"
#include "OutgoingMessageQueue.hpp"
#include "Logger.hpp"
#include "UserRepository.hpp"

SocketMessageSender::SocketMessageSender(const UserRepository& users, OutgoingMessageQueue& output)
    : mUsers(users), mOutput(output) {}

bool SocketMessageSender::SendToUser(int userId, const std::string& message)
{
    if (message.find_first_of("\r\n") != std::string::npos) return false;
    const int socketFd = mUsers.GetSocketIdByUserId(userId);
    if (!mOutput.Enqueue(socketFd, message + "\r\n")) return false;
    Logging::Write(Logging::Level::Debug, "send_queued", {
        {"user_id", std::to_string(userId)}, {"fd", std::to_string(socketFd)},
        {"bytes", std::to_string(message.size() + 2)}});
    return true;
}
