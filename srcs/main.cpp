#include <csignal>
#include <iostream>
#include <sstream>
#include "RepositoryFactory.hpp"
#include "ChatService.hpp"
#include "CommandDispatcher.hpp"
#include "SocketMessageSender.hpp"
#include "OutgoingMessageQueue.hpp"
#include "Server.hpp"
#include "EventPollerFactory.hpp"
#include "CapCommand.hpp"
#include "InviteCommand.hpp"
#include "JoinCommand.hpp"
#include "KickCommand.hpp"
#include "ModeCommand.hpp"
#include "NickCommand.hpp"
#include "PartCommand.hpp"
#include "PassCommand.hpp"
#include "PingCommand.hpp"
#include "PrivmsgCommand.hpp"
#include "QuitCommand.hpp"
#include "TopicCommand.hpp"
#include "UserCommand.hpp"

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
        std::unique_ptr<UserRepository> userOwner = CreateUserRepository();
        std::unique_ptr<ChannelRepository> channelOwner = CreateChannelRepository();
        UserRepository& users = *userOwner;
        ChannelRepository& channels = *channelOwner;
        OutgoingMessageQueue output;
        SocketMessageSender sender(users, output);
        ChatService chat(users, channels, sender);
        CommandDispatcher commands;
        std::unique_ptr<IEventPoller> poller = CreateEventPoller();
        Server server(port, users, chat, commands, output, *poller);
        server.SetServerPassword(argv[2]);
        CapCommand cap(chat);
        InviteCommand invite(chat);
        JoinCommand join(chat);
        KickCommand kick(chat);
        ModeCommand mode(chat);
        NickCommand nick(chat, server);
        PartCommand part(chat);
        PassCommand pass(chat, server);
        PingCommand ping(chat);
        PrivmsgCommand privmsg(chat);
        QuitCommand quit(chat, server);
        TopicCommand topic(chat);
        UserCommand user(chat, server);
        commands.Register("CAP", cap);
        commands.Register("INVITE", invite);
        commands.Register("JOIN", join);
        commands.Register("KICK", kick);
        commands.Register("MODE", mode);
        commands.Register("NICK", nick);
        commands.Register("PART", part);
        commands.Register("PASS", pass);
        commands.Register("PING", ping);
        commands.Register("PRIVMSG", privmsg);
        commands.Register("QUIT", quit);
        commands.Register("TOPIC", topic);
        commands.Register("USER", user);
        std::signal(SIGINT, requestStop);
        std::signal(SIGQUIT, requestStop);
        std::signal(SIGTERM, requestStop);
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
