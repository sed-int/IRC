#include <sstream>
#include "IrcMessageParser.hpp"

std::optional<Message> IrcMessageParser::Parse(std::string_view line) const
{
    Message result;
    result.rawMessage = std::string(line);
    std::istringstream input(result.rawMessage);
    if (!line.empty() && line.front() == ':') {
        std::getline(input, result.prefix, ' ');
        result.prefix.erase(0, 1);
    }
    if (!std::getline(input, result.command, ' ') || result.command.empty()
        || result.command.front() == ':') return std::nullopt;
    std::getline(input, result.message);
    std::istringstream arguments(result.message);
    std::string token;
    while (std::getline(arguments, token, ' ')) {
        if (token.empty()) continue;
        if (token.front() == ':') {
            result.trailing = token;
            if (!arguments.eof()) {
                std::string remainder;
                std::getline(arguments, remainder);
                result.trailing += " " + remainder;
            }
            break;
        }
        result.parameters.push_back(token);
    }
    for (char& letter : result.command)
        if (letter >= 'a' && letter <= 'z') letter = static_cast<char>(letter - 'a' + 'A');
    return result;
}
