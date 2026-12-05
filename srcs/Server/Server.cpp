#include <arpa/inet.h>
#include <ctime>
#include <fcntl.h>
#include <iostream>
#include <netdb.h>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include "SocketError.hpp"
#include <exception>
#include "Logger.hpp"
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
#include "IMessageParser.hpp"
#include "CommandContext.hpp"
#include "Server.hpp"
#include "UserRepository.hpp"

namespace
{
    void logSocketError(const char* operation, int fd, int code) {
        Logging::Write(Logging::Level::Error, "socket_error", {
            {"operation", operation}, {"fd", std::to_string(fd)},
            {"errno", std::to_string(code)},
            {"error", code ? std::generic_category().message(code) : "socket error event without errno"}});
    }
	int			getServerSocket(void);
	void		setSocketAddress(struct sockaddr_in& address, int port);
	void		bindServerSocket(int fd, struct sockaddr_in& address);
	void		listenServerSocket(int fd);
}


Server::Server(int port, UserRepository& users, ChatService& chat,
               CommandDispatcher& commands, OutgoingMessageQueue& output,
               IEventPoller& poller, IMessageParser& parser, const ConnectionConfig& config)
    : mUsers(users), mChat(chat), mCommands(commands), mOutput(output),
      mPoller(poller), mParser(parser), mPolicy(config), mServerFd(getServerSocket())
{
    try
    {
        struct sockaddr_in address;
        setSocketAddress(address, port);
        bindServerSocket(mServerFd, address);
        listenServerSocket(mServerFd);
        mHostAddress = "localhost";
        socklen_t addressLength = sizeof(address);
        if (getsockname(mServerFd, reinterpret_cast<sockaddr*>(&address), &addressLength) < 0)
            throw SocketError(errno, "getsockname failed", mServerFd);
        mHostPort = ntohs(address.sin_port);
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
        try { CloseClientConnection(*mClientFds.begin(), "server_shutdown"); }
        catch (const std::exception& error) {
            Logging::Write(Logging::Level::Warn, "cleanup_failed", {{"error", error.what()}});
        }
        catch (...) { Logging::Write(Logging::Level::Warn, "cleanup_failed"); } // Transport cleanup precedes operations that can throw.
    }
    try { mPoller.Remove(mServerFd); }
    catch (const std::exception& error) {
        Logging::Write(Logging::Level::Warn, "cleanup_failed", {{"error", error.what()}});
    }
    catch (...) { Logging::Write(Logging::Level::Warn, "cleanup_failed"); }
    close(mServerFd);
}

void	Server::RunServer(const volatile sig_atomic_t& stopRequested)
{
	while (!stopRequested)
	{
		waitEvent();
	}
}


