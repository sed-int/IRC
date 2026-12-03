#pragma once
#include <string>
#include "Config.hpp"

struct RuntimeOptions : AppConfig {
    enum class Action { Run, Help, Version };
    Action action = Action::Run;
    int port = 0;
    std::string password;
    std::string configFile = "ircserv.toml";
    bool configLoaded = false;
};
RuntimeOptions ParseRuntimeOptions(int argc, char* argv[]);
const char* RuntimeUsage();
