#include <set>
#include "MessageSender.hpp"

std::size_t MessageSender::SendToUsers(const std::vector<int>& userIds,
                                     const std::string& message)
{
    std::set<int> seen;
    std::size_t accepted = 0;
    for (std::vector<int>::const_iterator it = userIds.begin(); it != userIds.end(); ++it)
        if (seen.insert(*it).second && SendToUser(*it, message)) ++accepted;
    return accepted;
}
