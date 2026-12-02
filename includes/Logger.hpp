#pragma once
#include <cstddef>
#include <initializer_list>
#include <string>
#include <utility>

namespace Logging {
enum class Level { Trace, Debug, Info, Warn, Error, Critical };
struct Config {
    Level level = Level::Info;
    std::string file = "logs/ircserv.log";
    std::size_t maxFileBytes = 10 * 1024 * 1024;
    std::size_t backups = 4;
    bool color = false;
};
using Field = std::pair<std::string, std::string>;
const char* LevelName(Level level);
std::string Escape(const std::string& value);
void Initialize(const Config& config);
void Write(Level level, const std::string& event,
           std::initializer_list<Field> fields = {}) noexcept;
void Shutdown() noexcept;
}
