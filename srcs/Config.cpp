#include "Config.hpp"
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <toml.hpp>

namespace {
std::invalid_argument invalid(const char* name) {
    return std::invalid_argument(std::string("Invalid configuration setting: ") + name);
}
std::size_t integer(const toml::node& node, const char* name, std::size_t min, std::size_t max) {
    const auto* value = node.as_integer();
    if (!value || value->get() < 0 || static_cast<uint64_t>(value->get()) < min
        || static_cast<uint64_t>(value->get()) > max) throw invalid(name);
    return static_cast<std::size_t>(value->get());
}
bool boolean(const toml::node& node, const char* name) {
    const auto* value = node.as_boolean();
    if (!value) throw invalid(name);
    return value->get();
}
std::string string(const toml::node& node, const char* name) {
    const auto* value = node.as_string();
    if (!value || value->get().empty() || value->get().find('\0') != std::string::npos) throw invalid(name);
    return value->get();
}
void connection(const toml::table& table, ConnectionConfig& config) {
    for (const auto& [key, node] : table) {
        if (key == "registration_timeout")
            config.registrationTimeoutSeconds = integer(node, "connection.registration_timeout", 1, 86400);
        else if (key == "ping_interval") config.pingIntervalSeconds = integer(node, "connection.ping_interval", 1, 86400);
        else if (key == "pong_timeout") config.pongTimeoutSeconds = integer(node, "connection.pong_timeout", 1, 86400);
        else if (key == "max_pass_failures") config.maxPassFailures = integer(node, "connection.max_pass_failures", 1, 1000);
        else if (key == "ip_max_pass_failures") config.ipMaxPassFailures = integer(node, "connection.ip_max_pass_failures", 1, 1000);
        else if (key == "pass_failure_window") config.passFailureWindowSeconds = integer(node, "connection.pass_failure_window", 1, 86400);
        else if (key == "ip_ban_time") config.ipBanSeconds = integer(node, "connection.ip_ban_time", 1, 86400);
        else throw std::invalid_argument("Unknown connection setting");
    }
}
void logging(const toml::table& table, AppConfig& config) {
    for (const auto& [key, node] : table) {
        if (key == "file") config.logging.file = string(node, "logging.file");
        else if (key == "max_file_bytes")
            config.logging.maxFileBytes = integer(node, "logging.max_file_bytes", 1, std::numeric_limits<std::size_t>::max());
        else if (key == "backups") config.logging.backups = integer(node, "logging.backups", 1, 100);
        else if (key == "level") {
            const auto value = string(node, "logging.level");
            bool found = false;
            for (auto candidate : {Logging::Level::Trace, Logging::Level::Debug, Logging::Level::Info,
                                  Logging::Level::Warn, Logging::Level::Error, Logging::Level::Critical}) {
                if (value == Logging::LevelName(candidate)) {
                    config.logging.level = candidate;
                    found = true;
                }
            }
            if (!found) throw invalid("logging.level");
            config.explicitLogLevel = true;
        } else throw std::invalid_argument("Unknown logging setting");
    }
}
void runtime(const toml::table& table, AppConfig& config) {
    for (const auto& [key, node] : table) {
        if (key == "developer") config.developer = boolean(node, "runtime.developer");
        else if (key == "banner") config.banner = boolean(node, "runtime.banner");
        else if (key == "color") config.color = boolean(node, "runtime.color");
        else throw std::invalid_argument("Unknown runtime setting");
    }
}
}

bool LoadConfigFile(const std::string& path, bool required, AppConfig& config) {
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error && error != std::errc::no_such_file_or_directory)
        throw std::runtime_error("Cannot access configuration file");
    if (status.type() == std::filesystem::file_type::not_found) {
        if (required) throw std::runtime_error("Configuration file not found");
        return false;
    }
    if (!std::filesystem::is_regular_file(path, error) || error)
        throw std::runtime_error("Configuration path must be a readable regular file");
    toml::table table;
    try { table = toml::parse_file(path); }
    catch (const toml::parse_error& failure) {
        throw std::runtime_error("Cannot parse configuration file (line "
            + std::to_string(failure.source().begin.line) + ")");
    }
    for (const auto& [key, node] : table) {
        if (!node.is_table()) throw std::invalid_argument("Configuration sections must be tables");
        if (key == "connection") connection(*node.as_table(), config.connection);
        else if (key == "logging") logging(*node.as_table(), config);
        else if (key == "runtime") runtime(*node.as_table(), config);
        else throw std::invalid_argument("Unknown configuration section");
    }
    return true;
}
