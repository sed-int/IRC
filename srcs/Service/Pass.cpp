#include <string>
#include "ErrorCodes.hpp"
#include "ReplyCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Pass(int userId, const std::vector<std::string>& parameters, const std::string& password)
{
	UserRepository&	userDB = mUsers;

	if (parameters.size() == 0)
	{
		SendErrorMessageToUser("PASS :Not enough parameters", userId,
									  M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}

	if (userDB.GetLoginStatus(userId))
	{
		SendErrorMessageToUser(":You may not reregister", userId,
									  M_ERR_ALREADYREGISTRED, userId);
		return ;
	}

	const std::string&	inputPassword = parameters.at(0);

	if (password != inputPassword)
	{
		SendErrorMessageToUser(":Password incorrect", userId,
									  M_ERR_PASSWDMISMATCH, userId);
		return ;
	}

	userDB.SetLoginStatus(userId, true);
	if (userDB.IsUserAuthorized(userId))
	{

		SendErrorMessageToUser(":Welcome to the "
									+ userDB.GetHostAddress(userId)
									+ " Network, "
									+ mUsers.GetNickName(userId),
									  userId, M_RPL_WELCOME, userId);
	}
}
