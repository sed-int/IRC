#include "OutgoingMessageQueue.hpp"

void OutgoingMessageQueue::Open(int clientFd)
{ mBuffers.insert(std::make_pair(clientFd, std::string())); }

void OutgoingMessageQueue::Close(int clientFd)
{
    mBuffers.erase(clientFd);
    for (std::vector<struct kevent>::iterator it = mEvents.begin(); it != mEvents.end();)
    {
        if (it->ident == static_cast<uintptr_t>(clientFd)) it = mEvents.erase(it);
        else ++it;
    }
}

bool OutgoingMessageQueue::Enqueue(int clientFd, const std::string& bytes)
{
    std::map<int, std::string>::iterator it = mBuffers.find(clientFd);
    if (it == mBuffers.end()) return false;
    if (it->second.empty())
    {
        struct kevent event;
        EV_SET(&event, clientFd, EVFILT_WRITE, EV_ADD | EV_ENABLE, 0, 0, NULL);
        mEvents.push_back(event);
        try { it->second.append(bytes); }
        catch (...) { mEvents.pop_back(); throw; }
    }
    else it->second.append(bytes);
    return true;
}

std::string* OutgoingMessageQueue::FindBuffer(int clientFd)
{
    std::map<int, std::string>::iterator it = mBuffers.find(clientFd);
    return it == mBuffers.end() ? NULL : &it->second;
}

const std::vector<struct kevent>& OutgoingMessageQueue::GetEvents() const
{ return mEvents; }

void OutgoingMessageQueue::ClearEvents()
{ mEvents.clear(); }
