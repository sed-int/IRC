#ifndef MESSAGESENDER_HPP
#define MESSAGESENDER_HPP

#include <cstddef>
#include <string>
#include <vector>

class MessageSender
{
public:
    virtual ~MessageSender() {}
    // message is one IRC line without CRLF. True means queued, not delivered.
    virtual bool SendToUser(int userId, const std::string& message) = 0;
    // Distinct recipients only; an unavailable recipient does not stop the batch.
    virtual std::size_t SendToUsers(const std::vector<int>& userIds,
                                  const std::string& message);
};
#endif
