#include <string>
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Nick(int userId, const Protocol::NickRequest& request)
{
	UserRepository&		userDB = mUsers;

	if (!request.nickname)
	{
		SendErrorMessageToUser(":No nickname given", userId,
									  M_ERR_NONICKNAMEGIVEN, userId);
		return ;
	}

	std::string nickname = *request.nickname;

	if (!request.validName)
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
