#ifndef USERREPOSITORY_HPP
#define USERREPOSITORY_HPP

#include <string>

class UserRepository
{
public:
	virtual ~UserRepository() {}

	virtual bool ConnectUser(int socketFd) = 0;
	virtual int RemoveUserData(int userId) = 0;
	virtual bool IsUserIdValid(int userId) const = 0;
	virtual void SetLoginStatus(int userId, bool value) = 0;
	virtual bool GetLoginStatus(int userId) const = 0;
	virtual bool IsUserAuthorized(int userId) const = 0;
	virtual void SetUserName(int userId, const std::string& name) = 0;
	virtual std::string GetUserName(int userId) const = 0;
	virtual void SetNickName(int userId, const std::string& name) = 0;
	virtual std::string GetNickName(int userId) const = 0;
	virtual void SetHostName(int userId, const std::string& name) = 0;
	virtual std::string GetHostName(int userId) const = 0;
	virtual void SetHostAddress(int userId, const std::string& address) = 0;
	virtual std::string GetHostAddress(int userId) const = 0;
	virtual int GetUserIdByNickName(const std::string& nickName) const = 0;
	virtual int GetUserIdBySocketId(int socketId) const = 0;
	virtual int GetSocketIdByUserId(int userId) const = 0;
};

#endif
