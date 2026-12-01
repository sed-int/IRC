#include <cassert>
#include <iostream>
#include "RepositoryFactory.hpp"
#include "SocketMessageSender.hpp"
#include "OutgoingMessageQueue.hpp"
int main()
{
    std::auto_ptr<UserRepository> users = CreateUserRepository();
    OutgoingMessageQueue output;
    SocketMessageSender sender(*users, output);
    users->ConnectUser(12);
    const int user = users->GetUserIdBySocketId(12);
    assert(!sender.SendToUser(user, "PING test"));
    output.Open(12);
    assert(sender.SendToUser(user, "PING test"));
    assert(*output.FindBuffer(12) == "PING test\r\n");
    assert(!sender.SendToUser(user, "PING test\r\nQUIT"));
    output.Close(12);
    assert(output.GetEvents().empty());
    assert(!sender.SendToUser(user, "PING later"));
    assert(!sender.SendToUser(-1, "PING unknown"));
    output.Open(12);
    assert(output.FindBuffer(12)->empty());
    std::cout << "socket sender queue tests passed\n";
}
