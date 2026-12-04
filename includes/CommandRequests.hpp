#pragma once
#include <optional>
#include <string>
#include <vector>

namespace Protocol
{
struct JoinTarget { std::string name, key; bool validName = false; };
struct JoinRequest { bool missing = true; std::vector<JoinTarget> targets; };
struct PartRequest { bool missing = true; std::vector<std::string> channels; };
struct KickRequest {
    bool missing = true;
    std::string channel;
    std::vector<std::string> nicknames;
    std::string reason;
};
struct PrivmsgRequest { bool missing = true; std::vector<std::string> targets; std::string body; };
struct NickRequest { std::optional<std::string> nickname; bool validName = false; };
struct PassRequest { std::optional<std::string> password; };
struct UserRequest { bool missing = true; std::string username, hostname, hostAddress; };
struct InviteRequest { bool missing = true; std::string nickname, channel; };
struct TopicRequest { bool missing = true; std::string channel, topic; };
struct PingRequest { std::optional<std::string> token; };
struct PongRequest { std::optional<std::string> token; };
struct QuitRequest { std::string reason; };

enum class ModeSyntaxError { None, InvalidSign, UnknownMode };
enum class ModeArgumentError { None, Missing, InvalidLimit };
struct ModeOperation {
    std::string mode, argument;
    unsigned int limit = 0;
    ModeArgumentError error = ModeArgumentError::None;
};
struct ModeRequest {
    bool missing = true, query = false, channelTarget = false;
    std::string target;
    ModeSyntaxError syntaxError = ModeSyntaxError::None;
    char unknownMode = '\0';
    std::vector<ModeOperation> operations;
};
}
