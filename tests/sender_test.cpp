#include <cassert>
#include <iostream>
#include "RepositoryFactory.hpp"
#include "SocketMessageSender.hpp"
#include "OutgoingMessageQueue.hpp"
int main()
{
    std::unique_ptr<UserRepository> users = CreateUserRepository();
    OutgoingMessageQueue output;
    SocketMessageSender sender(*users, output);
    users->ConnectUser(12);
    const int user = users->GetUserIdBySocketId(12);
    assert(!sender.SendToUser(user, "PING test"));
    output.Open(12);
    assert(output.Enqueue(12, ""));
    assert(output.GetPendingWrites().empty());
    assert(sender.SendToUser(user, "PING test"));
    assert(*output.FindBuffer(12) == "PING test\r\n");
    assert(sender.SendToUser(user, "PING second"));
    assert(output.GetPendingWrites().size() == 1);
    assert(output.GetPendingWrites()[0] == 12);
    assert(!sender.SendToUser(user, "PING test\r\nQUIT"));
    output.Close(12);
    assert(output.GetPendingWrites().empty());
    assert(output.FindBuffer(12) == NULL);
    assert(!sender.SendToUser(user, "PING later"));
    assert(!sender.SendToUser(-1, "PING unknown"));
    output.Open(12);
    assert(output.FindBuffer(12)->empty());
    assert(output.GetPendingWrites().empty());
    assert(output.Enqueue(12, "first"));
    output.ClearPendingWrites();
    assert(output.Enqueue(12, "second"));
    assert(output.GetPendingWrites().empty());
    output.FindBuffer(12)->clear();
    assert(output.Enqueue(12, "third"));
    assert(output.GetPendingWrites().size() == 1);
    std::cout << "socket sender queue tests passed\n";
}
