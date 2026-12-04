#include <cassert>
#include <csignal>
#include <cerrno>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <system_error>
#include <unistd.h>
#include "ChatService.hpp"
#include "CommandDispatcher.hpp"
#include "ICommand.hpp"
#include "IEventPoller.hpp"
#include "IrcMessageParser.hpp"
#include "OutgoingMessageQueue.hpp"
#include "RepositoryFactory.hpp"
#include "Server.hpp"
#include "SocketMessageSender.hpp"

namespace
{
// Deliver the combined flags deterministically; the socket and unread bytes are real.
class ClosingPoller : public IEventPoller
{
public:
    int listener, client, waits;
    volatile sig_atomic_t& stop;
    OutgoingMessageQueue& output;
    ClosingPoller(volatile sig_atomic_t& stopped, OutgoingMessageQueue& queue)
        : listener(-1), client(-1), waits(0), stop(stopped), output(queue) {}
    virtual void Add(int fd) { if (listener == -1) listener = fd; else client = fd; }
    virtual void SetWriteEnabled(int, bool) {}
    virtual void Remove(int) {}
    virtual void Wait(std::vector<SocketEvent>& events, int)
    {
        events.clear();
        if (waits == 0)
        {
            SocketEvent event = {listener, true, false, false, false};
            events.push_back(event);
        }
        else if (waits == 1)
        {
            assert(client != -1);
            assert(output.Enqueue(client, "old connection pending\r\n"));
            assert(!output.FindBuffer(client)->empty());
            SocketEvent event = {client, true, true, true, true};
            events.push_back(event);
        }
        else stop = 1; // Bound the test even when the final input was dropped.
        ++waits;
    }
};

class ObserveFinalCommand : public ICommand
{
public:
    int calls = 0;
    UserRepository& users;
    int& socketFd;
    ObserveFinalCommand(UserRepository& repository, int& fd) : users(repository), socketFd(fd) {}
    virtual void Execute(const CommandContext& context)
    {
        assert(context.userId == users.GetUserIdBySocketId(socketFd));
        assert(context.message.GetPrefix() == "spoofed");
        assert(context.message.GetParameters().size() == 1);
        assert(context.message.GetParameters()[0] == "final");
        ++calls;
    }
};

// A rejected line must not dispatch; accepted syntax comes from the injected parser.
class RewritingParser : public IMessageParser
{
public:
    std::optional<Message> Parse(std::string_view line) const override {
        if (line == "drop") return std::nullopt;
        assert(line == "opaque");
        return IrcMessageParser{}.Parse(":spoofed PING final");
    }
};

class ListenerFailurePoller : public IEventPoller
{
public:
    int listener = -1;
    bool error, invalid;
    ListenerFailurePoller(bool hasError, bool invalidSocket) : error(hasError), invalid(invalidSocket) {}
    void Add(int fd) override { listener = fd; }
    void Remove(int) override {}
    void SetWriteEnabled(int, bool) override {}
    void Wait(std::vector<SocketEvent>& events, int) override {
        if (invalid) {
            const int file = open("/dev/null", O_RDONLY);
            assert(file >= 0 && dup2(file, listener) == listener);
            close(file);
        }
        events = {{listener, false, false, !error, error}};
    }
};

void testListenerFailure(bool error, bool invalid)
{
    volatile sig_atomic_t stop = 0;
    OutgoingMessageQueue output;
    ListenerFailurePoller poller(error, invalid);
    auto users = CreateUserRepository();
    auto channels = CreateChannelRepository();
    SocketMessageSender sender(*users, output);
    ChatService chat(*users, *channels, sender);
    CommandDispatcher commands;
    IrcMessageParser parser;
    Server server(0, *users, chat, commands, output, poller, parser);
    bool caught = false;
    try { server.RunServer(stop); }
    catch (const std::exception& failure) {
        caught = true;
        const std::string message = failure.what();
        assert(message.find("fd=" + std::to_string(poller.listener)) != std::string::npos);
        if (invalid) {
            const auto* system = dynamic_cast<const std::system_error*>(&failure);
            assert(system && system->code().value() == ENOTSOCK);
            assert(message.find("getsockopt") != std::string::npos);
        } else {
            assert(message.find(error ? "without pending error" : "hangup") != std::string::npos);
        }
    }
    assert(caught);
}
}

int main()
{
    testListenerFailure(true, false);
    testListenerFailure(false, false);
    testListenerFailure(true, true);
    volatile sig_atomic_t stop = 0;
    OutgoingMessageQueue output;
    ClosingPoller poller(stop, output);
    std::unique_ptr<UserRepository> users = CreateUserRepository();
    std::unique_ptr<ChannelRepository> channels = CreateChannelRepository();
    SocketMessageSender sender(*users, output);
    ChatService chat(*users, *channels, sender);
    CommandDispatcher commands;
    ObserveFinalCommand command(*users, poller.client);
    commands.Register("PING", command);
    RewritingParser parser;
    Server server(0, *users, chat, commands, output, poller, parser);
    struct sockaddr_in address;
    socklen_t size = sizeof(address);
    assert(getsockname(poller.listener, reinterpret_cast<struct sockaddr*>(&address), &size) == 0);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const int client = socket(AF_INET, SOCK_STREAM, 0);
    assert(client >= 0);
    assert(connect(client, reinterpret_cast<struct sockaddr*>(&address), size) == 0);
    assert(write(client, "drop\r\nopaque\r\n", 14) == 14);
    assert(shutdown(client, SHUT_WR) == 0);
    server.RunServer(stop);
    char byte;
    assert(read(client, &byte, 1) == 0); // Never write pending output after peer closure.
    close(client);
    assert(command.calls == 1);
    assert(output.FindBuffer(poller.client) == NULL);
    assert(users->GetUserIdBySocketId(poller.client) == -1);
    output.Open(poller.client);
    assert(output.FindBuffer(poller.client)->empty());
    assert(output.GetPendingWrites().empty());
    std::cout << "server combined EOF/error event test passed\n";
}
