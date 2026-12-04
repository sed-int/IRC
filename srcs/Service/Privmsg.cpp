#include <algorithm>
#include <string>
#include "ChannelRepository.hpp"
#include "ErrorCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Privmsg(int userId, const Protocol::PrivmsgRequest& request)
{
	UserRepository&		userDB = mUsers;
	ChannelRepository&	channelDB = mChannels;

	if (request.missing)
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

	const auto& receivers = request.targets;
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
		const std::string&	msg = request.body;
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
