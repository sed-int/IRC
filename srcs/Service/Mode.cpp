#include <limits>
#include <string>
#include <vector>
#include "ChannelRepository.hpp"
#include "ChannelMode.hpp"
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Mode(int userId, const Protocol::ModeRequest& request)
{
	UserRepository&	userDB = mUsers;

	if (request.missing)
	{
		SendErrorMessageToUser("Not enough parameters for MODE command",
									   userId, M_ERR_NEEDMOREPARAMS,
									   userId);
		return ;
	}

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return ;
	}

    if (request.channelTarget) applyChannelMode(userId, request);
}

void ChatService::applyChannelMode(int userId, const Protocol::ModeRequest& request)
{
	ChannelRepository&	channelDB = mChannels;

	const std::string& channelName = request.target;

	int	channelId = channelDB.GetChannelIdByName(channelName);
	if (channelId == -1)
	{
		SendErrorMessageToUser(channelDB.GetChannelName(channelId)
									+ " :No such channel",
									  userId, M_ERR_NOSUCHCHANNEL, userId);
		return ;
	}

	if (request.query)
	{
		std::string	modeis;
		unsigned int	flags = channelDB.GetChannelFlag(channelId);
		if (flags != 0)
			modeis = "+";
		if (flags & M_FLAG_CHANNEL_INVITE_ONLY)
			modeis = modeis + "i";
		if (flags & M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY)
			modeis = modeis + "t";
		if (flags & M_FLAG_CHANNEL_PASSWORD_CHECK_ON)
			modeis = modeis + "k";
		if (flags & M_FLAG_CHANNEL_MAX_USER_LIMIT_ON)
			modeis = modeis + "l";
		SendErrorMessageToUser(channelName + " " + modeis,
									  userId, M_RPL_CHANNELMODEIS, userId);
		SendErrorMessageToUser(channelName + " "
									+ channelDB.GetCreatedTimeStampOfChannel(channelId),
									  userId, M_RPL_CREATIONTIME, userId);
		return ;
	}

    if (request.syntaxError == Protocol::ModeSyntaxError::InvalidSign) {
        SendErrorMessageToUser(":Invalid command value", userId, M_ERR_NEEDMOREPARAMS, userId);
        return;
    }
    if (request.syntaxError == Protocol::ModeSyntaxError::UnknownMode) {
        SendErrorMessageToUser(std::string(1, request.unknownMode) + " :is unknown mode char to me",
                               userId, M_ERR_UNKNOWNMODE, userId);
        return;
    }

	if (channelDB.IsUserOperator(channelId, userId) == false)
	{
		SendErrorMessageToUser(channelDB.GetChannelName(channelId)
									+ " :You're not channel operator",
									  userId, M_ERR_CHANOPRIVSNEEDED, userId);
		return ;
	}
    if (!checkModeOperations(request.operations, userId, channelId)) return;
    executeChannelMode(request.operations, userId, channelId);
}

bool ChatService::checkModeOperations(const std::vector<Protocol::ModeOperation>& operations,
                                      int userId, int channelId)
{
    const auto channelName = mChannels.GetChannelName(channelId);
    const auto flags = mChannels.GetChannelFlag(channelId);
    // Preserve ordered validation against the state before any operation executes.
    for (const auto& operation : operations) {
        if (operation.error == Protocol::ModeArgumentError::Missing) {
            SendErrorMessageToUser("Not enough parameters for MODE command",
                                  userId, M_ERR_NEEDMOREPARAMS, userId);
            return false;
        }
        if (operation.mode == "+l" && (operation.error == Protocol::ModeArgumentError::InvalidLimit
            || operation.limit < mChannels.GetCurrentUsersInChannel(channelId))) {
            SendErrorMessageToUser(channelName + " :Invalid parameter value for +l",
                                  userId, M_ERR_NEEDMOREPARAMS, userId);
            return false;
        }
        if (operation.mode == "+o"
            && !mChannels.IsUserInChannel(channelId, mUsers.GetUserIdByNickName(operation.argument))) {
            SendErrorMessageToUser(operation.argument + " " + channelName + " :They aren't on that channel",
                                  userId, M_ERR_USERNOTINCHANNEL, userId);
            return false;
        }
        const char* error = nullptr;
        if (operation.mode == "-k" && !(flags & M_FLAG_CHANNEL_PASSWORD_CHECK_ON))
            error = " :No password is set";
        else if (operation.mode == "-l" && !(flags & M_FLAG_CHANNEL_MAX_USER_LIMIT_ON))
            error = " :User limit is net set";
        else if (operation.mode == "-i" && !(flags & M_FLAG_CHANNEL_INVITE_ONLY))
            error = " :Invite only mode is not set";
        else if (operation.mode == "+t" && (flags & M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY))
            error = " :Topic operator only mode is already set";
        else if (operation.mode == "-t" && !(flags & M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY))
            error = " :Topic operator only mode is not set";
        if (error) {
            SendErrorMessageToUser(channelName + error, userId, M_ERR_CHANOPRIVSNEEDED, userId);
            return false;
        }
    }
    return true;
}

