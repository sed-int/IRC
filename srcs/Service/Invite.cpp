#include <string>
#include <vector>
#include "ChannelRepository.hpp"
#include "ChannelMode.hpp"
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Invite(int userId, const std::vector<std::string>& parameters)
{
	ChannelRepository&	channelDB = mChannels;
	UserRepository&		userDB = mUsers;

	if (parameters.size() < 2)
	{
		SendErrorMessageToUser("INVITE :Not enough parameters",
									  userId, M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return ;
	}

	const std::string&	inviteeNickname = parameters.at(0);
	int					inviteeId = userDB.GetUserIdByNickName(inviteeNickname);
	const std::string&	channelName = parameters.at(1);
	int					channelId = channelDB.GetChannelIdByName(channelName);

	if (channelId == -1)
	{
		SendErrorMessageToUser(channelName + " :No such channel",
									  userId, M_ERR_NOSUCHCHANNEL, userId);
		return ;
	}

	if (channelDB.IsUserInChannel(channelId, userId) == false)
	{
		SendErrorMessageToUser(channelName + " :You're not on that channel",
									  userId, M_ERR_NOTONCHANNEL, userId);
		return ;
	}

	if ((channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_INVITE_ONLY)
	 && channelDB.IsUserOperator(channelId, userId) == false)
	{
		SendErrorMessageToUser(channelName + " :You're not channel operator",
									  userId, M_ERR_CHANOPRIVSNEEDED, userId);
		return ;
	}

	if (channelDB.IsUserInChannel(channelId, inviteeId))
	{
		SendErrorMessageToUser(inviteeNickname + channelName
									+ " :is already on channel",
									  userId, M_ERR_NOTONCHANNEL, userId);
		return ;
	}

	channelDB.AddInvitedUserIntoChannel(channelId, inviteeId);
	SendErrorMessageToUser(inviteeNickname + " " + channelName,
								  userId, M_RPL_INVITING, userId);
	SendFormattedMessageToUser("INVITE " + inviteeNickname
									+ " :" + channelName,
									  userId, inviteeId);
}
