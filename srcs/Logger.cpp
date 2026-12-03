#include "Logger.hpp"
#include <cstdio>
#include <memory>
#include <sstream>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

namespace {
std::shared_ptr<spdlog::logger> logger;
spdlog::level::level_enum severity(Logging::Level level) {
    return static_cast<spdlog::level::level_enum>(level);
}
}

const char* Logging::LevelName(Level level) {
    static const char* names[] = {"trace", "debug", "info", "warn", "error", "critical"};
    return names[static_cast<unsigned>(level)];
}

std::string Logging::Escape(const std::string& value) {
    static const char hex[] = "0123456789abcdef";
    std::string escaped;
    const std::size_t limit = 256;
    for (unsigned char byte : value) {
        if (escaped.size() >= limit) { escaped += "..."; break; }
        if (byte < 32 || byte >= 127) {
            escaped += "\\x";
            escaped += hex[byte >> 4];
            escaped += hex[byte & 15];
        } else {
            if (byte == '"' || byte == '\\') escaped += '\\';
            escaped += static_cast<char>(byte);
        }
    }
    return escaped;
}

void Logging::Initialize(const Config& config) {
    auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>(
        config.color ? spdlog::color_mode::always : spdlog::color_mode::never);
    auto file = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
        config.file, config.maxFileBytes, config.backups);
    const std::string pattern = "%Y-%m-%dT%H:%M:%S.%eZ [%l] pid=%P %v";
    console->set_formatter(std::make_unique<spdlog::pattern_formatter>(
        "%Y-%m-%dT%H:%M:%S.%eZ [%^%l%$] pid=%P %v", spdlog::pattern_time_type::utc));
    file->set_formatter(std::make_unique<spdlog::pattern_formatter>(pattern, spdlog::pattern_time_type::utc));
    auto instance = std::make_shared<spdlog::logger>("irc", spdlog::sinks_init_list{console, file});
    instance->set_level(severity(config.level));
    instance->flush_on(spdlog::level::info);
    logger = std::move(instance);
}

void Logging::Write(Level level, const std::string& event, std::initializer_list<Field> fields) noexcept {
    if (!logger || !logger->should_log(severity(level))) return;
    try {
        std::ostringstream message;
        message << "event=\"" << Escape(event) << '"';
        for (const auto& field : fields)
            message << ' ' << Escape(field.first) << "=\"" << Escape(field.second) << '"';
        logger->log(severity(level), "{}", message.str());
    } catch (...) {
        std::fputs("ircserv: failed to construct a log record\n", stderr);
    }
}

void Logging::Shutdown() noexcept {
    if (!logger) return;
    try { logger->flush(); } catch (...) { std::fputs("ircserv: failed to flush logs\n", stderr); }
    logger.reset();
}
