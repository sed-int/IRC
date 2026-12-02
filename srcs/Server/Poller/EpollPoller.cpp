#include <cerrno>
#include <map>
#include <stdexcept>
#include <system_error>
#include <cerrno>
#include <sys/epoll.h>
#include <unistd.h>
#include "Constant.hpp"
#include "EventPollerFactory.hpp"

namespace
{
class EpollPoller : public IEventPoller
{
public:
    EpollPoller() : mQueue(epoll_create1(EPOLL_CLOEXEC))
    {
        if (mQueue == -1) throw std::system_error(errno, std::generic_category(), "epoll_create1 failed");
    }
    virtual ~EpollPoller() { close(mQueue); }

    virtual void Add(int fd)
    {
        if (!mWrites.insert(std::make_pair(fd, false)).second)
            throw std::logic_error("socket already registered");
        try { change(EPOLL_CTL_ADD, fd, false); }
        catch (...) { mWrites.erase(fd); throw; }
    }

    virtual void SetWriteEnabled(int fd, bool enabled)
    {
        std::map<int, bool>::iterator it = mWrites.find(fd);
        if (it == mWrites.end()) throw std::logic_error("socket not registered");
        if (it->second == enabled) return;
        change(EPOLL_CTL_MOD, fd, enabled);
        it->second = enabled;
    }

    virtual void Remove(int fd)
    {
        if (mWrites.erase(fd) == 0) return;
        int result;
        do { result = epoll_ctl(mQueue, EPOLL_CTL_DEL, fd, NULL); }
        while (result < 0 && errno == EINTR);
        if (result < 0 && errno != ENOENT && errno != EBADF)
            throw std::system_error(errno, std::generic_category(), "epoll removal failed");
    }

    virtual void Wait(std::vector<SocketEvent>& events, int timeoutMs)
    {
        events.clear();
        struct epoll_event ready[M_SERVER_EVENT_BUFFER_SIZE];
        const int count = epoll_wait(mQueue, ready, M_SERVER_EVENT_BUFFER_SIZE, timeoutMs);
        if (count < 0 && errno == EINTR) return;
        if (count < 0) throw std::system_error(errno, std::generic_category(), "epoll_wait failed");
        for (int i = 0; i < count; ++i)
        {
            const int fd = ready[i].data.fd;
            if (mWrites.find(fd) == mWrites.end()) continue;
            SocketEvent event = {fd,
                (ready[i].events & EPOLLIN) != 0,
                (ready[i].events & EPOLLOUT) != 0,
                (ready[i].events & (EPOLLRDHUP | EPOLLHUP)) != 0,
                (ready[i].events & EPOLLERR) != 0};
            events.push_back(event);
        }
    }

private:
    EpollPoller(const EpollPoller&);
    EpollPoller& operator=(const EpollPoller&);
    int mQueue;
    std::map<int, bool> mWrites;

    void change(int operation, int fd, bool writes)
    {
        struct epoll_event event = {};
        event.events = EPOLLIN | EPOLLRDHUP;
        if (writes) event.events |= EPOLLOUT;
        event.data.fd = fd;
        int result;
        do { result = epoll_ctl(mQueue, operation, fd, &event); }
        while (result < 0 && errno == EINTR);
        if (result < 0) throw std::system_error(errno, std::generic_category(), "epoll registration failed");
    }
};
}

std::unique_ptr<IEventPoller> CreateEventPoller()
{ return std::make_unique<EpollPoller>(); }
