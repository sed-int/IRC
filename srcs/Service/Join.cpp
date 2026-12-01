#include <sstream>
#include "ChannelRepository.hpp"
#include "ChannelMode.hpp"
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Join(int userId, const std::vector<std::string>& parameters)
{
	ChannelRepository&					channelDB = mChannels;
	UserRepository&						userDB = mUsers;
	const std::string&			nickname = userDB.GetNickName(userId);
	std::vector<std::string>	parsedChannelNames;
	std::vector<std::string>	parsedKeys;
	size_t						keyCount = 0;

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return ;
	}

	if (parameters.size() < 1)
	{
		SendErrorMessageToUser(nickname + " :Not enough parameters",
									  userId, M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}

	parseParameters(parameters.at(0), parsedChannelNames);
	if (parameters.size() == 2)
		keyCount = parseParameters(parameters.at(1), parsedKeys);
	for (size_t i = 0; i < parsedChannelNames.size(); i++)
	{
		const std::string&	channelName = parsedChannelNames[i];

		if (checkParse(channelName) == false)
		{
			SendErrorMessageToUser(channelName + " :Bad Channel Mask",
										  userId, M_ERR_BADCHANMASK,userId);
			continue ;
		}

		int	channelId = channelDB.GetChannelIdByName(channelName);

		if (channelId == -1)
		{
			channelId = channelDB.CreateChannel(channelName);
		}
		else
		{
			if (checkInviteOnly(channelId, userId, channelName) == false)
				continue ;
			if (checkChannelKey(channelId, userId, channelName,
								keyCount <= i ? "" : parsedKeys[i]) == false)
				continue ;
			if (checkUserLimit(channelId, userId, channelName) == false)
				continue ;
		}

		if (!JoinChannel(userId, channelId))
        {
            SendErrorMessageToUser(channelName + " :Cannot join channel (+l)", userId,
                                   M_ERR_CHANNELISFULL, userId);
            continue;
        }
		AnnounceFormattedToChannel("JOIN :" + channelName, channelId, userId);

		std::string topic = channelDB.GetChannelTopic(channelId);
		if (topic.empty() == false)
			SendErrorMessageToUser(channelName + " :" + topic,
										  userId, M_RPL_TOPIC, userId);
		AnnounceFormattedToChannel("TOPIC " + channelName + " " + topic,
											 channelId);

		std::string userNames = getUserNames(channelId);
		SendErrorMessageToUser("= " + channelName + " :" + userNames,
									  userId, M_RPL_NAMREPLY, userId);
		SendErrorMessageToUser(channelName + " :End of /NAMES list", userId,
									  M_RPL_ENDOFNAMES, userId);
		AnnounceToChannel(":welcome_bot!bot@localhost PRIVMSG " + channelName
								  + " :Welcome " + nickname + "!", channelId);
	}
}

size_t ChatService::parseParameters(const std::string& parameters, std::vector<std::string>& list)
{
	std::string::size_type	pos = 0;
	std::string::size_type	prev = 0;

	while ((pos = parameters.find(',', prev)) != std::string::npos)
	{
		list.push_back(parameters.substr(prev, pos - prev));
		prev = pos + 1;
	}
	list.push_back(parameters.substr(prev));
	return list.size();
}

bool ChatService::checkParse(std::string channelName)
{
	if (channelName[0] == '#'
	 && channelName.length() > 1
	 && channelName.length() <= 200)
		return true;
	return false;
}

bool ChatService::checkInviteOnly(int channelid)
{
	ChannelRepository&	channelDB = mChannels;
	if (channelDB.GetChannelFlag(channelid) & M_FLAG_CHANNEL_INVITE_ONLY)
		return true;
	return false;
}

bool ChatService::checkInviteOnly(int channelId, int userId, const std::string& channelName)
{
	ChannelRepository&	channelDB = mChannels;

	if (checkInviteOnly(channelId) == true
	&& channelDB.IsUserInvited(channelId, userId) == false)
	{
		SendErrorMessageToUser(channelName + " :Cannot join channel (+i)",
									  userId, M_ERR_INVITEONLYCHAN, userId);
		return false;
	}
	return true;
}

bool ChatService::checkChannelKey(int channelId, int userId, const std::string& channelName, const std::string& parsedKey)
{
	if (doesChannelRequirePassword(channelId)
	 && compareChannelKey(channelId, parsedKey) == false)
	{
		SendErrorMessageToUser(channelName
												   + " :Cannot join channel (+k)",
												     userId, M_ERR_BADCHANNELKEY,
													 userId);
		return false;
	}
	return true;
}

bool ChatService::doesChannelRequirePassword(int channelId)
{
	ChannelRepository&	channelDB = mChannels;

	if (channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_PASSWORD_CHECK_ON)
		return true;
	return false;
}

bool ChatService::compareChannelKey(int channelid, std::string parsedKey)
{
	ChannelRepository&	channelDB = mChannels;

	if (channelDB.GetChannelPassword(channelid) == parsedKey)
		return true;
	return false;
}

bool ChatService::checkUserLimit(int channelId, int userId, const std::string& channelName)
{
	ChannelRepository&	channelDB = mChannels;

	if (isMaxUserLimitOn(channelId)
	 && channelDB.GetCurrentUsersInChannel(channelId)
	 >= channelDB.GetMaxUsersInChannel(channelId))
	{
		SendErrorMessageToUser(channelName + " :Cannot join channel (+l)",
									  userId, M_ERR_CHANNELISFULL, userId);
		return false;
	}
	return true;
}

bool ChatService::isMaxUserLimitOn(int channelId)
{
	ChannelRepository&	channelDB = mChannels;

	if (channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_MAX_USER_LIMIT_ON)
		return true;
	return false;
}

std::string ChatService::getUserNames(int channelId)
{
	ChannelRepository&					channelDB = mChannels;
	UserRepository&						userDB = mUsers;
	const ChannelRepository::UserList&	userList = channelDB.GetUserListInChannel(channelId);
	std::string					userNames = "";
	std::ostringstream			oss;

	for (ChannelRepository::UserList::const_iterator it = userList.begin();
		 it != userList.end(); ++it)
	{
		if (channelDB.IsUserOperator(channelId, *it))
			oss << "@";
		oss << userDB.GetNickName(*it) << " ";
	}
	return oss.str();
}
