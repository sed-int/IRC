#include <string>
#include "UserRepository.hpp"
#include "ChatService.hpp"

void ChatService::Cap(int userId)
{

	SendMessageToUser(":localhost CAP * LS :None", userId);
}
