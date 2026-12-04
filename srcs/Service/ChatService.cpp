#include <algorithm>
#include <iomanip>
#include <sstream>
#include "ChatService.hpp"
#include "Logger.hpp"

ChatService::ChatService(UserRepository& users, ChannelRepository& channels, MessageSender& sender)
    : mUsers(users), mChannels(channels), mSender(sender) {}

bool ChatService::JoinChannel(int userId, int channelId)
{
    if (!mUsers.IsUserIdValid(userId) || !mChannels.IsChannelIdValid(channelId)) return false;
    const bool first = mChannels.GetCurrentUsersInChannel(channelId) == 0;
    if (!mChannels.AddUserIntoChannel(channelId, userId)) return false;
    if (first) mChannels.AddOperatorIntoChannel(channelId, userId);
    return true;
}

void ChatService::LeaveChannel(int userId, int channelId)
{
    mChannels.RemoveUserFromChannel(channelId, userId);
    if (mChannels.IsChannelIdValid(channelId) && mChannels.GetCurrentUsersInChannel(channelId) == 0)
        mChannels.DeleteChannel(channelId);
}

void ChatService::DeleteChannel(int channelId)
{ mChannels.DeleteChannel(channelId); }

void ChatService::RemoveUser(int userId)
{
    const ChannelRepository::ChannelList joined = mChannels.GetChannelIdsForUser(userId);
    mChannels.DeleteUserInAllChannels(userId); // Also remove invitations to channels not joined.
    for (ChannelRepository::ChannelList::const_iterator it = joined.begin(); it != joined.end(); ++it)
        if (mChannels.GetCurrentUsersInChannel(*it) == 0) mChannels.DeleteChannel(*it);
    mUsers.RemoveUserData(userId);
}

std::string ChatService::FormatUserMessage(int userId, const std::string& message) const
{
    return ":" + mUsers.GetNickName(userId) + "!" + mUsers.GetUserName(userId)
        + "@" + mUsers.GetHostAddress(userId) + " " + message;
}

std::size_t ChatService::Broadcast(int channelId, const std::string& message, int excludedUserId)
{
    ChannelRepository::UserList recipients = mChannels.GetUserListInChannel(channelId);
    recipients.erase(std::remove(recipients.begin(), recipients.end(), excludedUserId), recipients.end());
    return mSender.SendToUsers(recipients, message);
}

void ChatService::SendQuit(int userId, const Protocol::QuitRequest& request)
{
    if (!mUsers.IsUserAuthorized(userId)) return;
    std::vector<int> recipients;
    const ChannelRepository::ChannelList joined = mChannels.GetChannelIdsForUser(userId);
    for (ChannelRepository::ChannelList::const_iterator it = joined.begin(); it != joined.end(); ++it)
    {
        ChannelRepository::UserList members = mChannels.GetUserListInChannel(*it);
        recipients.insert(recipients.end(), members.begin(), members.end());
    }
    recipients.erase(std::remove(recipients.begin(), recipients.end(), userId), recipients.end());
    std::string reason = request.reason.empty() ? ":" + mUsers.GetNickName(userId) + " has quit." : request.reason;
    mSender.SendToUsers(recipients, FormatUserMessage(userId, "QUIT " + reason));
}

void ChatService::SendMessageToUser(const std::string& message, int userId)
{ mSender.SendToUser(userId, message); }

void ChatService::SendFormattedMessageToUser(const std::string& message, int userId, int targetUserId)
{ mSender.SendToUser(targetUserId, FormatUserMessage(userId, message)); }

void ChatService::SendErrorMessageToUser(const std::string& message, int userId, int code, int targetUserId)
{
    if (code >= 400)
        Logging::Write(Logging::Level::Warn, code == 464 ? "auth_failed" : "protocol_error",
            {{"user_id", std::to_string(userId)}, {"code", std::to_string(code)}});
    std::string nickname = mUsers.GetNickName(userId);
    if (nickname.empty()) nickname = "*";
    std::ostringstream output;
    output << ":localhost " << std::setfill('0') << std::setw(3) << code << " " << nickname << " " << message;
    mSender.SendToUser(targetUserId, output.str());
}

void ChatService::AnnounceToChannel(const std::string& message, int channelId)
{ Broadcast(channelId, message); }

void ChatService::AnnounceFormattedToChannel(const std::string& message, int channelId, int userId)
{ Broadcast(channelId, FormatUserMessage(userId, message)); }

void ChatService::AnnounceFormattedToChannel(const std::string& message, int channelId)
{ Broadcast(channelId, ":localhost " + message); }

void ChatService::SendChannelMessage(int channelId, int userId, const std::string& message)
{ Broadcast(channelId, FormatUserMessage(userId, message), userId); }

bool ChatService::IsUserAuthorized(int userId) const
{ return mUsers.IsUserAuthorized(userId); }
