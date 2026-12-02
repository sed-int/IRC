#include "OutgoingMessageQueue.hpp"

void OutgoingMessageQueue::Open(int clientFd)
{ mBuffers.insert(std::make_pair(clientFd, std::string())); }

void OutgoingMessageQueue::Close(int clientFd)
{
    mBuffers.erase(clientFd);
    for (std::vector<int>::iterator it = mPendingWrites.begin(); it != mPendingWrites.end();)
    {
        if (*it == clientFd) it = mPendingWrites.erase(it);
        else ++it;
    }
}

bool OutgoingMessageQueue::Enqueue(int clientFd, const std::string& bytes)
{
    std::map<int, std::string>::iterator it = mBuffers.find(clientFd);
    if (it == mBuffers.end()) return false;
    if (bytes.empty()) return true;
    if (it->second.empty())
    {
        mPendingWrites.push_back(clientFd);
        try { it->second.append(bytes); }
        catch (...) { mPendingWrites.pop_back(); throw; }
    }
    else it->second.append(bytes);
    return true;
}

std::string* OutgoingMessageQueue::FindBuffer(int clientFd)
{
    std::map<int, std::string>::iterator it = mBuffers.find(clientFd);
    return it == mBuffers.end() ? NULL : &it->second;
}

const std::vector<int>& OutgoingMessageQueue::GetPendingWrites() const
{ return mPendingWrites; }

void OutgoingMessageQueue::ClearPendingWrites()
{ mPendingWrites.clear(); }