void Server::CloseClientConnection(int clientFd, const char* reason)
{
    if (mClientFds.count(clientFd) == 0) return;
    const int userId = mUsers.GetUserIdBySocketId(clientFd);
    std::exception_ptr removalError;
    try { mPoller.Remove(clientFd); } catch (...) { removalError = std::current_exception(); }
    close(clientFd);
    mClientFds.erase(clientFd);
    mPolicy.Close(clientFd);
    mReadBuffers.erase(clientFd);
    mReadSocketBuffers.erase(clientFd);
    mOutput.Close(clientFd);
    mChat.RemoveUser(userId);
    Logging::Write(Logging::Level::Info, "connection_closed", {
        {"user_id", std::to_string(userId)}, {"fd", std::to_string(clientFd)}, {"reason", reason}});
    if (removalError) std::rethrow_exception(removalError);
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
    handlePolicyEvents(MonotonicMilliseconds());
    const std::vector<int>& pendingWrites = mOutput.GetPendingWrites();
    for (size_t i = 0; i < pendingWrites.size(); ++i)
        if (mClientFds.count(pendingWrites[i]))
            mPoller.SetWriteEnabled(pendingWrites[i], true);
    mOutput.ClearPendingWrites();

    std::vector<SocketEvent> events;
    mPoller.Wait(events, mPolicy.NextWaitMs(MonotonicMilliseconds(), 200));
    handlePolicyEvents(MonotonicMilliseconds());
    bool acceptPending = false;
    for (size_t i = 0; i < events.size(); ++i)
    {
        const SocketEvent& event = events[i];
        const int fd = event.fd;
        if (fd == mServerFd)
        {
            if (event.error || event.peerClosed) {
                int error = 0;
                socklen_t length = sizeof(error);
                if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) < 0)
                    throw SocketError(errno, "listener getsockopt", fd);
                if (error) throw SocketError(error, "listener socket event", fd);
                throw std::runtime_error(std::string(event.error
                    ? "Listening socket error event without pending error"
                    : "Listening socket hangup") + " (fd=" + std::to_string(fd) + ")");
            }
            acceptPending = acceptPending || event.readable;
            continue;
        }
        if (!mClientFds.count(fd)) continue;
        if (mPolicy.IsClosing(fd)) {
            if (event.error) {
                const auto reason = mPolicy.CloseReason(fd);
                CloseClientConnection(fd, reason.c_str());
            } else if (event.writable || event.peerClosed) handleWrite(fd);
            continue;
        }
        if (event.peerClosed)
        {
            // EOF can accompany final IRC commands. Drain before closing.
            while (mClientFds.count(fd))
            {
                char byte;
                const ssize_t pending = recv(fd, &byte, 1, MSG_PEEK);
                if (pending > 0) {
                    handleRead(fd);
                    if (mPolicy.IsClosing(fd)) break;
                }
                else if (pending < 0 && errno == EINTR) continue;
                else {
                    const int error = pending < 0 ? errno : 0;
                    if (error && error != EAGAIN && error != EWOULDBLOCK) logSocketError("recv_peek", fd, error);
                    CloseClientConnection(fd, error ? "read_error" : "peer_closed");
                    break;
                }
            }
            continue;
        }
        if (event.error) {
            int error = 0;
            socklen_t length = sizeof(error);
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) < 0) error = errno;
            logSocketError("socket_event", fd, error);
            CloseClientConnection(fd, "socket_error");
            continue;
        }
        if (event.readable) handleRead(fd);
        if (event.writable && mClientFds.count(fd)) handleWrite(fd);
    }
    handlePolicyEvents(MonotonicMilliseconds());
    // Do not reuse a descriptor until all old events and deadlines are handled.
    if (acceptPending) acceptConnection();
}

void Server::acceptConnection(void)
{
    struct sockaddr_in clientAddr;
    socklen_t clientLen = sizeof(clientAddr);
    const int clientFd = accept(mServerFd, reinterpret_cast<struct sockaddr*>(&clientAddr), &clientLen);
    if (clientFd < 0) {
        const int error = errno;
        if (error != EAGAIN && error != EWOULDBLOCK && error != EINTR)
            logSocketError("accept", mServerFd, error);
        return;
    }
    bool tracked = false;
    try
    {
        mClientFds.insert(clientFd);
        tracked = true;
        const int flags = fcntl(clientFd, F_GETFL);
        if (flags == -1 || fcntl(clientFd, F_SETFL, flags | O_NONBLOCK) == -1)
            throw SocketError(errno, "Failed to set nonblocking socket", clientFd);
        mPoller.Add(clientFd);
        mOutput.Open(clientFd);
        char address[INET_ADDRSTRLEN] = {};
        const char* peer = inet_ntop(AF_INET, &clientAddr.sin_addr, address, sizeof(address));
        const std::string ip = peer ? peer : "unknown";
        const auto now = MonotonicMilliseconds();
        mPolicy.Open(clientFd, ip, now);
        if (mPolicy.IsBanned(ip, now)) {
            Logging::Write(Logging::Level::Warn, "connection_rejected", {{"peer", ip}, {"reason", "ip_auth_ban"}});
            CloseClientConnection(clientFd, "ip_auth_ban");
            return;
        }
        if (!mUsers.ConnectUser(clientFd)) CloseClientConnection(clientFd, "registration_failed");
        else {
            Logging::Write(Logging::Level::Info, "connection_opened", {
                {"user_id", std::to_string(mUsers.GetUserIdBySocketId(clientFd))},
                {"fd", std::to_string(clientFd)}, {"peer", peer ? peer : "unknown"}});
        }
    }
    catch (...)
    {
        if (mClientFds.count(clientFd))
        {
            try { CloseClientConnection(clientFd, "accept_setup_failed"); }
            catch (...) { Logging::Write(Logging::Level::Warn, "cleanup_failed"); }
        }
        else if (!tracked) close(clientFd);
        throw;
    }
}

