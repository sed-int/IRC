#pragma once
#include "Message.hpp"

// Borrowed for synchronous dispatch only. userId is resolved by the server.
struct CommandContext
{
    int userId;
    const Message& message;
};
