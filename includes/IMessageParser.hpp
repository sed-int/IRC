#pragma once
#include <optional>
#include <string_view>
#include "Message.hpp"

class IMessageParser
{
public:
    virtual ~IMessageParser() = default;
    // Input is one CRLF-free line; a successful result owns its data.
    virtual std::optional<Message> Parse(std::string_view line) const = 0;
};
