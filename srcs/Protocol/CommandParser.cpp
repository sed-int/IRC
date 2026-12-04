#include "CommandParser.hpp"

namespace
{
// JOIN preserves a terminal empty field for positional keys. Other commands
// historically used getline semantics (no final empty field).
std::vector<std::string> commaList(const std::string& input, bool keepFinalEmpty)
{
    std::vector<std::string> result;
    std::size_t start = 0;
    while (start < input.size()) {
        const auto end = input.find(',', start);
        if (end == std::string::npos) {
            result.push_back(input.substr(start));
            return result;
        }
        result.push_back(input.substr(start, end - start));
        start = end + 1;
    }
    if (keepFinalEmpty) result.emplace_back();
    return result;
}
std::optional<std::string> firstParameter(const Message& message)
{
    if (message.parameters.empty()) return std::nullopt;
    return message.parameters.front();
}
}

namespace Protocol
{
JoinRequest DecodeJoin(const Message& message)
{
    JoinRequest result;
    if (message.parameters.empty()) return result;
    result.missing = false;
    const auto names = commaList(message.parameters[0], true);
    const auto keys = message.parameters.size() == 2
        ? commaList(message.parameters[1], true) : std::vector<std::string>{};
    for (std::size_t index = 0; index < names.size(); ++index) {
        const auto& name = names[index];
        result.targets.push_back({name, index < keys.size() ? keys[index] : "",
                                  name.size() > 1 && name.size() <= 200 && name.front() == '#'});
    }
    return result;
}
PartRequest DecodePart(const Message& message)
{
    if (message.parameters.empty()) return {};
    return {false, commaList(message.parameters[0], false)};
}
KickRequest DecodeKick(const Message& message)
{
    if (message.parameters.size() < 2) return {};
    return {false, message.parameters[0], commaList(message.parameters[1], false), message.trailing};
}
PrivmsgRequest DecodePrivmsg(const Message& message)
{
    if (message.parameters.empty()) return {};
    return {false, commaList(message.parameters[0], false), message.trailing};
}
NickRequest DecodeNick(const Message& message)
{
    const auto nickname = firstParameter(message);
    const bool valid = nickname && !nickname->empty() && nickname->front() != '#'
        && nickname->front() != '&' && nickname->front() != ':';
    return {nickname, valid};
}
PassRequest DecodePass(const Message& message) { return {firstParameter(message)}; }
UserRequest DecodeUser(const Message& message)
{
    if (message.parameters.size() < 3 || message.parameters[0].empty()) return {};
    return {false, message.parameters[0], message.parameters[1], message.parameters[2]};
}
InviteRequest DecodeInvite(const Message& message)
{
    if (message.parameters.size() < 2) return {};
    return {false, message.parameters[0], message.parameters[1]};
}
TopicRequest DecodeTopic(const Message& message)
{
    if (message.parameters.empty()) return {};
    return {false, message.parameters[0], message.trailing};
}
PingRequest DecodePing(const Message& message)
{
    if (!message.parameters.empty()) return {message.parameters[0]};
    if (!message.trailing.empty()) return {message.trailing.substr(1)};
    return {};
}
PongRequest DecodePong(const Message& message)
{
    if (!message.trailing.empty()) return {message.trailing.substr(1)};
    if (!message.parameters.empty()) return {message.parameters.back()};
    return {};
}
QuitRequest DecodeQuit(const Message& message) { return {message.trailing}; }
}
