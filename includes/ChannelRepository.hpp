#ifndef CHANNELREPOSITORY_HPP
#define CHANNELREPOSITORY_HPP

#include <string>
#include <vector>

class ChannelRepository
{
public:
	typedef std::vector<int> UserList;
	typedef std::vector<int> ChannelList;
	virtual ~ChannelRepository() {}

	virtual int CreateChannel(const std::string& name) = 0;
	virtual void DeleteChannel(int channelId) = 0;
	virtual bool IsChannelIdValid(int channelId) const = 0;
	virtual bool IsUserInChannel(int channelId, int userId) const = 0;
	virtual bool AddUserIntoChannel(int channelId, int userId) = 0;
	virtual void RemoveUserFromChannel(int channelId, int userId) = 0;
	virtual bool AddOperatorIntoChannel(int channelId, int userId) = 0;
	virtual void RemoveOperatorFromChannel(int channelId, int userId) = 0;
	virtual bool IsUserOperator(int channelId, int userId) const = 0;
	virtual void AddInvitedUserIntoChannel(int channelId, int userId) = 0;
	virtual void RemoveInvitedUserFromChannel(int channelId, int userId) = 0;
	virtual bool IsUserInvited(int channelId, int userId) const = 0;
	virtual void DeleteUserInAllChannels(int userId) = 0;
	virtual int GetChannelIdByName(const std::string& name) const = 0;
	virtual bool SetMaxUsersInChannel(int channelId, unsigned int limit) = 0;
	virtual unsigned int GetMaxUsersInChannel(int channelId) const = 0;
	virtual unsigned int GetCurrentUsersInChannel(int channelId) const = 0;
	virtual std::string GetChannelName(int channelId) const = 0;
	virtual unsigned int GetChannelFlag(int channelId) const = 0;
	virtual void AddChannelFlag(int channelId, unsigned int flag) = 0;
	virtual void RemoveChannelFlag(int channelId, unsigned int flag) = 0;
	virtual void SetChannelPassword(int channelId, const std::string& password) = 0;
	virtual std::string GetChannelPassword(int channelId) const = 0;
	virtual void SetChannelTopic(int channelId, const std::string& topic, int setUserId) = 0;
	virtual std::string GetChannelTopic(int channelId) const = 0;
	virtual int GetChannelTopicSetUser(int channelId) const = 0;
	virtual std::string GetCreatedTimeStampOfChannel(int channelId) const = 0;
	virtual UserList GetUserListInChannel(int channelId) const = 0;
	virtual ChannelList GetChannelIdsForUser(int userId) const = 0;
};

#endif
