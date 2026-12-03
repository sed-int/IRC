#include "RuntimeOptions.hpp"
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
RuntimeOptions parse(std::initializer_list<const char*> args) {
    std::vector<std::string> strings(args.begin(), args.end());
    std::vector<char*> argv;
    for (auto& value : strings) argv.push_back(value.data());
    return ParseRuntimeOptions(static_cast<int>(argv.size()), argv.data());
}
void write(const std::string& text) { std::ofstream("ircserv.toml") << text; }
void reject(const std::string& text) {
    write(text);
    bool caught = false;
    try { parse({"ircserv", "6667", "secret"}); }
    catch (const std::exception& error) {
        caught = true;
        assert(std::string(error.what()).find("private-marker") == std::string::npos);
    }
    assert(caught);
}
}

int main(int argc, char** argv) {
    assert(argc == 2);
    std::filesystem::current_path(argv[1]);
    unsetenv("IRC_LOG_FILE");
    auto options = parse({"ircserv", "6667", "--password"});
    assert(options.password == "--password");
    assert(options.connection.registrationTimeoutSeconds == 120);
    assert(options.connection.pingIntervalSeconds == 120 && options.connection.pongTimeoutSeconds == 60);
    assert(options.connection.maxPassFailures == 3 && options.connection.ipMaxPassFailures == 10);
    options = parse({"ircserv", "6667", "secret", "--ping-interval", "2", "--pong-timeout", "3",
                     "--max-pass-failures", "4", "--ip-max-pass-failures", "12",
                     "--pass-failure-window", "30", "--ip-ban-time", "90"});
    assert(options.connection.pingIntervalSeconds == 2 && options.connection.pongTimeoutSeconds == 3);
    assert(options.connection.maxPassFailures == 4 && options.connection.ipMaxPassFailures == 12);
    assert(options.connection.passFailureWindowSeconds == 30 && options.connection.ipBanSeconds == 90);
    write("[connection]\nregistration_timeout = 75\n[logging]\nlevel = 'warn'\nfile = 'custom.log'\nmax_file_bytes = 1024\nbackups = 2\n[runtime]\ndeveloper = true\nbanner = false\ncolor = false\n");
    options = parse({"ircserv", "6667", "secret"});
    assert(options.connection.registrationTimeoutSeconds == 75);
    assert(options.logging.file == "custom.log" && options.logging.backups == 2);
    assert(options.logging.maxFileBytes == 1024 && options.logging.level == Logging::Level::Warn);
    assert(options.developer && !options.banner && !options.color);
    options = parse({"ircserv", "--registration-timeout", "150", "6667", "secret", "--log-level", "debug"});
    assert(options.connection.registrationTimeoutSeconds == 150 && options.logging.level == Logging::Level::Debug);
    for (const char* value : {"0", "-1", "86401", "1.5", "true", "'private-marker'"})
        reject(std::string("[connection]\nregistration_timeout = ") + value + "\n");
    reject("[connection]\nregistration_timout = 100\n");
    reject("[unknown]\nfoo = 1\n");
    reject("[connection]\nmax_pass_failures = 1001\n");
    reject("[logging]\nlevel = 'private-marker'\n");
    reject("[runtime]\ndeveloper = 'private-marker'\n");
    reject("private-marker == broken\n");
    assert(parse({"ircserv", "--help"}).action == RuntimeOptions::Action::Help);
    assert(parse({"ircserv", "--version"}).action == RuntimeOptions::Action::Version);
    std::filesystem::remove("ircserv.toml");
    bool caught = false;
    try { parse({"ircserv", "--config", "missing.toml", "6667", "secret"}); }
    catch (const std::exception&) { caught = true; }
    assert(caught);
    std::filesystem::create_directory("ircserv.toml");
    caught = false;
    try { parse({"ircserv", "6667", "secret"}); }
    catch (const std::exception&) { caught = true; }
    assert(caught);
    std::filesystem::remove("ircserv.toml");
    for (const char* value : {"0", "-1", "86401", "1.5", "99999999999999999999"}) {
        caught = false;
        try { parse({"ircserv", "6667", "secret", "--registration-timeout", value}); }
        catch (const std::exception&) { caught = true; }
        assert(caught);
    }
    write("[connection]\nregistration_timeout = 42\n");
    std::filesystem::rename("ircserv.toml", "explicit.toml");
    options = parse({"ircserv", "6667", "secret", "--config", "explicit.toml"});
    assert(options.connection.registrationTimeoutSeconds == 42);
    std::cout << "configuration defaults, TOML and CLI precedence tests passed\n";
}
