#include <cassert>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>
#include "EventPollerFactory.hpp"
#include "MonotonicClock.hpp"

namespace
{
struct SocketPair
{
    int fd[2];
    SocketPair()
    {
        assert(socketpair(AF_UNIX, SOCK_STREAM, 0, fd) == 0);
        for (int i = 0; i < 2; ++i)
            assert(fcntl(fd[i], F_SETFL, fcntl(fd[i], F_GETFL) | O_NONBLOCK) == 0);
    }
    ~SocketPair() { close(fd[0]); close(fd[1]); }
};

SocketEvent eventFor(const std::vector<SocketEvent>& events, int fd)
{
    SocketEvent result = {fd, false, false, false, false};
    int matches = 0;
    for (size_t i = 0; i < events.size(); ++i)
        if (events[i].fd == fd) { result = events[i]; ++matches; }
    assert(matches <= 1); // Both backends must coalesce events by descriptor.
    return result;
}

void testLevelReadAndWriteInterest()
{
    SocketPair sockets;
    std::unique_ptr<IEventPoller> poller = CreateEventPoller();
    poller->Add(sockets.fd[0]);
    std::vector<SocketEvent> events;
    poller->Wait(events, 0);
    assert(events.empty()); // Idle connections must not spin on writable events.
    assert(write(sockets.fd[1], "ab", 2) == 2);
    poller->Wait(events, 100);
    assert(eventFor(events, sockets.fd[0]).readable);
    char byte;
    assert(read(sockets.fd[0], &byte, 1) == 1 && byte == 'a');
    poller->Wait(events, 100);
    assert(eventFor(events, sockets.fd[0]).readable);
    poller->SetWriteEnabled(sockets.fd[0], true);
    poller->SetWriteEnabled(sockets.fd[0], true);
    bool readable = false, writable = false;
    for (int i = 0; i < 5 && (!readable || !writable); ++i)
    {
        poller->Wait(events, 100);
        const SocketEvent event = eventFor(events, sockets.fd[0]);
        readable = readable || event.readable;
        writable = writable || event.writable;
    }
    assert(readable && writable);
    poller->SetWriteEnabled(sockets.fd[0], false);
    poller->SetWriteEnabled(sockets.fd[0], false);
    poller->Wait(events, 100);
    assert(eventFor(events, sockets.fd[0]).readable);
    assert(!eventFor(events, sockets.fd[0]).writable);
    assert(read(sockets.fd[0], &byte, 1) == 1 && byte == 'b');
    poller->Wait(events, 0);
    assert(events.empty()); // Wait replaces previous results.
    assert(write(sockets.fd[1], "c", 1) == 1);
    poller->Remove(sockets.fd[0]);
    poller->Remove(sockets.fd[0]);
    poller->Wait(events, 0);
    assert(events.empty());
    poller->Add(sockets.fd[0]);
    poller->Wait(events, 100);
    assert(eventFor(events, sockets.fd[0]).readable);
    poller.reset();
    assert(read(sockets.fd[0], &byte, 1) == 1 && byte == 'c');
    assert(write(sockets.fd[1], "d", 1) == 1); // Poller never owns sockets.
}

void testErrorsDoNotPoisonPoller()
{
    SocketPair sockets;
    std::unique_ptr<IEventPoller> poller = CreateEventPoller();
    bool threw = false;
    try { poller->Add(-1); } catch (const std::exception& error) {
        threw = true;
        assert(std::string(error.what()).find("fd=-1") != std::string::npos);
    }
    assert(threw);
    threw = false;
    try { poller->SetWriteEnabled(sockets.fd[0], true); }
    catch (const std::exception&) { threw = true; }
    assert(threw);
    poller->Add(sockets.fd[0]);
    threw = false;
    try { poller->Add(sockets.fd[0]); } catch (const std::exception&) { threw = true; }
    assert(threw);
    assert(write(sockets.fd[1], "x", 1) == 1);
    std::vector<SocketEvent> events;
    poller->Wait(events, 100);
    assert(eventFor(events, sockets.fd[0]).readable);
}

void testEofPreservesUnreadData()
{
    SocketPair sockets;
    std::unique_ptr<IEventPoller> poller = CreateEventPoller();
    poller->Add(sockets.fd[0]);
    assert(write(sockets.fd[1], "last", 4) == 4);
    assert(shutdown(sockets.fd[1], SHUT_WR) == 0);
    std::vector<SocketEvent> events;
    poller->Wait(events, 100);
    const SocketEvent event = eventFor(events, sockets.fd[0]);
    assert(event.peerClosed && event.readable && !event.error);
    char bytes[4];
    assert(read(sockets.fd[0], bytes, sizeof(bytes)) == 4);
    assert(std::memcmp(bytes, "last", 4) == 0);
}

void testBackpressureRecovers()
{
    SocketPair sockets;
    int size = 4096;
    assert(setsockopt(sockets.fd[0], SOL_SOCKET, SO_SNDBUF, &size, sizeof(size)) == 0);
    std::unique_ptr<IEventPoller> poller = CreateEventPoller();
    poller->Add(sockets.fd[0]);
    poller->SetWriteEnabled(sockets.fd[0], true);
    char bytes[4096] = {};
    size_t sent = 0;
    for (;;)
    {
        const ssize_t n = write(sockets.fd[0], bytes, sizeof(bytes));
        if (n < 0) { assert(errno == EAGAIN || errno == EWOULDBLOCK); break; }
        sent += n;
        assert(sent < 16 * 1024 * 1024);
    }
    std::vector<SocketEvent> events;
    poller->Wait(events, 0);
    assert(!eventFor(events, sockets.fd[0]).writable);
    size_t received = 0;
    while (received < sent)
    {
        const ssize_t n = read(sockets.fd[1], bytes, sizeof(bytes));
        assert(n > 0);
        received += n;
    }
    poller->Wait(events, 100);
    assert(eventFor(events, sockets.fd[0]).writable);
}

volatile sig_atomic_t interrupted = 0;
void interruptWait(int) { interrupted = 1; }

void testInterruptedWait()
{
    std::unique_ptr<IEventPoller> poller = CreateEventPoller();
    struct sigaction action;
    std::memset(&action, 0, sizeof(action));
    action.sa_handler = interruptWait;
    sigemptyset(&action.sa_mask);
    assert(sigaction(SIGALRM, &action, NULL) == 0);
    std::vector<SocketEvent> events;
    const uint64_t start = MonotonicMilliseconds();
    alarm(1);
    poller->Wait(events, 5000);
    alarm(0);
    assert(interrupted && events.empty());
    assert(MonotonicMilliseconds() - start < 4000);
    poller->Wait(events, 0);
    assert(events.empty());
}
}

int main()
{
    testLevelReadAndWriteInterest();
    testErrorsDoNotPoisonPoller();
    testEofPreservesUnreadData();
    testBackpressureRecovers();
    testInterruptedWait();
    std::cout << "socket poller contract tests passed (5 cases)\n";
}
