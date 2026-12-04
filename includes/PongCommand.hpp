#pragma once
#include "ICommand.hpp"
class Server;

class PongCommand : public ICommand {
public:
    explicit PongCommand(Server& server) : server_(server) {}
    void Execute(const CommandContext& context) override;
private:
    Server& server_;
};
