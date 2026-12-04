#pragma once
#include "Message.hpp"
#include "CommandRequests.hpp"

namespace Protocol
{
// Pure decoders. Diagnostics are data so services can preserve error priority.
JoinRequest DecodeJoin(const Message& message);
PartRequest DecodePart(const Message& message);
KickRequest DecodeKick(const Message& message);
PrivmsgRequest DecodePrivmsg(const Message& message);
NickRequest DecodeNick(const Message& message);
PassRequest DecodePass(const Message& message);
UserRequest DecodeUser(const Message& message);
InviteRequest DecodeInvite(const Message& message);
TopicRequest DecodeTopic(const Message& message);
PingRequest DecodePing(const Message& message);
PongRequest DecodePong(const Message& message);
QuitRequest DecodeQuit(const Message& message);
ModeRequest DecodeMode(const Message& message);
}
