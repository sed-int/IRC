#include <arpa/inet.h>
#include <ctime>
#include <fcntl.h>
#include <iostream>
#include <netdb.h>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include "CommandDispatcher.hpp"
#include "ChatService.hpp"
#include "OutgoingMessageQueue.hpp"
#include <cerrno>
#include "Constant.hpp"
#include "IEventPoller.hpp"
#include "MonotonicClock.hpp"
#include "FixedBufferArray.hpp"
#include "Message.hpp"
#include "Server.hpp"
#include "UserRepository.hpp"

namespace
{
	int			getServerSocket(void);
	void		setSocketAddress(struct sockaddr_in& address, int port);
	void		bindServerSocket(int fd, struct sockaddr_in& address);
	void		listenServerSocket(int fd);
}

#ifdef LOG_ON
namespace
{
	void	printSocketMessage(const std::string& message);
}
#endif

Server::Server(int port, UserRepository& users, ChatService& chat,
               CommandDispatcher& commands, OutgoingMessageQueue& output,
               IEventPoller& poller)
    : mUsers(users), mChat(chat), mCommands(commands), mOutput(output),
      mPoller(poller), mServerFd(getServerSocket())
{
    try
    {
        struct sockaddr_in address;
        setSocketAddress(address, port);
        bindServerSocket(mServerFd, address);
        listenServerSocket(mServerFd);
        mHostAddress = "localhost";
        mHostPort = port;
        std::ostringstream oss;
        oss << mHostPort;
        mHostPortString = oss.str();
        mPoller.Add(mServerFd);
    }
    catch (...) { close(mServerFd); throw; }
}

Server::~Server(void)
{
    while (!mClientFds.empty())
    {
        try { CloseClientConnection(*mClientFds.begin()); }
        catch (...) {} // Transport cleanup precedes operations that can throw.
    }
    try { mPoller.Remove(mServerFd); } catch (...) {}
    close(mServerFd);
}

void	Server::RunServer(const volatile sig_atomic_t& stopRequested)
{
	while (!stopRequested)
	{
		waitEvent();
	}
}


void Server::CloseClientConnection(int clientFd)
{
    if (mClientFds.count(clientFd) == 0) return;
    const int userId = mUsers.GetUserIdBySocketId(clientFd);
    bool removeFailed = false;
    try { mPoller.Remove(clientFd); } catch (...) { removeFailed = true; }
    close(clientFd);
    mClientFds.erase(clientFd);
    mDeadlines.Cancel(clientFd);
    mReadBuffers.erase(clientFd);
    mReadSocketBuffers.erase(clientFd);
    mOutput.Close(clientFd);
    mChat.RemoveUser(userId);
    if (removeFailed) throw std::runtime_error("Failed to remove socket interest");
}

void	Server::CloseAllClientConnection(void)
{
	std::set<int>::iterator it = mClientFds.begin();
	while (it != mClientFds.end())
	{
		std::set<int>::iterator	clientFd = it;
		++it;
		Server::CloseClientConnection(*clientFd);
	}
}

void		Server::SetServerPassword(const std::string& password) { mPassword = password; }
std::string	Server::GetServerPassword(void) { return (mPassword); }
uint16_t	Server::GetHostPortNumber(void) const { return (mHostPort); }
std::string	Server::GetHostAddress(void) const { return (mHostAddress); }
std::string	Server::GetHostPort(void) const { return (mHostPortString); }


void Server::waitEvent(void)
{
    const std::vector<int>& pendingWrites = mOutput.GetPendingWrites();
    for (size_t i = 0; i < pendingWrites.size(); ++i)
        if (mClientFds.count(pendingWrites[i]))
            mPoller.SetWriteEnabled(pendingWrites[i], true);
    mOutput.ClearPendingWrites();

    std::vector<SocketEvent> events;
    mPoller.Wait(events, mDeadlines.NextWaitMs(MonotonicMilliseconds(), 200));
    bool acceptPending = false;
    for (size_t i = 0; i < events.size(); ++i)
    {
        const SocketEvent& event = events[i];
        const int fd = event.fd;
        if (fd == mServerFd)
        {
            if (event.error || event.peerClosed)
                throw std::runtime_error("Listening socket failed");
            acceptPending = acceptPending || event.readable;
            continue;
        }
        if (!mClientFds.count(fd)) continue;
        if (event.error) { CloseClientConnection(fd); continue; }
        if (event.peerClosed)
        {
            // EOF can accompany final IRC commands. Drain before closing.
            while (mClientFds.count(fd))
            {
                char byte;
                const ssize_t pending = recv(fd, &byte, 1, MSG_PEEK);
                if (pending > 0) handleRead(fd);
                else if (pending < 0 && errno == EINTR) continue;
                else { CloseClientConnection(fd); break; }
            }
            continue;
        }
        if (event.readable) handleRead(fd);
        if (event.writable && mClientFds.count(fd)) handleWrite(fd);
    }
    std::vector<int> expired;
    mDeadlines.GetExpired(MonotonicMilliseconds(), expired);
    for (size_t i = 0; i < expired.size(); ++i) CloseClientConnection(expired[i]);
    // Do not reuse a descriptor until all old events and deadlines are handled.
    if (acceptPending) acceptConnection();
}

