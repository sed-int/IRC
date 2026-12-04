#include <string>
#include "ErrorCodes.hpp"
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Ping(int userId, const Protocol::PingRequest& request)
{
	UserRepository&			userDB = mUsers;

	if (!request.token)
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

	const std::string&	token = *request.token;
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
