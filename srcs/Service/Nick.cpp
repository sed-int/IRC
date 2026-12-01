#include <string>
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

bool ChatService::isValidName(std::string nickname)
{
	char firstChar = nickname.at(0);

	if (firstChar == '#' || firstChar == '&' || firstChar == ':')
	{
		return false;
	}

	return true;
}

void ChatService::Nick(int userId, const std::vector<std::string>& parameters)
{
	UserRepository&		userDB = mUsers;

	if (parameters.empty())
	{
		SendErrorMessageToUser(":No nickname given", userId,
									  M_ERR_NONICKNAMEGIVEN, userId);
		return ;
	}

	std::string nickname = parameters.at(0);

	if (isValidName(nickname) == false)
	{
		SendErrorMessageToUser(nickname + " :Erroneus nickname",
									  userId, M_ERR_ERRONEUSNICKNAME, userId);
		return ;
	}
	if (userDB.GetUserIdByNickName(nickname) != -1)
	{
		SendErrorMessageToUser(nickname + " :Nickname is already in use",
									  userId, M_ERR_NICKNAMEINUSE, userId);
		return ;
	}

	userDB.SetNickName(userId, nickname);
	if (userDB.IsUserAuthorized(userId))
	{
		SendErrorMessageToUser(":Welcome to the "
									+ userDB.GetHostAddress(userId)
									+ " Network, " + nickname, userId,
									  M_RPL_WELCOME, userId);
	}
}
