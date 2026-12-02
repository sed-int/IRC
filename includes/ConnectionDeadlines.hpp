#ifndef CONNECTIONDEADLINES_HPP
#define CONNECTIONDEADLINES_HPP
#include <map>
#include <stdint.h>
#include <vector>

class ConnectionDeadlines
{
public:
    void Schedule(int fd, uint64_t nowMs, unsigned int timeoutMs);
    void Cancel(int fd);
    int NextWaitMs(uint64_t nowMs, int maxWaitMs) const;
    void GetExpired(uint64_t nowMs, std::vector<int>& fds) const;
private:
    std::map<int, uint64_t> mDeadlines;
};
#endif
