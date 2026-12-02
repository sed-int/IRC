#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
#include "UserRepository.hpp"
#include "ChannelRepository.hpp"
#include "RepositoryFactory.hpp"
#include "MessageSender.hpp"
#include "ChatService.hpp"

class RecordingSender : public MessageSender
{
public:
    std::vector<int> recipients;
    std::vector<std::string> messages;
    virtual bool SendToUser(int userId, const std::string& message)
    {
        if (userId < 0) return false;
        recipients.push_back(userId);
        messages.push_back(message);
        return true;
    }
};

int main()
{
    std::unique_ptr<UserRepository> users = CreateUserRepository();
    std::unique_ptr<ChannelRepository> channels = CreateChannelRepository();
    std::unique_ptr<UserRepository> otherUsers = CreateUserRepository();
    std::unique_ptr<ChannelRepository> otherChannels = CreateChannelRepository();
    RecordingSender sender;
    ChatService chat(*users, *channels, sender);

    assert(users->ConnectUser(10));
    assert(!users->ConnectUser(10));
    int alice = users->GetUserIdBySocketId(10);
    users->SetNickName(alice, "alice");
    assert(otherUsers->GetUserIdByNickName("alice") == -1);
    assert(users->ConnectUser(11));
    int bob = users->GetUserIdBySocketId(11);
    users->SetNickName(bob, "bob");
    users->SetNickName(alice, "alice2");
    assert(users->GetUserIdByNickName("alice") == -1);
    assert(users->GetUserIdByNickName("alice2") == alice);
    users->SetNickName(alice, "");
    assert(users->GetNickName(alice) == "alice2");

    int general = channels->CreateChannel("#general");
    int dev = channels->CreateChannel("#dev");
    otherChannels->CreateChannel("#general");
    assert(chat.JoinChannel(alice, general));
    assert(channels->IsUserOperator(general, alice));
    assert(chat.JoinChannel(alice, dev));
    assert(chat.JoinChannel(bob, general));
    assert(!chat.JoinChannel(-1, general));
    assert(!chat.JoinChannel(alice, -1));
    assert(chat.JoinChannel(alice, general));
    assert(channels->GetCurrentUsersInChannel(general) == 2);
    assert(channels->GetChannelIdsForUser(alice).size() == 2);
    assert(otherChannels->GetChannelIdsForUser(alice).empty());
    assert(channels->AddOperatorIntoChannel(general, alice));
    assert(!channels->AddOperatorIntoChannel(general, -1));
    assert(channels->IsUserOperator(general, alice));
    channels->RemoveOperatorFromChannel(dev, alice);
    assert(!channels->IsUserOperator(dev, alice));

    chat.Broadcast(general, "PRIVMSG #general :hi", alice);
    assert(sender.recipients.size() == 1 && sender.recipients[0] == bob);
    assert(sender.messages[0] == "PRIVMSG #general :hi");
    channels->AddInvitedUserIntoChannel(dev, bob);
    chat.RemoveUser(bob);
    assert(!channels->IsUserInChannel(general, bob));
    assert(!channels->IsUserInvited(dev, bob));
    assert(users->GetUserIdByNickName("bob") == -1);
    chat.RemoveUser(bob); // Idempotent cleanup.
    chat.LeaveChannel(alice, general);
    assert(!channels->IsUserOperator(general, alice));
    assert(channels->GetChannelIdByName("#general") == -1);
    int recreated = channels->CreateChannel("#general");
    assert(recreated >= 0);
    assert(channels->GetCurrentUsersInChannel(recreated) == 0);
    assert(channels->GetChannelIdsForUser(alice).size() == 1);
    chat.DeleteChannel(dev);
    assert(channels->GetChannelIdsForUser(alice).empty());

    sender.recipients.clear();
    std::vector<int> recipients;
    recipients.push_back(5);
    recipients.push_back(-1);
    recipients.push_back(5);
    recipients.push_back(6);
    assert(sender.SendToUsers(recipients, "NOTICE :test") == 2);
    assert(sender.recipients.size() == 2);
    assert(sender.recipients[0] == 5 && sender.recipients[1] == 6);
    assert(sender.SendToUsers(std::vector<int>(), "empty") == 0);
    std::cout << "repository, membership and sender tests passed\n";
}
