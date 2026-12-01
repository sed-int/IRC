#include <ctime>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include "RepositoryFactory.hpp"
#include "ChannelMode.hpp"

namespace
{
struct ChannelMember
{
    bool isOperator;
    ChannelMember() : isOperator(false) {}
};

struct ChannelData
{
    typedef std::map<int, ChannelMember> Members;
    std::string name, password, topic;
    unsigned int flags, limit;
    int topicUser;
    std::time_t created;
    Members members;
    std::set<int> invitedUsers;
    explicit ChannelData(const std::string& channelName = "")
        : name(channelName), flags(0), limit(std::numeric_limits<unsigned int>::max()),
          topicUser(-1), created(std::time(NULL)) {}
};
class InMemoryChannelRepository : public ChannelRepository
{
public:
	InMemoryChannelRepository() : mNextId(0) {}
	virtual int CreateChannel(const std::string& name);
	virtual void DeleteChannel(int channelId);
	virtual bool IsChannelIdValid(int channelId) const;
	virtual bool IsUserInChannel(int channelId, int userId) const;
	virtual bool AddUserIntoChannel(int channelId, int userId);
	virtual void RemoveUserFromChannel(int channelId, int userId);
	virtual bool AddOperatorIntoChannel(int channelId, int userId);
	virtual void RemoveOperatorFromChannel(int channelId, int userId);
	virtual bool IsUserOperator(int channelId, int userId) const;
	virtual void AddInvitedUserIntoChannel(int channelId, int userId);
	virtual void RemoveInvitedUserFromChannel(int channelId, int userId);
	virtual bool IsUserInvited(int channelId, int userId) const;
	virtual void DeleteUserInAllChannels(int userId);
	virtual int GetChannelIdByName(const std::string& name) const;
	virtual bool SetMaxUsersInChannel(int channelId, unsigned int limit);
	virtual unsigned int GetMaxUsersInChannel(int channelId) const;
	virtual unsigned int GetCurrentUsersInChannel(int channelId) const;
	virtual std::string GetChannelName(int channelId) const;
	virtual unsigned int GetChannelFlag(int channelId) const;
	virtual void AddChannelFlag(int channelId, unsigned int flag);
	virtual void RemoveChannelFlag(int channelId, unsigned int flag);
	virtual void SetChannelPassword(int channelId, const std::string& password);
	virtual std::string GetChannelPassword(int channelId) const;
	virtual void SetChannelTopic(int channelId, const std::string& topic, int setUserId);
	virtual std::string GetChannelTopic(int channelId) const;
	virtual int GetChannelTopicSetUser(int channelId) const;
	virtual std::string GetCreatedTimeStampOfChannel(int channelId) const;
	virtual UserList GetUserListInChannel(int channelId) const;
	virtual ChannelList GetChannelIdsForUser(int userId) const;

private:
	typedef std::map<int, ChannelData> Channels;
	Channels mChannels;
	std::map<std::string, int> mNames;
	int mNextId;
};
}

int InMemoryChannelRepository::CreateChannel(const std::string& name)
{
    if (mNames.count(name) || mNextId == std::numeric_limits<int>::max()) return -1;
    const int id = mNextId;
    mChannels.insert(std::make_pair(id, ChannelData(name)));
    try { mNames.insert(std::make_pair(name, id)); }
    catch (...) { mChannels.erase(id); throw; }
    ++mNextId;
    return id;
}

void InMemoryChannelRepository::DeleteChannel(int channelId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return;
    mNames.erase(it->second.name);
    mChannels.erase(it);
}

bool InMemoryChannelRepository::IsChannelIdValid(int channelId) const
{ return mChannels.count(channelId) != 0; }

bool InMemoryChannelRepository::IsUserInChannel(int channelId, int userId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it != mChannels.end() && it->second.members.count(userId) != 0;
}

bool InMemoryChannelRepository::AddUserIntoChannel(int channelId, int userId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it == mChannels.end() || userId < 0) return false;
    if (it->second.members.count(userId)) return true;
    if (it->second.members.size() >= it->second.limit) return false;
    it->second.members.insert(std::make_pair(userId, ChannelMember()));
    it->second.invitedUsers.erase(userId);
    return true;
}

void InMemoryChannelRepository::RemoveUserFromChannel(int channelId, int userId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return;
    it->second.members.erase(userId);
    it->second.invitedUsers.erase(userId);
}

bool InMemoryChannelRepository::AddOperatorIntoChannel(int channelId, int userId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return false;
    ChannelData::Members::iterator member = it->second.members.find(userId);
    if (member == it->second.members.end()) return false;
    member->second.isOperator = true;
    return true;
}

