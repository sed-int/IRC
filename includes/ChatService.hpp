#ifndef CHATSERVICE_HPP
#define CHATSERVICE_HPP

#include <string>
#include <vector>
#include <utility>
#include "UserRepository.hpp"
#include "ChannelRepository.hpp"
#include "MessageSender.hpp"
#include "CommandRequests.hpp"

class ChatService
{
public:
    ChatService(UserRepository& users, ChannelRepository& channels, MessageSender& sender);
    bool JoinChannel(int userId, int channelId);
    void LeaveChannel(int userId, int channelId);
    void DeleteChannel(int channelId);
    void RemoveUser(int userId);
    std::size_t Broadcast(int channelId, const std::string& message, int excludedUserId = -1);
    void SendQuit(int userId, const Protocol::QuitRequest& request);
    void SendMessageToUser(const std::string& message, int userId);
    void SendFormattedMessageToUser(const std::string& message, int userId, int targetUserId);
    void SendErrorMessageToUser(const std::string& message, int userId, int code, int targetUserId);
    void AnnounceToChannel(const std::string& message, int channelId);
    void AnnounceFormattedToChannel(const std::string& message, int channelId, int userId);
    void AnnounceFormattedToChannel(const std::string& message, int channelId);
    void SendChannelMessage(int channelId, int userId, const std::string& message);

    bool IsUserAuthorized(int userId) const;
    void Cap(int userId);
    void Invite(int userId, const Protocol::InviteRequest& request);
    void Join(int userId, const Protocol::JoinRequest& request);
    void Kick(int userId, const Protocol::KickRequest& request);
    void Mode(int userId, const Protocol::ModeRequest& request);
    void Nick(int userId, const Protocol::NickRequest& request);
    void Part(int userId, const Protocol::PartRequest& request);
    enum class PassResult { Accepted, WrongPassword, Ignored };
    PassResult Pass(int userId, const Protocol::PassRequest& request, const std::string& password);
    void Ping(int userId, const Protocol::PingRequest& request);
    void Privmsg(int userId, const Protocol::PrivmsgRequest& request);
    void Topic(int userId, const Protocol::TopicRequest& request);
    void User(int userId, const Protocol::UserRequest& request);

private:
    typedef std::vector<std::pair<int, std::string> > UserList;
    typedef std::vector<std::pair<int, std::string> > ChannelList;
    bool checkInviteOnly(int channelid);
    bool checkInviteOnly(int channelId, int userId, const std::string& channelName);
    bool checkChannelKey(int channelId, int userId, const std::string& channelName, const std::string& parsedKey);
    bool doesChannelRequirePassword(int channelId);
    bool compareChannelKey(int channelid, std::string parsedKey);
    bool checkUserLimit(int channelId, int userId, const std::string& channelName);
    bool isMaxUserLimitOn(int channelId);
    std::string getUserNames(int channelId);
    size_t getUserList(const std::vector<std::string>& names, UserList& userList);
    void applyChannelMode(int userId, const Protocol::ModeRequest& request);
    bool checkModeOperations(const std::vector<Protocol::ModeOperation>& operations, int userId, int channelId);
    void executeChannelMode(const std::vector<Protocol::ModeOperation>& operations, int userId, int channelId);
    size_t getChannelList(const std::vector<std::string>& names, ChannelList& channelList);
    std::string FormatUserMessage(int userId, const std::string& message) const;
    UserRepository& mUsers;
    ChannelRepository& mChannels;
    MessageSender& mSender;
    ChatService(const ChatService&);
    ChatService& operator=(const ChatService&);
};
#endif
