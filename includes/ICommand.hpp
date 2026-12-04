#ifndef ICOMMAND_HPP
#define ICOMMAND_HPP
#include "CommandContext.hpp"
class ICommand
{
public:
    virtual ~ICommand() {}
    virtual void Execute(const CommandContext& context) = 0;
};
#endif
