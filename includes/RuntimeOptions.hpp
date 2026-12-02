#pragma once
#include <string>
#include "Logger.hpp"

struct RuntimeOptions {
    enum class Action { Run, Help, Version };
    Action action = Action::Run;
    int port = 0;
    std::string password;
    bool developer = false;
    bool banner = true;
    bool color = false;
    Logging::Config logging;
};
RuntimeOptions ParseRuntimeOptions(int argc, char* argv[]);
const char* RuntimeUsage();
