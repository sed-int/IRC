#include "ConnectionDeadlines.hpp"

void ConnectionDeadlines::Schedule(int fd, uint64_t nowMs, unsigned int timeoutMs)
{ mDeadlines[fd] = nowMs + timeoutMs; }

void ConnectionDeadlines::Cancel(int fd)
{ mDeadlines.erase(fd); }

int ConnectionDeadlines::NextWaitMs(uint64_t nowMs, int maxWaitMs) const
{
    int waitMs = maxWaitMs;
    for (std::map<int, uint64_t>::const_iterator it = mDeadlines.begin(); it != mDeadlines.end(); ++it)
    {
        if (it->second <= nowMs) return 0;
        const uint64_t remaining = it->second - nowMs;
        if (remaining < static_cast<uint64_t>(waitMs)) waitMs = static_cast<int>(remaining);
    }
    return waitMs;
}

void ConnectionDeadlines::GetExpired(uint64_t nowMs, std::vector<int>& fds) const
{
    fds.clear();
    for (std::map<int, uint64_t>::const_iterator it = mDeadlines.begin(); it != mDeadlines.end(); ++it)
        if (it->second <= nowMs) fds.push_back(it->first);
}
