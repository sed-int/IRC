#include <sstream>
#include <limits>
#include <string>
#include <vector>
#include "ChannelRepository.hpp"
#include "ChannelMode.hpp"
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Mode(int userId, const std::vector<std::string>& parameters)
{
	UserRepository&	userDB = mUsers;

	if (parameters.size() < 1)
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

	if (parameters[0][0] != '#'
	 && parameters[0][0] != '&')
	{
		applyUserMode();
	}
	else
	{
		applyChannelMode(userId, parameters);
	}
}

void ChatService::applyUserMode()
{

}

void ChatService::applyChannelMode(int userId, const std::vector<std::string>& parameters)
{
	ChannelRepository&	channelDB = mChannels;

	std::string	channelName = parameters[0];

	int	channelId = channelDB.GetChannelIdByName(channelName);
	if (channelId == -1)
	{
		SendErrorMessageToUser(channelDB.GetChannelName(channelId)
									+ " :No such channel",
									  userId, M_ERR_NOSUCHCHANNEL, userId);
		return ;
	}

	if (parameters.size() < 2)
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

	std::string command = parameters[1];
	if (command[0] != '+' && command[0] != '-')
	{
		SendErrorMessageToUser(":Invalid command value", userId,
									  M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}

	Tokens	commandVec;
	if (divideCommands(&commandVec, command, userId) == false)
	{
		return ;
	}

	if (channelDB.IsUserOperator(channelId, userId) == false)
	{
		SendErrorMessageToUser(channelDB.GetChannelName(channelId)
									+ " :You're not channel operator",
									  userId, M_ERR_CHANOPRIVSNEEDED, userId);
		return ;
	}
	Tokens	parametersVec = Tokens(parameters.begin() + 2,
			parameters.end());
	if (checkParameters(commandVec, parametersVec, userId, channelId) == false)
	{
		return ;
	}

	executeChannelMode(commandVec, parametersVec, userId, channelId);
}

bool ChatService::divideCommands(Tokens* vec, const std::string& commands, int userId)
{
	static const std::string	commandLUT = "itkol";
	std::string					sign(1, commands[0]);
	std::string					buffer;
	std::string					commandsNoSign = commands.substr(1);

	(*vec).clear();
	for (std::size_t i = 0; i < commandsNoSign.size(); ++i)
	{
		bool	exist = false;
		for (std::size_t j = 0; j < commandLUT.size(); ++j)
		{
			if (commandsNoSign[i] == commandLUT[j])
			{
				buffer = sign + commandsNoSign[i];
				(*vec).push_back(buffer);
				exist = true;
				break;
			}
		}
		if (exist == false)
		{
			(*vec).clear();
			SendErrorMessageToUser(std::string(1, commandsNoSign[i])
													   + " :is unknown mode char to me",
														 userId, M_ERR_UNKNOWNMODE, userId);
			return (false);
		}
	}
	return (true);
}

bool ChatService::checkParameters(const Tokens& command, const Tokens& parameter, int userId, int channelId)
{
	UserRepository&		userDB = mUsers;
	ChannelRepository&	channelDB = mChannels;

	Tokens::const_iterator	pit = parameter.begin();

	for (Tokens::const_iterator it = command.begin(); it != command.end(); ++it)
	{
		if (*it == "+k")
		{
			if (pit == parameter.end() || (*pit).empty())
			{
				SendErrorMessageToUser("Not enough parameters for MODE command",
											  userId, M_ERR_NEEDMOREPARAMS, userId);
				return (false);
			}
			++pit;
		}
		else if (*it == "-k")
		{
			if ((channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_PASSWORD_CHECK_ON) == 0)
			{
				SendErrorMessageToUser(channelDB.GetChannelName(channelId)
											+ " :No password is set",
											  userId, M_ERR_CHANOPRIVSNEEDED, userId);
				return (false);
			}
		}
		else if (*it == "+o")
		{
			if (pit == parameter.end() || (*pit).empty())
			{
				SendErrorMessageToUser("Not enough parameters for MODE command",
											  userId, M_ERR_NEEDMOREPARAMS, userId);
				return (false);
			}
			if (channelDB.IsUserInChannel(channelId, userDB.GetUserIdByNickName(*pit)) == false)
			{
				SendErrorMessageToUser(*pit + " " + channelDB.GetChannelName(channelId)
											+ " :They aren't on that channel",
											  userId, M_ERR_USERNOTINCHANNEL, userId);
				return (false);
			}
			++pit;
		}
		else if (*it == "-o")
		{
			if (pit == parameter.end() || (*pit).empty())
			{
				SendErrorMessageToUser("Not enough parameters for MODE command",
											  userId, M_ERR_NEEDMOREPARAMS, userId);
				return (false);
			}
			++pit;
		}
		else if (*it == "+l")
		{
			if (pit == parameter.end() || (*pit).empty())
			{
				SendErrorMessageToUser("Not enough parameters for MODE command",
											  userId, M_ERR_NEEDMOREPARAMS, userId);
				return (false);
			}

			std::istringstream	iss(*pit);
			unsigned long	buffer = 0;
			iss >> buffer;
			if (iss.fail() || !iss.eof() || (*pit)[0] == '-' || buffer == 0 || buffer > std::numeric_limits<unsigned int>::max()
					|| buffer < channelDB.GetCurrentUsersInChannel(channelId))
			{
				SendErrorMessageToUser(channelDB.GetChannelName(channelId)
											+ " :Invalid parameter value for +l",
											  userId, M_ERR_NEEDMOREPARAMS, userId);
				return (false);
			}
			++pit;
		}
		else if (*it == "-l")
		{
			if ((channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_MAX_USER_LIMIT_ON) == 0)
			{
				SendErrorMessageToUser(channelDB.GetChannelName(channelId)
											+ " :User limit is net set",
											  userId, M_ERR_CHANOPRIVSNEEDED, userId);
				return (false);
			}
		}
		else if (*it == "-i")
		{
			if ((channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_INVITE_ONLY) == 0)
			{
				SendErrorMessageToUser(channelDB.GetChannelName(channelId)
											+ " :Invite only mode is not set",
											  userId, M_ERR_CHANOPRIVSNEEDED, userId);
				return (false);
			}
		}
		else if (*it == "+t")
		{
			if ((channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY) != 0)
			{
				SendErrorMessageToUser(channelDB.GetChannelName(channelId)
											+ " :Topic operator only mode is already set",
											  userId, M_ERR_CHANOPRIVSNEEDED, userId);
				return (false);
			}
		}
		else if (*it == "-t")
		{
			if ((channelDB.GetChannelFlag(channelId) & M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY) == 0)
			{
				SendErrorMessageToUser(channelDB.GetChannelName(channelId)
											+ " :Topic operator only mode is not set",
											  userId, M_ERR_CHANOPRIVSNEEDED, userId);
				return (false);
			}
		}
	}
	return (true);
}

void ChatService::executeChannelMode(const Tokens& command, const Tokens& parameter, int userId, int channelId)
{
	UserRepository&		userDB = mUsers;
	ChannelRepository&	channelDB = mChannels;
	std::string	channelName = channelDB.GetChannelName(channelId);

	Tokens::const_iterator	pit = parameter.begin();

	for (Tokens::const_iterator it = command.begin(); it != command.end(); ++it)
	{
		if (*it == "+i")
		{
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_INVITE_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +i on " + channelName
					,channelId, userId);
		}
		else if (*it == "-i")
		{
			channelDB.RemoveChannelFlag(channelId, M_FLAG_CHANNEL_INVITE_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has removed mode +i on " + channelName
					,channelId, userId);
		}
		else if (*it == "+t")
		{
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +t on " + channelName
					,channelId, userId);
		}
		else if (*it == "-t")
		{
			channelDB.RemoveChannelFlag(channelId, M_FLAG_CHANNEL_TOPIC_OPERATOR_ONLY);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has removed mode -t on " + channelName
					,channelId, userId);
		}
		else if (*it == "+k")
		{
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_PASSWORD_CHECK_ON);
			channelDB.SetChannelPassword(channelId, *pit++);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +k on " + channelName
					,channelId, userId);
		}
		else if (*it == "-k")
		{
			channelDB.RemoveChannelFlag(channelId, M_FLAG_CHANNEL_PASSWORD_CHECK_ON);
			channelDB.SetChannelPassword(channelId, "");
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has removed mode -k on " + channelName
					,channelId, userId);
		}
		else if (*it == "+o")
		{
			const int targetUserId = userDB.GetUserIdByNickName(*pit);
			if (targetUserId == -1)
			{
				// 401 A X :No such nick
				SendErrorMessageToUser(*pit + " :No such nick",
											  userId, M_ERR_NOSUCHNICK, userId);
			}
			else
			{
				channelDB.AddOperatorIntoChannel(channelId, targetUserId);
				AnnounceFormattedToChannel(
						"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
						+ " has given channel operator status to " + *pit + " on " + channelName
						,channelId, userId);
				++pit;
			}
		}
		else if (*it == "-o")
		{
			const int targetUserId = userDB.GetUserIdByNickName(*pit);
			if (targetUserId == -1)
			{
				// 401 A X :No such nick
				SendErrorMessageToUser(*pit + " :No such nick",
											  userId, M_ERR_NOSUCHNICK, userId);
			}
			else
			{
				channelDB.RemoveOperatorFromChannel(channelId, targetUserId);
				AnnounceFormattedToChannel(
						"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
						+ " has taken channel operator status to " + *pit + " on " + channelName
						,channelId, userId);
				++pit;
			}
		}
		else if (*it == "+l")
		{
			std::istringstream	iss(*pit);
			unsigned int		limit;

			iss >> limit;
			channelDB.AddChannelFlag(channelId, M_FLAG_CHANNEL_MAX_USER_LIMIT_ON);
			channelDB.SetMaxUsersInChannel(channelId, limit);
			AnnounceFormattedToChannel(
					"NOTICE " + channelName + " :" + userDB.GetNickName(userId)
					+ " has set mode +l " + *pit + " on " + channelName
					,channelId, userId);
			++pit;
		}
		else if (*it == "-l")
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
