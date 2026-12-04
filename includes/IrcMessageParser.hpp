#pragma once
#include "IMessageParser.hpp"

class IrcMessageParser final : public IMessageParser
{
public:
    std::optional<Message> Parse(std::string_view line) const override;
};
