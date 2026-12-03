#pragma once
#include <string>
#include "Logger.hpp"

struct ConnectionConfig {
    unsigned registrationTimeoutSeconds = 120;
    unsigned pingIntervalSeconds = 120;
    unsigned pongTimeoutSeconds = 60;
    unsigned maxPassFailures = 3;
    unsigned ipMaxPassFailures = 10;
    unsigned passFailureWindowSeconds = 60;
    unsigned ipBanSeconds = 300;
};

struct AppConfig {
    ConnectionConfig connection;
    Logging::Config logging;
    bool developer = false;
    bool banner = true;
    bool color = true;
    bool explicitLogLevel = false;
};

bool LoadConfigFile(const std::string& path, bool required, AppConfig& config);