void	Server::handleRead(int clientFd)
{
    if (mPolicy.IsClosing(clientFd)) return;
	static const size_t		bufferSize = M_SERVER_READ_BUFFER_SIZE;
	ssize_t					bytes_read = read(clientFd,
											  mReadSocketBuffers[clientFd].buffer,
											  bufferSize - 1);
	UserRepository&					userDB = mUsers;

	if (bytes_read > 0)
	{
        Logging::Write(Logging::Level::Debug, "socket_read", {
            {"fd", std::to_string(clientFd)}, {"bytes", std::to_string(bytes_read)}});
		mReadSocketBuffers[clientFd].buffer[bytes_read] = '\0';
		mReadBuffers[clientFd].append(mReadSocketBuffers[clientFd].buffer, bytes_read);


		size_t	end_of_msg = mReadBuffers[clientFd].find("\n");
		while (end_of_msg != std::string::npos)
		{
			size_t messageLength = end_of_msg;
			if (messageLength > 0 && mReadBuffers[clientFd][messageLength - 1] == '\r')
				--messageLength;
			if (messageLength > M_IRC_MAX_MESSAGE_LENGTH)
			{
                Logging::Write(Logging::Level::Warn, "request_too_long", {
                    {"fd", std::to_string(clientFd)}, {"bytes", std::to_string(messageLength)}});
                CloseClientConnection(clientFd, "request_too_long");
				return ;
			}
			std::string message = mReadBuffers[clientFd].substr(0, messageLength);
			mReadBuffers[clientFd].erase(0, end_of_msg + 1);
			executeCommand(userDB.GetUserIdBySocketId(clientFd), message);
            if (mClientFds.count(clientFd) == 0 || mPolicy.IsClosing(clientFd)) return;
			end_of_msg = mReadBuffers[clientFd].find("\n");
		}
	}
	else if (bytes_read == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
	{
        const int error = bytes_read < 0 ? errno : 0;
        if (error) logSocketError("read", clientFd, error);
        CloseClientConnection(clientFd, error ? "read_error" : "peer_closed");
	}
}

void Server::executeCommand(int userId, std::string message)
{
    const auto parsed = mParser.Parse(message);
    if (!parsed) {
        Logging::Write(Logging::Level::Warn, "request_rejected", {
            {"user_id", std::to_string(userId)}, {"bytes", std::to_string(message.size())}});
        return;
    }
    const bool authorized = mUsers.IsUserAuthorized(userId);
    Logging::Write(Logging::Level::Info, "request_received", {
        {"user_id", std::to_string(userId)}, {"command", parsed->GetCommand()},
        {"bytes", std::to_string(message.size())}});
    const int fd = mUsers.GetSocketIdByUserId(userId);
    const auto now = MonotonicMilliseconds();
    if (mPolicy.DeadlineExpired(fd, now)) {
        const char* reason = authorized ? "pong_timeout" : "auth_timeout";
        Logging::Write(Logging::Level::Warn, reason, {{"user_id", std::to_string(userId)}, {"fd", std::to_string(fd)}});
        CloseClientConnection(fd, reason);
        return;
    }
    mPolicy.Activity(fd, now);
    if (!mCommands.Dispatch(CommandContext{userId, *parsed}))
        Logging::Write(Logging::Level::Warn, "unknown_command", {
            {"user_id", std::to_string(userId)}, {"command", parsed->GetCommand()}});
    if (!authorized && mUsers.IsUserAuthorized(userId))
        Logging::Write(Logging::Level::Info, "auth_completed", {{"user_id", std::to_string(userId)}});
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
            Logging::Write(Logging::Level::Debug, "socket_write", {
                {"fd", std::to_string(clientFd)}, {"bytes", std::to_string(bytesSent)}});
			buffer.erase(0, bytesSent);
		}
		if (bytesSent < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
        {
            const int error = errno;
            logSocketError("write", clientFd, error);
            CloseClientConnection(clientFd, "write_error");
            return;
        }
		if (buffer.empty())
		{
            if (mPolicy.IsClosing(clientFd)) {
                const auto reason = mPolicy.CloseReason(clientFd);
                CloseClientConnection(clientFd, reason.c_str());
                return;
            }
            mPoller.SetWriteEnabled(clientFd, false);
		}
	}
}

