#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#include "RuntimeOptions.hpp"
#include "Logger.hpp"
#include "StartupBanner.hpp"

namespace {
RuntimeOptions parse(std::initializer_list<const char*> args) {
    std::vector<std::string> values(args.begin(), args.end());
    std::vector<char*> argv;
    for (std::string& value : values) argv.push_back(value.data());
    return ParseRuntimeOptions(static_cast<int>(argv.size()), argv.data());
}
void rejects(std::initializer_list<const char*> args) {
    bool failed = false;
    try { parse(args); } catch (const std::invalid_argument&) { failed = true; }
    assert(failed);
}
std::string read(const std::filesystem::path& path) {
    std::ifstream input(path);
    return std::string(std::istreambuf_iterator<char>(input), {});
}
}

int main(int argc, char** argv) {
    assert(argc == 2);
    std::filesystem::current_path(argv[1]);
    setenv("IRC_LOG_FILE", "environment.log", 1);
    assert(parse({"ircserv", "6667", "secret"}).logging.file == "environment.log");
    assert(parse({"ircserv", "6667", "secret", "--log-file", "override.log"}).logging.file == "override.log");
    unsetenv("IRC_LOG_FILE");
    auto options = parse({"ircserv", "6667", "--secret", "--dev", "--no-color"});
    assert(options.port == 6667 && options.password == "--secret");
    assert(options.developer && !options.color && options.logging.level == Logging::Level::Debug);
    options = parse({"ircserv", "--log-level", "error", "--dev", "6667", "secret"});
    assert(options.logging.level == Logging::Level::Error);
    assert(parse({"ircserv", "--version"}).action == RuntimeOptions::Action::Version);
    assert(parse({"ircserv", "--help"}).action == RuntimeOptions::Action::Help);
    rejects({"ircserv", "--log-level", "verbose", "6667", "secret"});
    rejects({"ircserv", "--log-file"});
    rejects({"ircserv", "--log-max-size", "0", "6667", "secret"});
    rejects({"ircserv", "--log-max-size", "9999999999999999999999999", "6667", "secret"});
    rejects({"ircserv", "--log-backups", "101", "6667", "secret"});
    rejects({"ircserv", "65536", "secret"});
    rejects({"ircserv", "6667junk", "secret"});
    rejects({"ircserv", "6667", "secret", "--unknown"});
    assert(Logging::Escape("line\n\x1b\"\\") == "line\\x0a\\x1b\\\"\\\\");
    assert(Logging::Escape("\xff\xc2\x85\xe2\x80\xa8") == "\\xff\\xc2\\x85\\xe2\\x80\\xa8");
    assert(Logging::Escape(std::string(1000, 'x')).size() < 300);
    options = parse({"ircserv", "6667", "private-password", "--no-color"});
    std::ostringstream banner;
    PrintStartupBanner(banner, options, 6667);
    assert(banner.str().find("FT IRC") != std::string::npos);
    assert(banner.str().find("Build UTC") != std::string::npos);
    assert(banner.str().find("private-password") == std::string::npos);
    assert(banner.str().find('\x1b') == std::string::npos);
    const auto dir = std::filesystem::path(argv[1]);
    Logging::Config config;
    config.file = (dir / "events.log").string();
    config.color = false;
    Logging::Initialize(config);
    Logging::Write(Logging::Level::Debug, "hidden_debug");
    Logging::Write(Logging::Level::Info, "visible_info", {{"value", "line\n{payload}"}});
    Logging::Shutdown();
    auto content = read(config.file);
    assert(content.find("visible_info") != std::string::npos);
    assert(content.find("hidden_debug") == std::string::npos);
    assert(content.find("line\\x0a{payload}") != std::string::npos);
    config.file = (dir / "rotation.log").string();
    config.maxFileBytes = 256;
    config.backups = 2;
    Logging::Initialize(config);
    for (int i = 0; i < 20; ++i)
        Logging::Write(Logging::Level::Info, "rotation", {{"n", std::to_string(i)}});
    Logging::Shutdown();
    assert(std::filesystem::exists(dir / "rotation.1.log"));
    assert(std::filesystem::exists(dir / "rotation.2.log"));
    assert(!std::filesystem::exists(dir / "rotation.3.log"));
    config.file = dir.string();
    bool failed = false;
    try { Logging::Initialize(config); } catch (const std::exception&) { failed = true; }
    assert(failed);
    std::cout << "runtime options, banner and logging tests passed\n";
}
