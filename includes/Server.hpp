#pragma once
#ifndef SERVER_HPP
# define SERVER_HPP

# include <csignal>
# include <fcntl.h>
# include <map>
# include <netinet/in.h>
# include <set>
# include <string>
# include <sys/event.h>
# include <sys/socket.h>
# include <sys/types.h>
# include <unistd.h>
# include <vector>

#include "FixedBufferArray.hpp"
class UserRepository;
class ChatService;
class CommandDispatcher;
class OutgoingMessageQueue;

class Server
{
	public:
		Server(int port, UserRepository& users, ChatService& chat,
                   CommandDispatcher& commands, OutgoingMessageQueue& output);
		~Server(void);
		void			RunServer(const volatile sig_atomic_t& stopRequested);
		void			CloseClientConnection(int clientFd);
        void DisconnectUser(int userId);
		void			CloseAllClientConnection(void);
		void			SetServerPassword(const std::string& password);
		std::string		GetServerPassword(void);
		uint16_t		GetHostPortNumber(void) const;
		std::string		GetHostAddress(void) const;
		std::string		GetHostPort(void) const;
		void			AuthorizeUser(int userId);

	private:
		Server(void);
		Server(const Server& source);
		Server&	operator=(const Server& source);

		void	waitEvent(void);
		void	acceptConnection(void);
		void	handleRead(int clientFd);
		void	executeCommand(int userId, std::string message);
		void	handleWrite(int clientFd);
		void	setConnectionTimeout(int clientFd, int kq, int timeoutSeconds);
		void	cancelConnectionTimeout(int clientFd, int kq);

		UserRepository& mUsers;
		ChatService& mChat;
		CommandDispatcher& mCommands;
		OutgoingMessageQueue& mOutput;

		int								mServerFd;
		int								mKq;
		std::set<int>					mClientFds;
		std::map<int, FixedBufferArray>	mReadSocketBuffers;
		std::map<int, std::string>		mReadBuffers;
		std::map<int, bool>				mKeventTimerExist;

		std::string						mPassword;
		uint16_t						mHostPort;
		std::string						mHostAddress;
		std::string						mHostPortString;
};
#endif
