#include <csignal>
#include <iostream>
#include <sstream>
#include <system_error>
#include "RuntimeOptions.hpp"
#include "Logger.hpp"
#include "SocketError.hpp"
#include "BuildInfo.hpp"
#include "StartupBanner.hpp"
#include "RepositoryFactory.hpp"
#include "ChatService.hpp"
#include "CommandDispatcher.hpp"
#include "SocketMessageSender.hpp"
#include "OutgoingMessageQueue.hpp"
#include "Server.hpp"
#include "IrcMessageParser.hpp"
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
#include "PongCommand.hpp"
#include "PrivmsgCommand.hpp"
#include "QuitCommand.hpp"
#include "TopicCommand.hpp"
#include "UserCommand.hpp"

namespace
{
    volatile sig_atomic_t stopRequested = 0;
    void requestStop(int signal) { stopRequested = signal; }
}

int main(int argc, char* argv[])
{
    RuntimeOptions options;
    try { options = ParseRuntimeOptions(argc, argv); }
    catch (const std::exception& error) {
        std::cerr << "Error: " << Logging::Escape(error.what()) << '\n' << RuntimeUsage();
        return 1;
    }
    if (options.action == RuntimeOptions::Action::Help) { std::cout << RuntimeUsage(); return 0; }
    if (options.action == RuntimeOptions::Action::Version) { std::cout << VersionDescription(); return 0; }
    try
    {
        Logging::Initialize(options.logging);
        std::unique_ptr<UserRepository> userOwner = CreateUserRepository();
        std::unique_ptr<ChannelRepository> channelOwner = CreateChannelRepository();
        UserRepository& users = *userOwner;
        ChannelRepository& channels = *channelOwner;
        OutgoingMessageQueue output;
        SocketMessageSender sender(users, output);
        ChatService chat(users, channels, sender);
        CommandDispatcher commands;
        std::unique_ptr<IEventPoller> poller = CreateEventPoller();
        IrcMessageParser parser;
        Server server(options.port, users, chat, commands, output, *poller, parser, options.connection);
        server.SetServerPassword(options.password);
        CapCommand cap(chat);
        InviteCommand invite(chat);
        JoinCommand join(chat);
        KickCommand kick(chat);
        ModeCommand mode(chat);
        NickCommand nick(chat, server);
        PartCommand part(chat);
        PassCommand pass(chat, server);
        PingCommand ping(chat);
        PongCommand pong(server);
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
        commands.Register("PONG", pong);
        commands.Register("PRIVMSG", privmsg);
        commands.Register("QUIT", quit);
        commands.Register("TOPIC", topic);
        commands.Register("USER", user);
        std::signal(SIGINT, requestStop);
        std::signal(SIGQUIT, requestStop);
        std::signal(SIGTERM, requestStop);
        std::signal(SIGPIPE, SIG_IGN);
        PrintStartupBanner(std::cout, options, server.GetHostPortNumber());
        const auto& build = GetBuildInfo();
        Logging::Write(Logging::Level::Info, "server_started", {
            {"version", build.version}, {"revision", build.revision}, {"build_utc", build.utc},
            {"mode", options.developer ? "developer" : "normal"},
            {"port", std::to_string(server.GetHostPortNumber())}, {"poller", build.poller},
            {"config", options.configLoaded ? options.configFile : "defaults"},
            {"registration_timeout", std::to_string(options.connection.registrationTimeoutSeconds)},
            {"ping_interval", std::to_string(options.connection.pingIntervalSeconds)},
            {"pong_timeout", std::to_string(options.connection.pongTimeoutSeconds)},
            {"log_level", Logging::LevelName(options.logging.level)}, {"log_file", options.logging.file}});
        server.RunServer(stopRequested);
        Logging::Write(Logging::Level::Info, "server_stopping", {{"signal", std::to_string(stopRequested)}});
    }
    catch (const std::exception& error)
    {
        const auto* system = dynamic_cast<const std::system_error*>(&error);
        const auto* socket = dynamic_cast<const SocketError*>(&error);
        Logging::Write(Logging::Level::Critical, "server_error", {
            {"error", error.what()}, {"errno", system ? std::to_string(system->code().value()) : "n/a"},
            {"operation", socket ? socket->operation() : "n/a"},
            {"fd", socket ? std::to_string(socket->fd()) : "n/a"}});
        std::cerr << "Error: " << Logging::Escape(error.what()) << std::endl;
        Logging::Shutdown();
        return 1;
    }
    catch (...)
    {
        Logging::Write(Logging::Level::Critical, "server_error", {{"error", "unknown exception"}});
        std::cerr << "Error: unknown exception\n";
        Logging::Shutdown();
        return 1;
    }
    Logging::Write(Logging::Level::Info, "server_stopped");
    Logging::Shutdown();
    return 0;
}
