#include <cassert>
#include <iostream>
#include "ConnectionDeadlines.hpp"

int main()
{
    ConnectionDeadlines deadlines;
    std::vector<int> expired;
    assert(deadlines.NextWaitMs(1000, 200) == 200);
    deadlines.Schedule(12, 1000, 10000);
    deadlines.GetExpired(10999, expired);
    assert(expired.empty());
    assert(deadlines.NextWaitMs(1000, 200) == 200);
    assert(deadlines.NextWaitMs(10999, 200) == 1);
    assert(deadlines.NextWaitMs(11000, 200) == 0);
    deadlines.GetExpired(11000, expired);
    assert(expired.size() == 1 && expired[0] == 12);
    deadlines.Cancel(12);
    deadlines.Cancel(12);
    deadlines.GetExpired(12000, expired);
    assert(expired.empty());
    deadlines.Schedule(12, 2000, 10000);
    deadlines.Schedule(12, 5000, 10000);
    deadlines.Schedule(13, 6000, 10000);
    deadlines.GetExpired(12000, expired);
    assert(expired.empty());
    deadlines.GetExpired(15000, expired);
    assert(expired.size() == 1 && expired[0] == 12);
    deadlines.Cancel(12);
    assert(deadlines.NextWaitMs(15999, 200) == 1);
    deadlines.GetExpired(16000, expired);
    assert(expired.size() == 1 && expired[0] == 13);
    std::cout << "connection deadline tests passed\n";
}
