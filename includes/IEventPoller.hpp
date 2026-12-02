#ifndef IEVENTPOLLER_HPP
#define IEVENTPOLLER_HPP
#include <vector>

struct SocketEvent
{
    int fd;
    bool readable;
    bool writable;
    bool peerClosed;
    bool error;
};

// Owns only the polling device. Registered sockets belong to the caller.
class IEventPoller
{
public:
    virtual ~IEventPoller() {}
    virtual void Add(int fd) = 0;
    virtual void SetWriteEnabled(int fd, bool enabled) = 0;
    virtual void Remove(int fd) = 0;
    // Replaces events; a timeout or EINTR yields an empty result.
    virtual void Wait(std::vector<SocketEvent>& events, int timeoutMs) = 0;
};
#endif
