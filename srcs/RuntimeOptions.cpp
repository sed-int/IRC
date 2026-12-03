#include "RuntimeOptions.hpp"
#include <charconv>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <unistd.h>

namespace {
std::size_t number(std::string_view input, const char* option, std::size_t min, std::size_t max) {
    std::size_t value = 0;
    auto result = std::from_chars(input.data(), input.data() + input.size(), value);
    if (result.ec != std::errc() || result.ptr != input.data() + input.size() || value < min || value > max)
        throw std::invalid_argument(std::string("Invalid ") + option);
    return value;
}
Logging::Level level(const std::string& input) {
    for (auto candidate : {Logging::Level::Trace, Logging::Level::Debug, Logging::Level::Info,
                           Logging::Level::Warn, Logging::Level::Error, Logging::Level::Critical})
        if (input == Logging::LevelName(candidate)) return candidate;
    throw std::invalid_argument("Invalid --log-level");
}
bool needsValue(const std::string& arg) {
    return arg == "--ping-interval" || arg == "--pong-timeout" || arg == "--max-pass-failures"
        || arg == "--ip-max-pass-failures" || arg == "--pass-failure-window" || arg == "--ip-ban-time"
        || arg == "--config" || arg == "--registration-timeout" || arg == "--log-level"
        || arg == "--log-file" || arg == "--log-max-size" || arg == "--log-backups";
}
}

RuntimeOptions ParseRuntimeOptions(int argc, char* argv[]) {
    RuntimeOptions options;
    bool requiredConfig = false;
    bool positionals = false;
    // Select the file before applying CLI overrides, but never interpret a password as a flag.
    for (int i = 1; i < argc; ++i) {
        const std::string arg(argv[i]);
        if (arg == "--help" || arg == "-h") options.action = RuntimeOptions::Action::Help;
        else if (arg == "--version") options.action = RuntimeOptions::Action::Version;
        else if (needsValue(arg)) {
            if (++i >= argc || std::string_view(argv[i]).substr(0, 2) == "--")
                throw std::invalid_argument("Missing option value");
            if (arg == "--config") { options.configFile = argv[i]; requiredConfig = true; }
        } else if (!positionals && !arg.empty() && arg[0] != '-') {
            ++i;
            positionals = true;
        }
    }
    if (options.action != RuntimeOptions::Action::Run) return options;
    if (const char* file = std::getenv("IRC_LOG_FILE"))
        if (*file) options.logging.file = file;
    options.configLoaded = LoadConfigFile(options.configFile, requiredConfig, options);
    bool hasPositionals = false;
    bool explicitLevel = options.explicitLogLevel;
    for (int i = 1; i < argc; ++i) {
        const std::string arg(argv[i]);
        auto value = [&]() -> std::string {
            if (++i >= argc || std::string_view(argv[i]).substr(0, 2) == "--")
                throw std::invalid_argument("Missing option value");
            return argv[i];
        };
        if (arg == "--help" || arg == "-h") options.action = RuntimeOptions::Action::Help;
        else if (arg == "--version") options.action = RuntimeOptions::Action::Version;
        else if (arg == "--dev") options.developer = true;
        else if (arg == "--no-banner") options.banner = false;
        else if (arg == "--no-color") options.color = false;
        else if (arg == "--config") { value(); }
        else if (arg == "--registration-timeout")
            options.connection.registrationTimeoutSeconds = number(value(), "--registration-timeout", 1, 86400);
        else if (arg == "--ping-interval") options.connection.pingIntervalSeconds = number(value(), "--ping-interval", 1, 86400);
        else if (arg == "--pong-timeout") options.connection.pongTimeoutSeconds = number(value(), "--pong-timeout", 1, 86400);
        else if (arg == "--max-pass-failures") options.connection.maxPassFailures = number(value(), "--max-pass-failures", 1, 1000);
        else if (arg == "--ip-max-pass-failures") options.connection.ipMaxPassFailures = number(value(), "--ip-max-pass-failures", 1, 1000);
        else if (arg == "--pass-failure-window") options.connection.passFailureWindowSeconds = number(value(), "--pass-failure-window", 1, 86400);
        else if (arg == "--ip-ban-time") options.connection.ipBanSeconds = number(value(), "--ip-ban-time", 1, 86400);
        else if (arg == "--log-level") { options.logging.level = level(value()); explicitLevel = true; }
        else if (arg == "--log-file") {
            options.logging.file = value();
            if (options.logging.file.empty()) throw std::invalid_argument("Empty --log-file");
        } else if (arg == "--log-max-size")
            options.logging.maxFileBytes = number(value(), "--log-max-size", 1, std::numeric_limits<std::size_t>::max());
        else if (arg == "--log-backups") options.logging.backups = number(value(), "--log-backups", 1, 100);
        else if (!hasPositionals && !arg.empty() && arg[0] != '-') {
            options.port = static_cast<int>(number(arg, "port number", 0, 65535));
            if (++i >= argc) throw std::invalid_argument("Missing server password");
            options.password = argv[i];
            hasPositionals = true;
        } else throw std::invalid_argument("Unknown option or unexpected argument");
    }
    if (options.action == RuntimeOptions::Action::Run && !hasPositionals)
        throw std::invalid_argument("Port and password are required");
    if (options.developer && !explicitLevel) options.logging.level = Logging::Level::Debug;
    options.color = options.color && isatty(STDOUT_FILENO) && std::getenv("NO_COLOR") == nullptr;
    options.logging.color = options.color;
    return options;
}

const char* RuntimeUsage() {
    return "Usage: ircserv [options] <port> <password> [options]\n"
           "  --help, -h             Show help and exit\n"
           "  --version              Show version and build information\n"
           "  --config PATH          TOML file (default: optional ./ircserv.toml)\n"
           "  --registration-timeout SECONDS  Registration deadline (default: 120)\n"
           "  --ping-interval SECONDS Idle interval before PING (default: 120)\n"
           "  --pong-timeout SECONDS  Wait for matching PONG (default: 60)\n"
           "  --max-pass-failures N   Failed passwords per connection (default: 3)\n"
           "  --ip-max-pass-failures N Failed passwords per IP/window (default: 10)\n"
           "  --pass-failure-window SECONDS IP failure window (default: 60)\n"
           "  --ip-ban-time SECONDS   Block new connections from an IP (default: 300)\n"
           "  --dev                  Developer mode (default debug logging)\n"
           "  --log-level LEVEL      trace|debug|info|warn|error|critical\n"
           "  --log-file PATH        Default: IRC_LOG_FILE or logs/ircserv.log\n"
           "  --log-max-size BYTES   Rotate at this size (default: 10485760)\n"
           "  --log-backups COUNT    Keep 1..100 backups (default: 4)\n"
           "  --no-banner            Hide startup artwork and summary\n"
           "  --no-color             Disable ANSI colors (also honors NO_COLOR)\n";
}
