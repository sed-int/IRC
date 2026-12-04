#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "ChannelRepository.hpp"
#include "ErrorCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

size_t ChatService::getUserList(const std::vector<std::string>& names, UserList& userList)
{
	UserRepository&				userDB = mUsers;
	for (const auto& userName : names)
	{
		int userId = userDB.GetUserIdByNickName(userName);
		userList.push_back(std::make_pair(userId, userName));
	}

	return userList.size();
}

void ChatService::Kick(int userId, const Protocol::KickRequest& request)
{
	ChannelRepository&			channelDB = mChannels;
	UserRepository&				userDB = mUsers;

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return ;
	}

	if (request.missing)
	{
		SendErrorMessageToUser("KICK :Not enough parameters", userId,
									  M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}
	const std::string& channelName = request.channel;
	const int channelId = channelDB.GetChannelIdByName(channelName);
	if (channelId == -1)
	{
		SendErrorMessageToUser(channelName + " :No such channel", userId,
									  M_ERR_NOSUCHCHANNEL, userId);
		return ;
	}

	if (!channelDB.IsUserInChannel(channelId, userId))
	{
		SendErrorMessageToUser(channelName + " :You're not on that channel",
									  userId, M_ERR_NOTONCHANNEL, userId);
		return ;
	}
	if (!channelDB.IsUserOperator(channelId, userId))
	{
		SendErrorMessageToUser(channelName + " :You're not channel operator",
									  userId, M_ERR_CHANOPRIVSNEEDED, userId);
		return ;
	}

	UserList			kickUsers;
	std::string 		comment = request.reason;
	if (comment == "")
		comment = ":";

	getUserList(request.nicknames, kickUsers);

	UserList::iterator it;

	for (it = kickUsers.begin(); it != kickUsers.end(); it++)
	{
		std::string&	kickUserNick = it->second;
		int				kickUserId = it->first;

		if (kickUserId == -1 || !channelDB.IsUserInChannel(channelId, kickUserId))
		{
			SendErrorMessageToUser(kickUserNick + " " + channelName
										+ " :They aren't on that channel",
										  userId, M_ERR_USERNOTINCHANNEL, userId);
			continue ;
		}

		std::string sendMessage = "KICK " + channelName + " "
								+ kickUserNick + " " + comment;

		AnnounceFormattedToChannel(sendMessage, channelId, userId);
		LeaveChannel(kickUserId, channelId);
	}
}
