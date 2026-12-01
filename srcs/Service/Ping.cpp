#include <string>
#include "ErrorCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Ping(int userId, const std::vector<std::string>& parameters)
{
	UserRepository&			userDB = mUsers;

	if (parameters.size() == 0)
	{
		SendErrorMessageToUser("PING :Not enough parameters",
									  userId, M_ERR_NEEDMOREPARAMS, userId);
		return ;
	}

	if (userDB.IsUserAuthorized(userId) == false)
	{
		SendErrorMessageToUser("You have not registered", userId,
									   M_ERR_NOTREGISTERED, userId);
		return ;
	}

	const std::string&	token = parameters.at(0);
	std::string	hostname
		= userDB.GetNickName(userId)
		+ "!" + userDB.GetUserName(userId)
		+ "@" + userDB.GetHostAddress(userId);

	std::string	sendingMessage
		= ":" + hostname
		+ " PONG " + hostname
		+ " " + token;
	SendMessageToUser(sendingMessage, userId);
}