void ChatService::executeChannelMode(const std::vector<Protocol::ModeOperation>& operations, int userId, int channelId)
{
	UserRepository&		userDB = mUsers;
	ChannelRepository&	channelDB = mChannels;
	std::string	channelName = channelDB.GetChannelName(channelId);

	for (const auto& operation : operations)
	{
		if (operation.mode == "+i")
		{
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_INVITE_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +i on " + channelName
					,channelId, userId);
		}
		else if (operation.mode == "-i")
		{
			channelDB.RemoveChannelFlag(channelId, M_FLAG_CHANNEL_INVITE_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has removed mode +i on " + channelName
					,channelId, userId);
		}
		else if (operation.mode == "+t")
		{
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +t on " + channelName
					,channelId, userId);
		}
		else if (operation.mode == "-t")
		{
			channelDB.RemoveChannelFlag(channelId, M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has removed mode -t on " + channelName
					,channelId, userId);
		}
		else if (operation.mode == "+k")
		{
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_PASSWORD_CHECK_ON);
			channelDB.SetChannelPassword(channelId, operation.argument);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +k on " + channelName
					,channelId, userId);
		}
		else if (operation.mode == "-k")
		{
			channelDB.RemoveChannelFlag(channelId, M_FLAG_CHANNEL_PASSWORD_CHECK_ON);
			channelDB.SetChannelPassword(channelId, "");
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has removed mode -k on " + channelName
					,channelId, userId);
		}
		else if (operation.mode == "+o")
		{
			const int targetUserId = userDB.GetUserIdByNickName(operation.argument);
			if (targetUserId == -1)
			{
				// 401 A X :No such nick
				SendErrorMessageToUser(operation.argument + " :No such nick",
											  userId, M_ERR_NOSUCHNICK, userId);
			}
			else
			{
				channelDB.AddOperatorIntoChannel(channelId, targetUserId);
				AnnounceFormattedToChannel(
						"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
						+ " has given channel operator status to " + operation.argument + " on " + channelName
						,channelId, userId);
			}
		}
		else if (operation.mode == "-o")
		{
			const int targetUserId = userDB.GetUserIdByNickName(operation.argument);
			if (targetUserId == -1)
			{
				// 401 A X :No such nick
				SendErrorMessageToUser(operation.argument + " :No such nick",
											  userId, M_ERR_NOSUCHNICK, userId);
			}
			else
			{
				channelDB.RemoveOperatorFromChannel(channelId, targetUserId);
				AnnounceFormattedToChannel(
						"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
						+ " has taken channel operator status to " + operation.argument + " on " + channelName
						,channelId, userId);
			}
		}
		else if (operation.mode == "+l")
		{
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_MAX_USER_LIMIT_ON);
			channelDB.SetMaxUsersInChannel(channelId, operation.limit);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +l " + operation.argument + " on " + channelName
					,channelId, userId);
		}
		else if (operation.mode == "-l")
		{
			channelDB.RemoveChannelFlag(channelId, M_FLAG_CHANNEL_MAX_USER_LIMIT_ON);
			channelDB.SetMaxUsersInChannel(channelId, std::numeric_limits<unsigned int>::max());
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has removed mode -l on " + channelName
					,channelId, userId);
		}
	}
}
