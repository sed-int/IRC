#pragma once
#include <string>
#include <vector>

// Parsed syntax only. All strings are owned; identity belongs to CommandContext.
struct Message
{
    std::string prefix, command;
    std::vector<std::string> parameters;
    std::string trailing, message, rawMessage;

    const std::string& GetPrefix() const { return prefix; }
    const std::string& GetCommand() const { return command; }
    const std::vector<std::string>& GetParameters() const { return parameters; }
    const std::string& GetTrailing() const { return trailing; }
    const std::string& GetMessage() const { return message; }
    const std::string& GetRawMessageData() const { return rawMessage; }
};
