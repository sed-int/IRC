#include <algorithm>
#include <string>
#include "ChannelRepository.hpp"
#include "ErrorCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::split(const std::string& str, char delimiter, std::vector<std::string>& result)
{
	std::string::const_iterator	start = str.begin();
	std::string::const_iterator	end = str.begin();

	while (end != str.end())
	{
		end = std::find(start, str.end(), delimiter);
		result.push_back(std::string(start, end));
		start = end + 1;
	}
}

void ChatService::Privmsg(int userId, const std::vector<std::string>& parameters, const std::string& trailing)
{
	UserRepository&		userDB = mUsers;
	ChannelRepository&	channelDB = mChannels;

	if (parameters.size() == 0)
	{
		SendErrorMessageToUser(":Not enough parameters", userId,
									  M_ERR_NEEDMOREPARAMS, userId);
		return;
	}

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return;
	}

	std::vector<std::string> receivers;
	split(parameters[0], ',', receivers);
	if (receivers.size() == 0)
	{
		SendErrorMessageToUser(":Not enough parameters", userId,
									  M_ERR_NEEDMOREPARAMS, userId);
		return;
	}
	for (std::vector<std::string>::const_iterator it = receivers.begin();
		 it != receivers.end(); ++it)
	{
		if (it->empty())
		{
			continue;
		}
		const std::string&	receiver = *it;
		const std::string&	msg = trailing;
		if (receiver[0] == '#')
		{
			int channelId = channelDB.GetChannelIdByName(receiver);
			if (channelId == -1)
			{
				SendErrorMessageToUser(receiver + " :No such channel", userId,
											  M_ERR_NOSUCHCHANNEL, userId);
				continue;
			}

			SendChannelMessage(channelId, userId, "PRIVMSG " + receiver + " " + msg);
		}
		else
		{
			int receiverId = userDB.GetUserIdByNickName(receiver);
			if (receiverId == -1)
			{
				SendErrorMessageToUser(receiver + " :No such nick/channel",
											  userId, M_ERR_NOSUCHNICK, userId);
				continue;
			}
			SendFormattedMessageToUser("PRIVMSG " + receiver + " " + msg,
											  userId, receiverId);
		}
	}
}
