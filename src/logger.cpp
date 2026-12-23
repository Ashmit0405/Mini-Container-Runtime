
#include "minirun/logger.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>

namespace minirun {

namespace {

const char* level_name(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::DEBUG:
            return "DEBUG";

        case LogLevel::INFO:
            return "INFO";

        case LogLevel::WARN:
            return "WARN";

        case LogLevel::ERROR:
            return "ERROR";
    }

    return "UNKNOWN";
}

}  // namespace

Logger::Logger(LogLevel minimum_level)
    : minimum_level_(minimum_level) {}

void Logger::set_level(LogLevel level) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    minimum_level_ = level;
}

void Logger::debug(std::string_view message) {
    log(LogLevel::DEBUG, message);
}

void Logger::info(std::string_view message) {
    log(LogLevel::INFO, message);
}

void Logger::warn(std::string_view message) {
    log(LogLevel::WARN, message);
}

void Logger::error(std::string_view message) {
    log(LogLevel::ERROR, message);
}

void Logger::log(LogLevel level, std::string_view message) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (static_cast<int>(level) <
        static_cast<int>(minimum_level_)) {
        return;
    }

    const auto now = std::chrono::system_clock::now();
    const std::time_t timestamp =
        std::chrono::system_clock::to_time_t(now);

    std::tm local_time{};

    if (localtime_r(&timestamp, &local_time) == nullptr) {
        std::cerr << "[UNKNOWN] [" << level_name(level)
                  << "] " << message << '\n';
        return;
    }

    std::cerr
        << '['
        << std::put_time(&local_time, "%Y-%m-%d %H:%M:%S")
        << "] ["
        << level_name(level)
        << "] "
        << message
        << '\n';
}

}  // namespace minirun
