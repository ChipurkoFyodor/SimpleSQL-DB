#include "Logger.hpp"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <vector>

bool Logger::IsValidLevel(std::string level_str) {
    std::ranges::transform(level_str.begin(), level_str.end(), level_str.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        return level_str == "DEBUG" || level_str == "INFO" ||
               level_str == "WARNING" || level_str == "WARN" || level_str == "ERROR";
}

void Logger::Init(const std::string& level_str, bool log_to_console) {
    if (spdlog::get("db_logger") != nullptr) {
        return;
    }
    Reconfigure(level_str, log_to_console);
}

void Logger::Reconfigure(const std::string& level_str, bool log_to_console) {
    if (!IsValidLevel(level_str)) {
        throw std::invalid_argument("Invalid log level: " + level_str);
    }
    spdlog::drop("db_logger");

    std::vector<spdlog::sink_ptr> sinks;
    auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("database.log", false);
    sinks.push_back(file_sink);

    if (log_to_console) {
        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        sinks.push_back(console_sink);
    }

    auto logger = std::make_shared<spdlog::logger>("db_logger", sinks.begin(), sinks.end());
    logger->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");
    spdlog::set_default_logger(logger);
    SetLevel(level_str);
    spdlog::flush_on(spdlog::level::info);
}

void Logger::SetLevel(std::string level_str) {
    std::ranges::transform(level_str.begin(), level_str.end(), level_str.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    if (level_str == "DEBUG") {
        spdlog::set_level(spdlog::level::debug);
    } else if (level_str == "WARNING" || level_str == "WARN") {
        spdlog::set_level(spdlog::level::warn);
    } else if (level_str == "ERROR") {
        spdlog::set_level(spdlog::level::err);
    } else if (level_str == "INFO") {
        spdlog::set_level(spdlog::level::info);
    } else {
        throw std::invalid_argument("Invalid log level: " + level_str);
    }
}