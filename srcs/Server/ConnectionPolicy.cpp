#include "ConnectionPolicy.hpp"

namespace {
uint64_t milliseconds(unsigned seconds) { return static_cast<uint64_t>(seconds) * 1000; }
void expire(std::deque<uint64_t>& failures, uint64_t now, uint64_t window) {
    while (!failures.empty() && now >= failures.front() && now - failures.front() >= window)
        failures.pop_front();
}
}

void ConnectionPolicy::Open(int fd, const std::string& ip, uint64_t now) {
    State state;
    state.ip = ip;
    state.deadline = now + milliseconds(config_.registrationTimeoutSeconds);
    connections_[fd] = std::move(state);
}
void ConnectionPolicy::Close(int fd) { connections_.erase(fd); }
bool ConnectionPolicy::Registered(int fd, uint64_t now) {
    auto it = connections_.find(fd);
    if (it == connections_.end() || IsClosing(fd)) return false;
    if (it->second.registered) return true;
    if (now >= it->second.deadline) return false;
    it->second.registered = true;
    it->second.deadline = now + milliseconds(config_.pingIntervalSeconds);
    return true;
}
bool ConnectionPolicy::DeadlineExpired(int fd, uint64_t now) const {
    auto it = connections_.find(fd);
    return it != connections_.end() && !IsClosing(fd) && now >= it->second.deadline
        && (!it->second.registered || !it->second.token.empty());
}
void ConnectionPolicy::Activity(int fd, uint64_t now) {
    auto it = connections_.find(fd);
    if (it != connections_.end() && it->second.registered && it->second.token.empty() && !IsClosing(fd))
        it->second.deadline = now + milliseconds(config_.pingIntervalSeconds);
}
bool ConnectionPolicy::Pong(int fd, const std::string& token, uint64_t now) {
    auto it = connections_.find(fd);
    if (it == connections_.end() || IsClosing(fd) || it->second.token.empty()
        || it->second.token != token || now >= it->second.deadline) return false;
    it->second.token.clear();
    it->second.deadline = now + milliseconds(config_.pingIntervalSeconds);
    return true;
}
void ConnectionPolicy::Prune(uint64_t now) {
    if (now < nextPrune_) return;
    nextPrune_ = now + 1000;
    for (auto it = ips_.begin(); it != ips_.end();) {
        expire(it->second.failures, now, milliseconds(config_.passFailureWindowSeconds));
        if (it->second.failures.empty() && it->second.bannedUntil <= now) it = ips_.erase(it);
        else ++it;
    }
}
bool ConnectionPolicy::IsBanned(const std::string& ip, uint64_t now) {
    Prune(now);
    auto it = ips_.find(ip);
    return it != ips_.end() && it->second.bannedUntil > now;
}
ConnectionPolicy::Failure ConnectionPolicy::FailedPass(int fd, uint64_t now) {
    auto client = connections_.find(fd);
    if (client == connections_.end() || client->second.registered || IsClosing(fd)) return Failure::None;
    ++client->second.failures;
    Prune(now);
    auto ip = ips_.find(client->second.ip);
    // Bound retained failure history. If saturated, reject this failed authentication
    // rather than creating untracked retries or evicting an existing ban.
    if (ip == ips_.end()) {
        if (ips_.size() >= 10000) return Failure::TrackingCapacity;
        ip = ips_.emplace(client->second.ip, IpState{}).first;
    }
    if (ip->second.bannedUntil > now) return Failure::IpBan;
    expire(ip->second.failures, now, milliseconds(config_.passFailureWindowSeconds));
    ip->second.failures.push_back(now);
    if (ip->second.failures.size() >= config_.ipMaxPassFailures) {
        ip->second.bannedUntil = now + milliseconds(config_.ipBanSeconds);
        ip->second.failures.clear();
        return Failure::IpBan;
    }
    return client->second.failures >= config_.maxPassFailures ? Failure::ConnectionLimit : Failure::None;
}
void ConnectionPolicy::BeginClose(int fd, const std::string& reason, uint64_t now) {
    auto it = connections_.find(fd);
    if (it == connections_.end() || IsClosing(fd)) return;
    it->second.closeReason = reason;
    it->second.deadline = now + 1000; // Bounded final ERROR flush, never a blocking write.
}
bool ConnectionPolicy::IsClosing(int fd) const {
    auto it = connections_.find(fd);
    return it != connections_.end() && !it->second.closeReason.empty();
}
std::string ConnectionPolicy::CloseReason(int fd) const {
    auto it = connections_.find(fd);
    return it == connections_.end() ? "closed" : it->second.closeReason;
}
std::vector<ConnectionPolicy::Event> ConnectionPolicy::Due(uint64_t now) {
    Prune(now);
    std::vector<Event> events;
    for (auto& [fd, state] : connections_) {
        if (state.deadline > now) continue;
        if (!state.closeReason.empty()) events.push_back({fd, Kind::Close, {}});
        else if (!state.registered) events.push_back({fd, Kind::RegistrationTimeout, {}});
        else if (!state.token.empty()) events.push_back({fd, Kind::PongTimeout, {}});
        else {
            state.token = "irc-" + std::to_string(++sequence_) + "-" + std::to_string(fd);
            state.deadline = now + milliseconds(config_.pongTimeoutSeconds);
            events.push_back({fd, Kind::SendPing, state.token});
        }
    }
    return events;
}
int ConnectionPolicy::NextWaitMs(uint64_t now, int maximum) const {
    for (const auto& [fd, state] : connections_) {
        (void)fd;
        if (state.deadline <= now) return 0;
        if (state.deadline - now < static_cast<uint64_t>(maximum))
            maximum = static_cast<int>(state.deadline - now);
    }
    return maximum;
}
