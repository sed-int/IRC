#ifndef ICOMMAND_HPP
#define ICOMMAND_HPP
class Message;
class ICommand
{
public:
    virtual ~ICommand() {}
    virtual void Execute(const Message& message) = 0;
};
#endif
