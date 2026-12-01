#include <csignal>
#include <iostream>
#include <sstream>
#include "RepositoryFactory.hpp"
#include "ChatService.hpp"
#include "Command.hpp"
#include "hooks.hpp"
#include "SocketMessageSender.hpp"
#include "OutgoingMessageQueue.hpp"
#include "Server.hpp"

namespace
{
    volatile sig_atomic_t stopRequested = 0;
    void requestStop(int) { stopRequested = 1; }
}

int main(int argc, char* argv[])
{
    if (argc != 3)
    {
        std::cerr << "Usage: " << argv[0] << " <port> <password>" << std::endl;
        return 1;
    }
    int port;
    std::istringstream input(argv[1]);
    if (!(input >> port) || !input.eof() || port < 0 || port > 65535)
    {
        std::cerr << "Invalid port number" << std::endl;
        return 1;
    }
    try
    {
        std::auto_ptr<UserRepository> userOwner = CreateUserRepository();
        std::auto_ptr<ChannelRepository> channelOwner = CreateChannelRepository();
        UserRepository& users = *userOwner;
        ChannelRepository& channels = *channelOwner;
        OutgoingMessageQueue output;
        SocketMessageSender sender(users, output);
        ChatService chat(users, channels, sender);
        Server server(port, users, chat, output);
        server.SetServerPassword(argv[2]);
        Command::RegisterCommand("CAP", HookFunctionCap);
        Command::RegisterCommand("INVITE", HookFunctionInvite);
        Command::RegisterCommand("JOIN", HookFunctionJoin);
        Command::RegisterCommand("KICK", HookFunctionKick);
        Command::RegisterCommand("MODE", HookFunctionMode);
        Command::RegisterCommand("NICK", HookFunctionNick);
        Command::RegisterCommand("PART", HookFunctionPart);
        Command::RegisterCommand("PASS", HookFunctionPass);
        Command::RegisterCommand("PING", HookFunctionPing);
        Command::RegisterCommand("PRIVMSG", HookFunctionPrivmsg);
        Command::RegisterCommand("QUIT", HookFunctionQuit);
        Command::RegisterCommand("TOPIC", HookFunctionTopic);
        Command::RegisterCommand("USER", HookFunctionUser);
        std::signal(SIGINT, requestStop);
        std::signal(SIGQUIT, requestStop);
        std::signal(SIGPIPE, SIG_IGN);
        server.RunServer(stopRequested);
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: " << error.what() << std::endl;
        return 1;
    }
    return 0;
}
