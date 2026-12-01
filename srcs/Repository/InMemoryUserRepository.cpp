#include <limits>
#include <map>
#include "RepositoryFactory.hpp"

namespace
{
struct UserData
{
    int socketFd;
    bool loggedIn;
    bool userNameSet;
    bool nickNameSet;
    std::string userName, nickName, hostName, hostAddress;
    explicit UserData(int fd = -1)
        : socketFd(fd), loggedIn(false), userNameSet(false), nickNameSet(false) {}
};
class InMemoryUserRepository : public UserRepository
{
public:
	InMemoryUserRepository() : mNextId(100000) {}
	virtual bool ConnectUser(int socketFd);
	virtual int RemoveUserData(int userId);
	virtual bool IsUserIdValid(int userId) const;
	virtual void SetLoginStatus(int userId, bool value);
	virtual bool GetLoginStatus(int userId) const;
	virtual bool IsUserAuthorized(int userId) const;
	virtual void SetUserName(int userId, const std::string& name);
	virtual std::string GetUserName(int userId) const;
	virtual void SetNickName(int userId, const std::string& name);
	virtual std::string GetNickName(int userId) const;
	virtual void SetHostName(int userId, const std::string& name);
	virtual std::string GetHostName(int userId) const;
	virtual void SetHostAddress(int userId, const std::string& address);
	virtual std::string GetHostAddress(int userId) const;
	virtual int GetUserIdByNickName(const std::string& nickName) const;
	virtual int GetUserIdBySocketId(int socketId) const;
	virtual int GetSocketIdByUserId(int userId) const;

private:
	typedef std::map<int, UserData> Users;
	Users mUsers;
	std::map<std::string, int> mNicknames;
	std::map<int, int> mSockets;
	int mNextId;
};
}

bool InMemoryUserRepository::ConnectUser(int socketFd)
{
    if (socketFd < 0 || mSockets.count(socketFd) || mNextId == std::numeric_limits<int>::max())
        return false;
    const int id = mNextId;
    mUsers.insert(std::make_pair(id, UserData(socketFd)));
    try { mSockets.insert(std::make_pair(socketFd, id)); }
    catch (...) { mUsers.erase(id); throw; }
    ++mNextId;
    return true;
}

int InMemoryUserRepository::RemoveUserData(int userId)
{
    Users::iterator it = mUsers.find(userId);
    if (it == mUsers.end()) return -1;
    const int socketFd = it->second.socketFd;
    mNicknames.erase(it->second.nickName);
    mSockets.erase(socketFd);
    mUsers.erase(it);
    return socketFd;
}

bool InMemoryUserRepository::IsUserIdValid(int userId) const
{ return mUsers.count(userId) != 0; }

void InMemoryUserRepository::SetLoginStatus(int userId, bool value)
{
    Users::iterator it = mUsers.find(userId);
    if (it != mUsers.end()) it->second.loggedIn = value;
}

bool InMemoryUserRepository::GetLoginStatus(int userId) const
{
    Users::const_iterator it = mUsers.find(userId);
    return it != mUsers.end() && it->second.loggedIn;
}

bool InMemoryUserRepository::IsUserAuthorized(int userId) const
{
    Users::const_iterator it = mUsers.find(userId);
    return it != mUsers.end() && it->second.loggedIn
        && it->second.userNameSet && it->second.nickNameSet;
}

void InMemoryUserRepository::SetNickName(int userId, const std::string& name)
{
    if (name.empty()) return;
    Users::iterator it = mUsers.find(userId);
    if (it == mUsers.end()) return;
    std::map<std::string, int>::const_iterator existing = mNicknames.find(name);
    if (existing != mNicknames.end() && existing->second != userId) return;
    if (it->second.nickName == name) return;
    std::string newName(name);
    mNicknames.insert(std::make_pair(name, userId));
    mNicknames.erase(it->second.nickName);
    it->second.nickName.swap(newName);
    it->second.nickNameSet = true;
}

int InMemoryUserRepository::GetUserIdByNickName(const std::string& name) const
{
    std::map<std::string, int>::const_iterator it = mNicknames.find(name);
    return it == mNicknames.end() ? -1 : it->second;
}

int InMemoryUserRepository::GetUserIdBySocketId(int socketId) const
{
    std::map<int, int>::const_iterator it = mSockets.find(socketId);
    return it == mSockets.end() ? -1 : it->second;
}

int InMemoryUserRepository::GetSocketIdByUserId(int userId) const
{
    Users::const_iterator it = mUsers.find(userId);
    return it == mUsers.end() ? -1 : it->second.socketFd;
}

void InMemoryUserRepository::SetUserName(int userId, const std::string& value)
{
    Users::iterator it = mUsers.find(userId);
    if (it == mUsers.end()) return;
    it->second.userName = value;
    it->second.userNameSet = true;
}

void InMemoryUserRepository::SetHostName(int userId, const std::string& value)
{
    Users::iterator it = mUsers.find(userId);
    if (it == mUsers.end()) return;
    it->second.hostName = value;
}

void InMemoryUserRepository::SetHostAddress(int userId, const std::string& value)
{
    Users::iterator it = mUsers.find(userId);
    if (it == mUsers.end()) return;
    it->second.hostAddress = value;
}

std::string InMemoryUserRepository::GetUserName(int userId) const
{
    Users::const_iterator it = mUsers.find(userId);
    return it == mUsers.end() ? "" : it->second.userName;
}

std::string InMemoryUserRepository::GetNickName(int userId) const
{
    Users::const_iterator it = mUsers.find(userId);
    return it == mUsers.end() ? "" : it->second.nickName;
}

std::string InMemoryUserRepository::GetHostName(int userId) const
{
    Users::const_iterator it = mUsers.find(userId);
    return it == mUsers.end() ? "" : it->second.hostName;
}

std::string InMemoryUserRepository::GetHostAddress(int userId) const
{
    Users::const_iterator it = mUsers.find(userId);
    return it == mUsers.end() ? "" : it->second.hostAddress;
}

std::auto_ptr<UserRepository> CreateUserRepository()
{ return std::auto_ptr<UserRepository>(new InMemoryUserRepository()); }
