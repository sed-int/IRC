#pragma once
#ifndef SERVER_HPP
# define SERVER_HPP

# include <csignal>
# include <fcntl.h>
# include <map>
# include <netinet/in.h>
# include <set>
# include <string>
# include <sys/socket.h>
# include <sys/types.h>
# include <unistd.h>
# include <vector>

#include "FixedBufferArray.hpp"
#include "ConnectionPolicy.hpp"
#include "Config.hpp"
class UserRepository;
class ChatService;
class CommandDispatcher;
class OutgoingMessageQueue;
class IEventPoller;
class IMessageParser;

class Server
{
	public:
		Server(int port, UserRepository& users, ChatService& chat,
                   CommandDispatcher& commands, OutgoingMessageQueue& output,
                   IEventPoller& poller, IMessageParser& parser, const ConnectionConfig& config = ConnectionConfig{});
		~Server(void);
		void			RunServer(const volatile sig_atomic_t& stopRequested);
		void			CloseClientConnection(int clientFd, const char* reason = "closed");
        void DisconnectUser(int userId);
		void			CloseAllClientConnection(void);
		void			SetServerPassword(const std::string& password);
		std::string		GetServerPassword(void);
		uint16_t		GetHostPortNumber(void) const;
		std::string		GetHostAddress(void) const;
		std::string		GetHostPort(void) const;
		void			AuthorizeUser(int userId);
        void ReceivePong(int userId, const std::string& token);
        void RecordPassFailure(int userId);

	private:
		Server(void);
		Server(const Server& source);
		Server&	operator=(const Server& source);

		void	waitEvent(void);
		void	acceptConnection(void);
		void	handleRead(int clientFd);
		void	executeCommand(int userId, std::string message);
		void	handleWrite(int clientFd);
        void handlePolicyEvents(uint64_t now);

		UserRepository& mUsers;
		ChatService& mChat;
		CommandDispatcher& mCommands;
		OutgoingMessageQueue& mOutput;
		IEventPoller& mPoller;
        IMessageParser& mParser;
        ConnectionPolicy mPolicy;

		int								mServerFd;
		std::set<int>					mClientFds;
		std::map<int, FixedBufferArray>	mReadSocketBuffers;
		std::map<int, std::string>		mReadBuffers;

		std::string						mPassword;
		uint16_t						mHostPort;
		std::string						mHostAddress;
		std::string						mHostPortString;
};
#endif
