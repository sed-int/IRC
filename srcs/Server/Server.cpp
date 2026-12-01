#include <arpa/inet.h>
#include <ctime>
#include <fcntl.h>
#include <iostream>
#include <netdb.h>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/event.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include "Command.hpp"
#include "CommandContext.hpp"
#include "ChatService.hpp"
#include "OutgoingMessageQueue.hpp"
#include <cerrno>
#include "Constant.hpp"
#include "FileContainer.hpp"
#include "FixedBufferArray.hpp"
#include "Message.hpp"
#include "Server.hpp"
#include "UserRepository.hpp"

namespace
{
	int			xKevent(int mKq, const struct kevent *changelist,
						int nchanges, struct kevent *eventlist,
						int nevents, const struct timespec *timeout);
	int			getServerSocket(void);
	void		setSocketAddress(struct sockaddr_in& address, int port);
	void		bindServerSocket(int fd, struct sockaddr_in& address);
	void		listenServerSocket(int fd);
	int			getKqueue(void);
	void		setKqueue(struct kevent& kevent, int fdServer, int fdKqueue);
}

#ifdef LOG_ON
namespace
{
	void	printSocketMessage(const std::string& message);
}
#endif

Server::Server(int port, UserRepository& users, ChatService& chat,
               OutgoingMessageQueue& output)
    : mUsers(users), mChat(chat), mOutput(output),
      mServerFd(-1), mKq(-1)
{
	FileContainer	FC;
	mServerFd = getServerSocket();
	FC.AddFd(mServerFd);

	struct sockaddr_in	address;
	setSocketAddress(address, port);
	bindServerSocket(mServerFd, address);
	listenServerSocket(mServerFd);

	mKq = getKqueue();
	FC.AddFd(mKq);

	struct kevent	ev;
	setKqueue(ev, mServerFd, mKq);

	mHostAddress = "localhost";
	mHostPort = port;

	std::ostringstream	oss;
	oss << mHostPort;
	mHostPortString = oss.str();

	FC.SetSuccess();
}

Server::~Server(void)
{
    try { CloseAllClientConnection(); } catch (...)
    {
        for (std::set<int>::const_iterator it = mClientFds.begin(); it != mClientFds.end(); ++it)
            close(*it);
    }
	if (mServerFd != -1)
	{
		close(mServerFd);
	}
	if (mKq != -1)
	{
		close(mKq);
	}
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
    mChat.RemoveUser(userId);
    cancelConnectionTimeout(clientFd, mKq);
    close(clientFd);
    mClientFds.erase(clientFd);
    mReadBuffers.erase(clientFd);
    mReadSocketBuffers.erase(clientFd);
    mOutput.Close(clientFd);
    mKeventTimerExist.erase(clientFd);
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


void	Server::waitEvent(void)
{
	const int		MAX_EVENTS = M_SERVER_KQUEUE_EVENT_BUFFER_SIZE;
	struct kevent	events[MAX_EVENTS];
	const std::vector<struct kevent>& changes = mOutput.GetEvents();
    // A finite wait also observes a stop flag set immediately before kevent().
    struct timespec timeout = {0, 200000000};
    int nev = kevent(mKq, changes.empty() ? NULL : &changes[0], changes.size(),
                     events, MAX_EVENTS, &timeout);
    if (nev == -1 && errno == EINTR) return;
    if (nev == -1) throw std::runtime_error("kevent failed");
    mOutput.ClearEvents();
    bool acceptPending = false;
	for (int i = 0; i < nev; i++)
	{
        if (events[i].ident != static_cast<uintptr_t>(mServerFd)
            && mClientFds.count(events[i].ident) == 0) continue;
		if (events[i].flags & EV_ERROR)
		{
			if (events[i].ident != static_cast<uintptr_t>(mServerFd))
			{
				CloseClientConnection(events[i].ident);
			}
		}
		else if (events[i].flags & EV_EOF)
        {
            // EOF may arrive with unread final commands. Drain them before closing.
            const int fd = events[i].ident;
            while (mClientFds.count(fd))
            {
                char byte;
                const ssize_t pending = recv(fd, &byte, 1, MSG_PEEK);
                if (pending > 0) handleRead(fd);
                else if (pending < 0 && errno == EINTR) continue;
                else { CloseClientConnection(fd); break; }
            }
        }
        else if (events[i].filter == EVFILT_TIMER)
        {
            if (mKeventTimerExist[events[i].ident]) CloseClientConnection(events[i].ident);
        }
		else if (events[i].filter == EVFILT_READ)
		{
			if (events[i].ident == static_cast<uintptr_t>(mServerFd))
			{
				acceptPending = true;
			}
			else
			{
				handleRead(events[i].ident);
			}
		}
		else if (events[i].filter == EVFILT_WRITE)
		{
			handleWrite(events[i].ident);
		}
		else
			continue;
	}
    // Do not reuse a closed descriptor while old events for it remain in this batch.
    if (acceptPending) acceptConnection();
}

void Server::acceptConnection(void)
{
	struct sockaddr_in	clientAddr;
	socklen_t			clientLen = sizeof(clientAddr);
	int					clientFd = accept(mServerFd, (struct sockaddr*)&clientAddr,
										  &clientLen);

	if (clientFd >= 0)
	{
		fcntl(clientFd, F_SETFL, O_NONBLOCK);

		struct kevent	ev;
		EV_SET(&ev, clientFd, EVFILT_READ, EV_ADD | EV_ENABLE, 0, 0, NULL);
		xKevent(mKq, &ev, 1, NULL, 0, NULL);
		mClientFds.insert(clientFd);
        mOutput.Open(clientFd);
		setConnectionTimeout(clientFd, mKq, M_SERVER_CONNECTION_TIMEOUT_SECONDS);

		bool isConnectionAvailable = mUsers.ConnectUser(clientFd);
		if (isConnectionAvailable == false)
		{
			CloseClientConnection(clientFd);
		}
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
		CommandContext context(mChat, *this);
        Command::ExecuteCommand(parser, context);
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
			struct kevent	ev;
			EV_SET(&ev, clientFd, EVFILT_WRITE, EV_DELETE, 0, 0, NULL);
			xKevent(mKq, &ev, 1, NULL, 0, NULL);
		}
	}
}

