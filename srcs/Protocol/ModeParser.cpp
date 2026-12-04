#include <limits>
#include <sstream>
#include "CommandParser.hpp"

namespace Protocol
{
ModeRequest DecodeMode(const Message& message)
{
    ModeRequest result;
    if (message.parameters.empty()) return result;
    result.missing = false;
    result.target = message.parameters[0];
    result.channelTarget = !result.target.empty()
        && (result.target.front() == '#' || result.target.front() == '&');
    result.query = message.parameters.size() < 2;
    if (result.query || !result.channelTarget) return result;
    const auto& modes = message.parameters[1];
    if (modes.empty() || (modes.front() != '+' && modes.front() != '-')) {
        result.syntaxError = ModeSyntaxError::InvalidSign;
        return result;
    }
    std::size_t argument = 2;
    for (std::size_t index = 1; index < modes.size(); ++index) {
        const char mode = modes[index];
        if (std::string("itkol").find(mode) == std::string::npos) {
            result.syntaxError = ModeSyntaxError::UnknownMode;
            result.unknownMode = mode;
            result.operations.clear();
            return result;
        }
        ModeOperation operation;
        operation.mode = std::string(1, modes.front()) + mode;
        const bool consumes = mode == 'o' || (modes.front() == '+' && (mode == 'k' || mode == 'l'));
        if (consumes) {
            if (argument >= message.parameters.size() || message.parameters[argument].empty()) {
                operation.error = ModeArgumentError::Missing;
            } else {
                operation.argument = message.parameters[argument];
                if (operation.mode == "+l") {
                    std::istringstream input(operation.argument);
                    unsigned long value = 0;
                    input >> value;
                    if (input.fail() || !input.eof() || operation.argument.front() == '-'
                        || value == 0 || value > std::numeric_limits<unsigned int>::max())
                        operation.error = ModeArgumentError::InvalidLimit;
                    else operation.limit = static_cast<unsigned int>(value);
                }
            }
            ++argument;
        }
        result.operations.push_back(std::move(operation));
    }
    return result;
}
}
