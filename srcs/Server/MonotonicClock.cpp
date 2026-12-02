#include <stdexcept>
#include <time.h>
#include "MonotonicClock.hpp"

uint64_t MonotonicMilliseconds()
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
        throw std::runtime_error("clock_gettime failed");
    return static_cast<uint64_t>(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}