void Server::AuthorizeUser(int userId)
{
    const int fd = mUsers.GetSocketIdByUserId(userId);
    if (!mPolicy.Registered(fd, MonotonicMilliseconds())) {
        Logging::Write(Logging::Level::Warn, "auth_timeout", {{"user_id", std::to_string(userId)}, {"fd", std::to_string(fd)}});
        CloseClientConnection(fd, "auth_timeout");
    }
}

void Server::ReceivePong(int userId, const std::string& token)
{
    const int fd = mUsers.GetSocketIdByUserId(userId);
    const bool accepted = mPolicy.Pong(fd, token, MonotonicMilliseconds());
    Logging::Write(Logging::Level::Debug, accepted ? "pong_received" : "pong_ignored", {
        {"user_id", std::to_string(userId)}, {"fd", std::to_string(fd)}});
}

void Server::RecordPassFailure(int userId)
{
    const int fd = mUsers.GetSocketIdByUserId(userId);
    const auto now = MonotonicMilliseconds();
    const auto failure = mPolicy.FailedPass(fd, now);
    if (failure == ConnectionPolicy::Failure::None) return;
    const char* reason = failure == ConnectionPolicy::Failure::IpBan ? "ip_auth_ban"
        : failure == ConnectionPolicy::Failure::TrackingCapacity ? "auth_tracking_capacity" : "pass_failure_limit";
    Logging::Write(Logging::Level::Warn, reason, {{"user_id", std::to_string(userId)}, {"fd", std::to_string(fd)}});
    mOutput.Enqueue(fd, "ERROR :Too many password failures\r\n");
    mPolicy.BeginClose(fd, reason, now);
}

void Server::handlePolicyEvents(uint64_t now)
{
    for (const auto& event : mPolicy.Due(now)) {
        if (!mClientFds.count(event.fd)) continue;
        const auto user = std::to_string(mUsers.GetUserIdBySocketId(event.fd));
        if (event.kind == ConnectionPolicy::Kind::SendPing) {
            mOutput.Enqueue(event.fd, "PING :" + event.token + "\r\n");
            Logging::Write(Logging::Level::Debug, "ping_sent", {{"user_id", user}, {"fd", std::to_string(event.fd)}});
        } else if (event.kind == ConnectionPolicy::Kind::Close) {
            const auto reason = mPolicy.CloseReason(event.fd);
            CloseClientConnection(event.fd, reason.c_str());
        } else {
            const char* reason = event.kind == ConnectionPolicy::Kind::RegistrationTimeout ? "auth_timeout" : "pong_timeout";
            Logging::Write(Logging::Level::Warn, reason, {{"user_id", user}, {"fd", std::to_string(event.fd)}});
            CloseClientConnection(event.fd, reason);
        }
    }
}

namespace
{
	int	getServerSocket(void)
	{
		int	fd = socket(AF_INET, SOCK_STREAM, 0);
		if (fd == -1)
		{
			throw SocketError(errno, "Socket creation failed", fd);
		}
        const int flags = fcntl(fd, F_GETFL);
        if (flags == -1 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1)
        {
            const int error = errno;
            close(fd);
            throw SocketError(error, "Failed to set nonblocking socket", fd);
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
			throw SocketError(errno, "Bind failed", fd);
		}
	}

	void	listenServerSocket(int fd)
	{
		if (listen(fd, M_SERVER_LISTEN_BACKLOG_QUEUE_SIZE) < 0)
		{
			throw SocketError(errno, "Listen failed", fd);
		}
	}

}



void Server::DisconnectUser(int userId)
{ CloseClientConnection(mUsers.GetSocketIdByUserId(userId), "quit"); }