void InMemoryChannelRepository::RemoveOperatorFromChannel(int channelId, int userId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return;
    ChannelData::Members::iterator member = it->second.members.find(userId);
    if (member != it->second.members.end()) member->second.isOperator = false;
}

bool InMemoryChannelRepository::IsUserOperator(int channelId, int userId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return false;
    ChannelData::Members::const_iterator member = it->second.members.find(userId);
    return member != it->second.members.end() && member->second.isOperator;
}

void InMemoryChannelRepository::AddInvitedUserIntoChannel(int channelId, int userId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it != mChannels.end() && userId >= 0) it->second.invitedUsers.insert(userId);
}

void InMemoryChannelRepository::RemoveInvitedUserFromChannel(int channelId, int userId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it != mChannels.end()) it->second.invitedUsers.erase(userId);
}

bool InMemoryChannelRepository::IsUserInvited(int channelId, int userId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it != mChannels.end() && it->second.invitedUsers.count(userId) != 0;
}

void InMemoryChannelRepository::DeleteUserInAllChannels(int userId)
{
    for (Channels::iterator it = mChannels.begin(); it != mChannels.end(); ++it)
    {
        it->second.members.erase(userId);
        it->second.invitedUsers.erase(userId);
    }
}

int InMemoryChannelRepository::GetChannelIdByName(const std::string& name) const
{
    std::map<std::string, int>::const_iterator it = mNames.find(name);
    return it == mNames.end() ? -1 : it->second;
}

bool InMemoryChannelRepository::SetMaxUsersInChannel(int channelId, unsigned int limit)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it == mChannels.end() || limit < it->second.members.size()) return false;
    it->second.limit = limit;
    return true;
}

void InMemoryChannelRepository::SetChannelTopic(int channelId, const std::string& topic, int userId)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return;
    it->second.topic = topic;
    it->second.topicUser = userId;
}

void InMemoryChannelRepository::SetChannelPassword(int channelId, const std::string& password)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it != mChannels.end()) it->second.password = password;
}

void InMemoryChannelRepository::AddChannelFlag(int channelId, unsigned int flag)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it != mChannels.end()) it->second.flags = it->second.flags | flag;
}

void InMemoryChannelRepository::RemoveChannelFlag(int channelId, unsigned int flag)
{
    Channels::iterator it = mChannels.find(channelId);
    if (it != mChannels.end()) it->second.flags = it->second.flags & ~flag;
}

unsigned int InMemoryChannelRepository::GetMaxUsersInChannel(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it == mChannels.end() ? 0 : it->second.limit;
}

unsigned int InMemoryChannelRepository::GetCurrentUsersInChannel(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it == mChannels.end() ? 0 : it->second.members.size();
}

unsigned int InMemoryChannelRepository::GetChannelFlag(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it == mChannels.end() ? static_cast<unsigned int>(M_FLAG_CHANNEL_DOES_NOT_EXIST) : it->second.flags;
}

std::string InMemoryChannelRepository::GetChannelName(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it == mChannels.end() ? "" : it->second.name;
}

std::string InMemoryChannelRepository::GetChannelPassword(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it == mChannels.end() ? "" : it->second.password;
}

std::string InMemoryChannelRepository::GetChannelTopic(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it == mChannels.end() ? "" : it->second.topic;
}

int InMemoryChannelRepository::GetChannelTopicSetUser(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    return it == mChannels.end() ? -1 : it->second.topicUser;
}

std::string InMemoryChannelRepository::GetCreatedTimeStampOfChannel(int channelId) const
{
    Channels::const_iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return "";
    std::ostringstream stream;
    stream << it->second.created;
    return stream.str();
}

ChannelRepository::UserList InMemoryChannelRepository::GetUserListInChannel(int channelId) const
{
    UserList users;
    Channels::const_iterator it = mChannels.find(channelId);
    if (it == mChannels.end()) return users;
    for (ChannelData::Members::const_iterator member = it->second.members.begin();
         member != it->second.members.end(); ++member)
        users.push_back(member->first);
    return users;
}

ChannelRepository::ChannelList InMemoryChannelRepository::GetChannelIdsForUser(int userId) const
{
    ChannelList channels;
    for (Channels::const_iterator it = mChannels.begin(); it != mChannels.end(); ++it)
        if (it->second.members.count(userId)) channels.push_back(it->first);
    return channels;
}

std::auto_ptr<ChannelRepository> CreateChannelRepository()
{ return std::auto_ptr<ChannelRepository>(new InMemoryChannelRepository()); }
