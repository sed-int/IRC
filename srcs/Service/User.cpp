#include <string>
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::User(int userId, const Protocol::UserRequest& request)
{
	UserRepository&	userDB = mUsers;

	if (request.missing)
	{
		SendErrorMessageToUser("USER :Not enough parameters", userId,
									  M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}
	if (userDB.IsUserAuthorized(userId))
	{
		SendErrorMessageToUser(":You may not reregister", userId,
									  M_ERR_ALREADYREGISTRED, userId);
		return ;
	}

	std::string userName = request.username;
	std::string hostName = request.hostname;
	std::string hostAddress = request.hostAddress;
	userDB.SetUserName(userId, userName);
	userDB.SetHostName(userId, hostName);
	userDB.SetHostAddress(userId, hostAddress);

	const std::string&	nickname = mUsers.GetNickName(userId);

	if (userDB.IsUserAuthorized(userId))
	{
		SendErrorMessageToUser(":Welcome to the "
									+ userDB.GetHostAddress(userId)
									+ " Network, " + nickname, userId,
									  M_RPL_WELCOME, userId);
	}
}
