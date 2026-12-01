#include <string>
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::User(int userId, const std::vector<std::string>& parameters)
{
	UserRepository&	userDB = mUsers;

	if (parameters.size() < 3
	 || parameters.at(0).length() == 0)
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

	std::string userName = parameters.at(0);
	std::string hostName = parameters.at(1);
	std::string hostAddress = parameters.at(2);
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
