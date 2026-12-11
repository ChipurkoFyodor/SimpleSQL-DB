#ifndef LOGGER_HPP_SRC
#define LOGGER_HPP_SRC

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>

/**
 * @brief Менеджер журналирования событий на базе spdlog.
 */
class Logger {
public:
    /**
     * @brief Инициализирует логгер с выводом в консоль и файл database.log.
     * @param levelStr Уровень логирования (DEBUG, INFO, WARNING, ERROR).
     * @param logToConsole Включить ли дублирование логов в консоль.
     */
    static void init(const std::string& levelStr = "INFO", bool logToConsole = false) {
        try {
            std::vector<spdlog::sink_ptr> sinks;
            auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("database.log", false);
            sinks.push_back(file_sink);

            if (logToConsole) {
                auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
                sinks.push_back(console_sink);
            }

            auto logger = std::make_shared<spdlog::logger>("db_logger", sinks.begin(), sinks.end());
            spdlog::set_default_logger(logger);
            setLevel(levelStr);
            spdlog::flush_on(spdlog::level::debug);
        } catch (const spdlog::spdlog_ex&) {
            // Игнорируем повторную инициализацию
        }
    }

    /**
     * @brief Устанавливает уровень логирования по строковому коду.
     */
    static void setLevel(std::string levelStr) {
        std::transform(levelStr.begin(), levelStr.end(), levelStr.begin(), ::toupper);
        if (levelStr == "DEBUG") spdlog::set_level(spdlog::level::debug);
        else if (levelStr == "WARNING" || levelStr == "WARN") spdlog::set_level(spdlog::level::warn);
        else if (levelStr == "ERROR") spdlog::set_level(spdlog::level::err);
        else spdlog::set_level(spdlog::level::info);
    }
};

#endif