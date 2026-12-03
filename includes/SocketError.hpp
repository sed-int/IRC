#pragma once

#include <string>
#include <system_error>

// Capture errno at the call site, before formatting can change it.
class SocketError : public std::system_error {
public:
    SocketError(int code, const char* operation, int fd)
        : std::system_error(code, std::generic_category(),
                            std::string(operation) + " (fd=" + std::to_string(fd) + ")"),
          operation_(operation), fd_(fd) {}
    const std::string& operation() const noexcept { return operation_; }
    int fd() const noexcept { return fd_; }
private:
    std::string operation_;
    int fd_;
};
