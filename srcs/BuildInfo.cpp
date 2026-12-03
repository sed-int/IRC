#include "BuildInfo.hpp"
#include "BuildInfo.generated.hpp"
#include <sstream>

const BuildInfo& GetBuildInfo() {
    static const BuildInfo info = {IRC_BUILD_VERSION, IRC_BUILD_REVISION, IRC_BUILD_UTC,
        __VERSION__,
#ifdef __linux__
        "epoll"
#else
        "kqueue"
#endif
    };
    return info;
}

std::string VersionDescription() {
    const auto& info = GetBuildInfo();
    std::ostringstream output;
    output << "ft_irc " << info.version << " (" << info.revision << ")\n"
           << "Build UTC: " << info.utc << "\nCompiler: " << info.compiler << "\n";
    return output.str();
}
