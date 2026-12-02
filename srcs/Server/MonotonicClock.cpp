#include <stdexcept>
#include <system_error>
#include <cerrno>
#include <time.h>
#include "MonotonicClock.hpp"

uint64_t MonotonicMilliseconds()
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
        throw std::system_error(errno, std::generic_category(), "clock_gettime failed");
    return static_cast<uint64_t>(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}
