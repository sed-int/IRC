#include "ConnectionPolicy.hpp"
#include <cassert>
#include <iostream>

int main() {
    ConnectionConfig config;
    ConnectionPolicy policy(config);
    ConnectionPolicy boundary(config);
    boundary.Open(40, "deadline", 10);
    assert(!boundary.DeadlineExpired(40, 120009));
    assert(boundary.DeadlineExpired(40, 120010));
    assert(!boundary.Registered(40, 120010));
    assert(boundary.Due(120010).size() == 1);
    assert(boundary.Due(120010)[0].kind == ConnectionPolicy::Kind::RegistrationTimeout);
    boundary.Close(40);
    boundary.Open(40, "deadline", 10);
    assert(boundary.Registered(40, 120009));
    policy.Open(10, "a", 1000);
    policy.Activity(10, 120998); // Pre-registration traffic cannot extend the deadline.
    assert(policy.Due(120999).empty());
    auto events = policy.Due(121000);
    assert(events.size() == 1 && events[0].kind == ConnectionPolicy::Kind::RegistrationTimeout);
    policy.Close(10);
    policy.Open(10, "a", 200000);
    policy.Registered(10, 200000);
    assert(policy.Due(319999).empty());
    events = policy.Due(320000);
    assert(events.size() == 1 && events[0].kind == ConnectionPolicy::Kind::SendPing);
    const auto token = events[0].token;
    assert(!policy.Pong(10, "wrong", 350000));
    policy.Activity(10, 379999);
    assert(policy.Due(379999).empty());
    assert(policy.Due(380000)[0].kind == ConnectionPolicy::Kind::PongTimeout);
    policy.Close(10);
    policy.Open(10, "a", 400000);
    policy.Registered(10, 400000);
    events = policy.Due(520000);
    assert(events[0].token != token);
    assert(!policy.Pong(10, token, 520001));
    assert(policy.Pong(10, events[0].token, 520001));
    assert(policy.Due(640000).empty());
    policy.Activity(10, 640000);
    assert(policy.Due(640001).empty());
    policy.Close(10);
    policy.Open(11, "b", 0);
    assert(policy.FailedPass(11, 1) == ConnectionPolicy::Failure::None);
    assert(policy.FailedPass(11, 2) == ConnectionPolicy::Failure::None);
    assert(policy.FailedPass(11, 3) == ConnectionPolicy::Failure::ConnectionLimit);
    policy.BeginClose(11, "pass_limit", 3);
    assert(policy.IsClosing(11));
    assert(policy.Due(1002).empty());
    assert(policy.Due(1003)[0].kind == ConnectionPolicy::Kind::Close);
    policy.Close(11);
    for (int i = 0; i < 10; ++i) {
        policy.Open(20 + i, "shared", 0);
        auto result = policy.FailedPass(20 + i, 100);
        assert(result == (i == 9 ? ConnectionPolicy::Failure::IpBan : ConnectionPolicy::Failure::None));
        policy.Close(20 + i);
    }
    assert(policy.IsBanned("shared", 300099));
    assert(!policy.IsBanned("shared", 300100));
    assert(!policy.IsBanned("other", 101));
    policy.Open(30, "window", 0);
    assert(policy.FailedPass(30, 0) == ConnectionPolicy::Failure::None);
    policy.Close(30);
    policy.Open(30, "window", 60000);
    assert(policy.FailedPass(30, 60000) == ConnectionPolicy::Failure::None);
    policy.Close(30);
    assert(policy.NextWaitMs(1000000, 200) == 200);
    ConnectionConfig shortWindow;
    shortWindow.ipMaxPassFailures = 2;
    ConnectionPolicy window(shortWindow);
    window.Open(1, "ip", 0);
    assert(window.FailedPass(1, 0) == ConnectionPolicy::Failure::None);
    window.Close(1);
    window.Open(1, "ip", 60000);
    assert(window.FailedPass(1, 60000) == ConnectionPolicy::Failure::None);
    assert(!window.IsBanned("ip", 60000));
    assert(window.FailedPass(1, 60001) == ConnectionPolicy::Failure::IpBan);
    ConnectionPolicy capacity(config);
    for (int i = 0; i < 10000; ++i) {
        capacity.Open(1, std::to_string(i), 0);
        assert(capacity.FailedPass(1, 0) == ConnectionPolicy::Failure::None);
        capacity.Close(1);
    }
    capacity.Open(1, "overflow", 0);
    assert(capacity.FailedPass(1, 0) == ConnectionPolicy::Failure::TrackingCapacity);
    capacity.Close(1);
    capacity.Open(1, "overflow", 60000);
    assert(capacity.FailedPass(1, 60000) == ConnectionPolicy::Failure::None);
    std::cout << "connection registration, heartbeat and authentication policy tests passed\n";
}