void	Server::AuthorizeUser(int userId)
{
	int	clientFd = mUsers.GetSocketIdByUserId(userId);
	cancelConnectionTimeout(clientFd, mKq);
}

void	Server::setConnectionTimeout(int clientFd, int kq, int timeoutSeconds)
{
	std::set<int>::iterator	it = mClientFds.find(clientFd);

	if (it == mClientFds.end())
	{
		return ;
	}

	struct kevent	ev;

	EV_SET(&ev, clientFd, EVFILT_TIMER, EV_ADD | EV_ENABLE,
			0, timeoutSeconds * 1000, NULL);
	xKevent(kq, &ev, 1, NULL, 0, NULL);
	mKeventTimerExist[clientFd] = true;
}

void	Server::cancelConnectionTimeout(int clientFd, int kq)
{
	std::set<int>::iterator	it = mClientFds.find(clientFd);

	if (it == mClientFds.end() || mKeventTimerExist[clientFd] == false)
	{
		return ;
	}

	struct kevent	ev;

	EV_SET(&ev, clientFd, EVFILT_TIMER, EV_DELETE, 0, 0, NULL);
	xKevent(kq, &ev, 1, NULL, 0, NULL);
	mKeventTimerExist[clientFd] = false;
}

namespace
{
	int	xKevent(int mKq, const struct kevent *changelist, int nchanges,
			struct kevent *eventlist, int nevents, const struct timespec *timeout)
	{
		int	retval = kevent(mKq, changelist, nchanges, eventlist, nevents, timeout);
		if (retval == -1 && errno == EINTR) return 0;
		if (retval == -1)
		{
			throw std::runtime_error("kevent failed");
		}
		return (retval);
	}

	int	getServerSocket(void)
	{
		int	fd = socket(AF_INET, SOCK_STREAM, 0);
		if (fd == -1)
		{
			throw std::runtime_error("Socket creation failed");
		}
		fcntl(fd, F_SETFL, O_NONBLOCK);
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

	int		getKqueue(void)
	{
		int fd = kqueue();
		if (fd == -1)
		{
			throw std::runtime_error("Failed to create mKqueue");
		}
		return (fd);
	}

	void	setKqueue(struct kevent& kevent, int fdServer, int fdKqueue)
	{
		EV_SET(&kevent, fdServer, EVFILT_READ, EV_ADD | EV_ENABLE, 0, 0, NULL);
		if (xKevent(fdKqueue, &kevent, 1, NULL, 0, NULL) == -1)
		{
			throw std::runtime_error("Failed to add server socket event to mKqueue");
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