void Server::acceptConnection(void)
{
    struct sockaddr_in clientAddr;
    socklen_t clientLen = sizeof(clientAddr);
    const int clientFd = accept(mServerFd, reinterpret_cast<struct sockaddr*>(&clientAddr), &clientLen);
    if (clientFd < 0) return;
    bool tracked = false;
    try
    {
        mClientFds.insert(clientFd);
        tracked = true;
        const int flags = fcntl(clientFd, F_GETFL);
        if (flags == -1 || fcntl(clientFd, F_SETFL, flags | O_NONBLOCK) == -1)
            throw std::runtime_error("Failed to set nonblocking socket");
        mPoller.Add(clientFd);
        mOutput.Open(clientFd);
        mDeadlines.Schedule(clientFd, MonotonicMilliseconds(),
                            M_SERVER_CONNECTION_TIMEOUT_SECONDS * 1000);
        if (!mUsers.ConnectUser(clientFd)) CloseClientConnection(clientFd);
    }
    catch (...)
    {
        if (mClientFds.count(clientFd))
        {
            try { CloseClientConnection(clientFd); } catch (...) {}
        }
        else if (!tracked) close(clientFd);
        throw;
    }
}

void	Server::handleRead(int clientFd)
{
	static const size_t		bufferSize = M_SERVER_READ_BUFFER_SIZE;
	ssize_t					bytes_read = read(clientFd,
											  mReadSocketBuffers[clientFd].buffer,
											  bufferSize - 1);
	UserRepository&					userDB = mUsers;

	if (bytes_read > 0)
	{
		mReadSocketBuffers[clientFd].buffer[bytes_read] = '\0';
		mReadBuffers[clientFd].append(mReadSocketBuffers[clientFd].buffer, bytes_read);

#ifdef LOG_ON
		printSocketMessage(mReadSocketBuffers[clientFd].buffer);
#endif

		size_t	end_of_msg = mReadBuffers[clientFd].find("\r\n");
		while (end_of_msg != std::string::npos)
		{
			if (end_of_msg > M_IRC_MAX_MESSAGE_LENGTH)
			{
				CloseClientConnection(clientFd);
				return ;
			}
			std::string message = mReadBuffers[clientFd].substr(0, end_of_msg);
#ifdef LOG_ON
			std::cout << "\033[33m<recv> " << message << "\033[0m" << std::endl;
#endif
			mReadBuffers[clientFd].erase(0, end_of_msg + 2);
			executeCommand(userDB.GetUserIdBySocketId(clientFd), message);
            if (mClientFds.count(clientFd) == 0) return;
			end_of_msg = mReadBuffers[clientFd].find("\r\n");
		}
	}
	else if (bytes_read == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
	{
		CloseClientConnection(clientFd);
	}
}

void	Server::executeCommand(int userId, std::string message)
{
	Message	parser;

	bool	parsingSuccess = parser.ParseMessage(userId, message);

	if (parsingSuccess)
	{
		mCommands.Dispatch(parser);
	}
}

void	Server::handleWrite(int clientFd)
{
	std::string* pending = mOutput.FindBuffer(clientFd);
    if (pending == NULL) return;
    std::string& buffer = *pending;

	if (!buffer.empty())
	{
		ssize_t	bytesSent = write(clientFd, buffer.c_str(), buffer.size());
		if (bytesSent > 0)
		{
			buffer.erase(0, bytesSent);
		}
		if (bytesSent < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
        {
            CloseClientConnection(clientFd);
            return;
        }
		if (buffer.empty())
		{
            mPoller.SetWriteEnabled(clientFd, false);
		}
	}
}

void Server::AuthorizeUser(int userId)
{
    mDeadlines.Cancel(mUsers.GetSocketIdByUserId(userId));
}

namespace
{
	int	getServerSocket(void)
	{
		int	fd = socket(AF_INET, SOCK_STREAM, 0);
		if (fd == -1)
		{
			throw std::runtime_error("Socket creation failed");
		}
        const int flags = fcntl(fd, F_GETFL);
        if (flags == -1 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1)
        {
            close(fd);
            throw std::runtime_error("Failed to set nonblocking socket");
        }
		return (fd);
	}

	void	setSocketAddress(struct sockaddr_in& address, int port)
	{
		address = sockaddr_in();
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = INADDR_ANY;
		address.sin_port = htons(port);
	}

	void	bindServerSocket(int fd, struct sockaddr_in& address)
	{
		if (bind(fd, (struct sockaddr*)&address, sizeof(address)) < 0)
		{
			throw std::runtime_error("Bind failed");
		}
	}

	void	listenServerSocket(int fd)
	{
		if (listen(fd, M_SERVER_LISTEN_BACKLOG_QUEUE_SIZE) < 0)
		{
			throw std::runtime_error("Listen failed");
		}
	}

}


#ifdef LOG_ON
namespace
{
	void	printSocketMessage(const std::string& message)
	{
		std::string	debugMessage(message);
		std::size_t	pos = debugMessage.find("\r\n");
		if (pos == std::string::npos)
		{
			std::cout << "<socket:recv> " << debugMessage << std::endl;
		}
		else
		{
			debugMessage = debugMessage.substr(0, pos);
			std::cout << "<socket:recv> " << debugMessage << std::endl;
		}
	}
}
#endif

void Server::DisconnectUser(int userId)
{ CloseClientConnection(mUsers.GetSocketIdByUserId(userId)); }
