
#pragma once

#include <mutex>
#include <string_view>

namespace minirun {

enum class LogLevel {
    DEBUG,
    INFO,
    WARN,
    ERROR
};

class Logger {
public:
    explicit Logger(LogLevel minimum_level = LogLevel::INFO);

    void set_level(LogLevel level) noexcept;

    void debug(std::string_view message);
    void info(std::string_view message);
    void warn(std::string_view message);
    void error(std::string_view message);

private:
    void log(LogLevel level, std::string_view message);

    LogLevel minimum_level_;
    std::mutex mutex_;
};

}  // namespace minirun
