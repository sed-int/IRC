#pragma once
#include <string>
struct BuildInfo {
    const char* version;
    const char* revision;
    const char* utc;
    const char* compiler;
    const char* poller;
};
const BuildInfo& GetBuildInfo();
std::string VersionDescription();
