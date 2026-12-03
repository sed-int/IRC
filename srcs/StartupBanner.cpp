#include "StartupBanner.hpp"
#include "BuildInfo.hpp"
#include <ostream>

void PrintStartupBanner(std::ostream& output, const RuntimeOptions& options, int boundPort) {
    if (!options.banner) return;
    const auto& info = GetBuildInfo();
    const char* art[] = {
        "##### #####   ##### ####   ### ",
        "#       #       #   #   # #    ",
        "####    #       #   ####  #    ",
        "#       #       #   #  #  #    ",
        "#       #     ##### #   #  ### "
    };
    output << '\n';
    if (options.color) output << "\033[1;36m";
    for (const char* row : art) {
        output << "  ";
        for (const char* pixel = row; *pixel; ++pixel) output << (*pixel == '#' ? "[]" : "  ");
        output << '\n';
    }
    if (options.color) output << "\033[0m";
    output << "\n  FT IRC / Internet Relay Chat\n"
           << "  Version   " << Logging::Escape(info.version) << " (" << Logging::Escape(info.revision) << ")\n"
           << "  Build UTC " << Logging::Escape(info.utc) << '\n'
           << "  Mode      " << (options.developer ? "developer" : "normal") << '\n'
           << "  Listen    0.0.0.0:" << boundPort << " / " << info.poller << '\n'
           << "  Config    " << (options.configLoaded ? Logging::Escape(options.configFile) : "built-in defaults") << '\n'
           << "  Timeouts  register=" << options.connection.registrationTimeoutSeconds
           << "s / idle=" << options.connection.pingIntervalSeconds << "s / pong="
           << options.connection.pongTimeoutSeconds << "s\n"
           << "  Logging   " << Logging::LevelName(options.logging.level) << " / stdout + "
           << Logging::Escape(options.logging.file) << "\n\n";
    output.flush();
}
