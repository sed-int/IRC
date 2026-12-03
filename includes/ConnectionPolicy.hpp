#pragma once
#include "Config.hpp"
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

// Socket-independent connection policy. Every time argument uses a monotonic clock.
class ConnectionPolicy {
public:
    enum class Kind { RegistrationTimeout, SendPing, PongTimeout, Close };
    enum class Failure { None, ConnectionLimit, IpBan, TrackingCapacity };
    struct Event { int fd; Kind kind; std::string token; };
    explicit ConnectionPolicy(const ConnectionConfig& config) : config_(config) {}
    void Open(int fd, const std::string& ip, uint64_t now);
    void Close(int fd);
    bool Registered(int fd, uint64_t now);
    bool DeadlineExpired(int fd, uint64_t now) const;
    void Activity(int fd, uint64_t now);
    bool Pong(int fd, const std::string& token, uint64_t now);
    Failure FailedPass(int fd, uint64_t now);
    bool IsBanned(const std::string& ip, uint64_t now);
    void BeginClose(int fd, const std::string& reason, uint64_t now);
    bool IsClosing(int fd) const;
    std::string CloseReason(int fd) const;
    std::vector<Event> Due(uint64_t now);
    int NextWaitMs(uint64_t now, int maximum) const;
private:
    struct State {
        std::string ip, token, closeReason;
        uint64_t deadline = 0;
        unsigned failures = 0;
        bool registered = false;
    };
    struct IpState { std::deque<uint64_t> failures; uint64_t bannedUntil = 0; };
    void Prune(uint64_t now);
    ConnectionConfig config_;
    std::map<int, State> connections_;
    std::map<std::string, IpState> ips_;
    uint64_t sequence_ = 0;
    uint64_t nextPrune_ = 0;
};
