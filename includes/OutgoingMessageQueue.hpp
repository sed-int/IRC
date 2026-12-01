#ifndef OUTGOINGMESSAGEQUEUE_HPP
#define OUTGOINGMESSAGEQUEUE_HPP
#include <map>
#include <string>
#include <vector>
#include <sys/event.h>

// Transport state shared by the socket sender and the kqueue event loop.
class OutgoingMessageQueue
{
public:
    void Open(int clientFd);
    void Close(int clientFd);
    bool Enqueue(int clientFd, const std::string& bytes);
    std::string* FindBuffer(int clientFd);
    const std::vector<struct kevent>& GetEvents() const;
    void ClearEvents();
private:
    std::map<int, std::string> mBuffers;
    std::vector<struct kevent> mEvents;
};
#endif
