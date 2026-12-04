#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "ChannelRepository.hpp"
#include "ErrorCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

size_t ChatService::getChannelList(const std::vector<std::string>& names, ChannelList& channelList)
{
	ChannelRepository&			channelDB = mChannels;
	for (const auto& channelName : names)
	{
		int channelId = channelDB.GetChannelIdByName(channelName);
		channelList.push_back(std::make_pair(channelId, channelName));
	}

	return channelList.size();
}

void ChatService::Part(int userId, const Protocol::PartRequest& request)
{
	ChannelRepository&	channelDB = mChannels;
	UserRepository&		userDB = mUsers;

	if (request.missing)
	{
		SendErrorMessageToUser("PART :Not enough parameters",
									  userId, M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return ;
	}

	ChannelList channelsToPart;
	getChannelList(request.channels, channelsToPart);

	ChannelList::iterator it;
	for (it = channelsToPart.begin(); it != channelsToPart.end(); it++)
	{
		int				channelId = it->first;
		std::string&	channelName = it->second;

		if (channelId == -1)
		{
			SendErrorMessageToUser(channelName + " :No such channel",
										  userId, M_ERR_NOSUCHCHANNEL, userId);
			return ;
		}
		if (!channelDB.IsUserInChannel(channelId, userId))
		{
			SendErrorMessageToUser(channelName + " :You're not on that channel",
										  userId, M_ERR_NOTONCHANNEL, userId);
			return ;
		}
		std::string sendMessage = "PART :" + channelName;

		AnnounceFormattedToChannel(sendMessage, channelId, userId);
		LeaveChannel(userId, channelId);
	}
}
