#include <ctime>
#include <sstream>
#include <string>
#include "ChannelRepository.hpp"
#include "ChannelMode.hpp"
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Topic(int userId, const std::vector<std::string>& parameters, const std::string& trailing)
{
    ChannelRepository& channelDB = mChannels;
	UserRepository&	   userDB = mUsers;

	if (parameters.size() == 0)
	{
		SendErrorMessageToUser("TOPIC :Not enough parameters", userId,
									  M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return ;
	}

	std::string channelName = parameters.at(0);
	int	channelId = channelDB.GetChannelIdByName(channelName);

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

	if ((channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY)
	 && !channelDB.IsUserOperator(channelId, userId))
	{
		SendErrorMessageToUser(channelName + " :You're not channel operator",
									  userId, M_ERR_CHANOPRIVSNEEDED, userId);
		return ;
	}

	if (trailing == "")
	{
		std::string topic = channelDB.GetChannelTopic(channelId);

		if (topic == "")
		{
			SendErrorMessageToUser(channelName + " :No topic is set",
										  userId, M_RPL_NOTOPIC, userId);
			return ;
		}

		SendErrorMessageToUser(channelName + " " + topic, userId,
									  M_RPL_TOPIC, userId);

		std::ostringstream timestamp;
		timestamp << std::time(0);
		std::string reply = channelName + " "
						  + userDB.GetNickName(channelDB.GetChannelTopicSetUser(channelId))
						  + " :" + timestamp.str();
		SendErrorMessageToUser(reply, userId, M_RPL_TOPICWHOTIME, userId);
		return;
	}

	if (channelDB.GetChannelTopic(channelId) != trailing)
	{
		channelDB.SetChannelTopic(channelId, trailing, userId);
		AnnounceFormattedToChannel("TOPIC " + channelName + " "
										+ channelDB.GetChannelTopic(channelId),
											channelId, userId);
	}
}
