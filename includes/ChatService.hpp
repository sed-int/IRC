#ifndef CHATSERVICE_HPP
#define CHATSERVICE_HPP

#include <string>
#include <vector>
#include <utility>
#include "UserRepository.hpp"
#include "ChannelRepository.hpp"
#include "MessageSender.hpp"

class ChatService
{
public:
    ChatService(UserRepository& users, ChannelRepository& channels, MessageSender& sender);
    bool JoinChannel(int userId, int channelId);
    void LeaveChannel(int userId, int channelId);
    void DeleteChannel(int channelId);
    void RemoveUser(int userId);
    std::size_t Broadcast(int channelId, const std::string& message, int excludedUserId = -1);
    void SendQuit(int userId, const std::string& trailing);
    void SendMessageToUser(const std::string& message, int userId);
    void SendFormattedMessageToUser(const std::string& message, int userId, int targetUserId);
    void SendErrorMessageToUser(const std::string& message, int userId, int code, int targetUserId);
    void AnnounceToChannel(const std::string& message, int channelId);
    void AnnounceFormattedToChannel(const std::string& message, int channelId, int userId);
    void AnnounceFormattedToChannel(const std::string& message, int channelId);
    void SendChannelMessage(int channelId, int userId, const std::string& message);

    bool IsUserAuthorized(int userId) const;
    void Cap(int userId);
    void Invite(int userId, const std::vector<std::string>& parameters);
    void Join(int userId, const std::vector<std::string>& parameters);
    void Kick(int userId, const std::vector<std::string>& parameters, const std::string& trailing);
    void Mode(int userId, const std::vector<std::string>& parameters);
    void Nick(int userId, const std::vector<std::string>& parameters);
    void Part(int userId, const std::vector<std::string>& parameters);
    enum class PassResult { Accepted, WrongPassword, Ignored };
    PassResult Pass(int userId, const std::vector<std::string>& parameters, const std::string& password);
    void Ping(int userId, const std::vector<std::string>& parameters);
    void Privmsg(int userId, const std::vector<std::string>& parameters, const std::string& trailing);
    void Topic(int userId, const std::vector<std::string>& parameters, const std::string& trailing);
    void User(int userId, const std::vector<std::string>& parameters);

private:
    typedef std::vector<std::pair<int, std::string> > UserList;
    typedef std::vector<std::string>	Tokens;
    typedef std::vector<std::pair<int, std::string> > ChannelList;
    size_t parseParameters(const std::string& parameters, std::vector<std::string>& list);
    bool checkParse(std::string channelName);
    bool checkInviteOnly(int channelid);
    bool checkInviteOnly(int channelId, int userId, const std::string& channelName);
    bool checkChannelKey(int channelId, int userId, const std::string& channelName, const std::string& parsedKey);
    bool doesChannelRequirePassword(int channelId);
    bool compareChannelKey(int channelid, std::string parsedKey);
    bool checkUserLimit(int channelId, int userId, const std::string& channelName);
    bool isMaxUserLimitOn(int channelId);
    std::string getUserNames(int channelId);
    size_t getUserList(std::string param, UserList& userList);
    void applyUserMode();
    void applyChannelMode(int userId, const std::vector<std::string>& parameters);
    bool divideCommands(Tokens* vec, const std::string& commands, int userId);
    bool checkParameters(const Tokens& command, const Tokens& parameter, int userId, int channelId);
    void executeChannelMode(const Tokens& command, const Tokens& parameter, int userId, int channelId);
    bool isValidName(std::string nickname);
    size_t getChannelList(std::string param, ChannelList& channelList);
    void split(const std::string& str, char delimiter, std::vector<std::string>& result);
    std::string FormatUserMessage(int userId, const std::string& message) const;
    UserRepository& mUsers;
    ChannelRepository& mChannels;
    MessageSender& mSender;
    ChatService(const ChatService&);
    ChatService& operator=(const ChatService&);
};
#endif
