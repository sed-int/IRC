#ifndef OUTGOINGMESSAGEQUEUE_HPP
#define OUTGOINGMESSAGEQUEUE_HPP
#include <map>
#include <string>
#include <vector>

// Buffers and transitions to writable interest, independent of the OS poller.
class OutgoingMessageQueue
{
public:
    void Open(int clientFd);
    void Close(int clientFd);
    bool Enqueue(int clientFd, const std::string& bytes);
    std::string* FindBuffer(int clientFd);
    const std::vector<int>& GetPendingWrites() const;
    void ClearPendingWrites();
private:
    std::map<int, std::string> mBuffers;
    std::vector<int> mPendingWrites;
};
#endif
