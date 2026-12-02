#include <cerrno>
#include <fcntl.h>
#include <map>
#include <stdexcept>
#include <system_error>
#include <sys/event.h>
#include <unistd.h>
#include "Constant.hpp"
#include "EventPollerFactory.hpp"

namespace
{
class KqueuePoller : public IEventPoller
{
public:
    KqueuePoller() : mQueue(kqueue())
    {
        if (mQueue == -1) throw std::system_error(errno, std::generic_category(), "kqueue failed");
        if (fcntl(mQueue, F_SETFD, FD_CLOEXEC) == -1)
        {
            const int error = errno;
            close(mQueue);
            throw std::system_error(error, std::generic_category(), "kqueue close-on-exec failed");
        }
    }
    virtual ~KqueuePoller() { close(mQueue); }

    virtual void Add(int fd)
    {
        if (!mWrites.insert(std::make_pair(fd, false)).second)
            throw std::logic_error("socket already registered");
        try { change(fd, EVFILT_READ, EV_ADD | EV_ENABLE); }
        catch (...) { mWrites.erase(fd); throw; }
    }

    virtual void SetWriteEnabled(int fd, bool enabled)
    {
        std::map<int, bool>::iterator it = mWrites.find(fd);
        if (it == mWrites.end()) throw std::logic_error("socket not registered");
        if (it->second == enabled) return;
        change(fd, EVFILT_WRITE, enabled ? EV_ADD | EV_ENABLE : EV_DELETE);
        it->second = enabled;
    }

    virtual void Remove(int fd)
    {
        std::map<int, bool>::iterator it = mWrites.find(fd);
        if (it == mWrites.end()) return;
        const bool writes = it->second;
        mWrites.erase(it);
        // Attempt both removals even when one fails; the caller still closes fd.
        int readError = removeFilter(fd, EVFILT_READ);
        int writeError = writes ? removeFilter(fd, EVFILT_WRITE) : 0;
        if (readError || writeError) throw std::system_error(readError ? readError : writeError, std::generic_category(), "kevent removal failed");
    }

    virtual void Wait(std::vector<SocketEvent>& events, int timeoutMs)
    {
        events.clear();
        struct kevent ready[M_SERVER_EVENT_BUFFER_SIZE];
        struct timespec timeout = {timeoutMs / 1000, (timeoutMs % 1000) * 1000000};
        const int count = kevent(mQueue, NULL, 0, ready, M_SERVER_EVENT_BUFFER_SIZE, &timeout);
        if (count < 0 && errno == EINTR) return;
        if (count < 0) throw std::system_error(errno, std::generic_category(), "kevent wait failed");
        for (int i = 0; i < count; ++i)
        {
            const int fd = static_cast<int>(ready[i].ident);
            if (mWrites.find(fd) == mWrites.end()) continue;
            size_t index = 0;
            while (index < events.size() && events[index].fd != fd) ++index;
            if (index == events.size())
            {
                SocketEvent event = {fd, false, false, false, false};
                events.push_back(event);
            }
            SocketEvent& event = events[index];
            event.readable = event.readable || ready[i].filter == EVFILT_READ;
            event.writable = event.writable || ready[i].filter == EVFILT_WRITE;
            event.peerClosed = event.peerClosed || (ready[i].flags & EV_EOF);
            event.error = event.error || (ready[i].flags & EV_ERROR)
                || ((ready[i].flags & EV_EOF) && ready[i].fflags != 0);
        }
    }

private:
    KqueuePoller(const KqueuePoller&);
    KqueuePoller& operator=(const KqueuePoller&);
    int mQueue;
    std::map<int, bool> mWrites;

    int apply(int fd, short filter, unsigned short flags)
    {
        struct kevent event;
        EV_SET(&event, fd, filter, flags, 0, 0, NULL);
        int result;
        do { result = kevent(mQueue, &event, 1, NULL, 0, NULL); }
        while (result < 0 && errno == EINTR);
        return result < 0 ? errno : 0;
    }
    int removeFilter(int fd, short filter)
    {
        const int error = apply(fd, filter, EV_DELETE);
        return error == ENOENT || error == EBADF ? 0 : error;
    }
    void change(int fd, short filter, unsigned short flags)
    {
        const int error = apply(fd, filter, flags);
        if (error && !(flags == EV_DELETE && error == ENOENT))
            throw std::system_error(error, std::generic_category(), "kevent registration failed");
    }
};
}

std::unique_ptr<IEventPoller> CreateEventPoller()
{ return std::make_unique<KqueuePoller>(); }
