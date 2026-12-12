#ifndef LOGGER_HPP_SRC
#define LOGGER_HPP_SRC

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief Менеджер журналирования событий на базе spdlog.
 */
class Logger {
public:
    /**
     * @brief Инициализирует логгер с выводом в консоль и файл database.log.
     * @param level_str Уровень логирования (DEBUG, INFO, WARNING, ERROR).
     * @param log_to_console Включить ли дублирование логов в консоль.
     */
    static void Init(const std::string& level_str = "INFO", bool log_to_console = false) {
        try {
            std::vector<spdlog::sink_ptr> sinks;
            auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("database.log", false);
            sinks.push_back(file_sink);

            if (log_to_console) {
                auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
                sinks.push_back(console_sink);
            }

            auto logger = std::make_shared<spdlog::logger>("db_logger", sinks.begin(), sinks.end());
            spdlog::set_default_logger(logger);
            SetLevel(level_str);
            spdlog::flush_on(spdlog::level::debug);
        } catch (const spdlog::spdlog_ex&) {
            // Игнорируем повторную инициализацию
        }
    }

    /**
     * @brief Устанавливает уровень логирования по строковому коду.
     */
    static void SetLevel(std::string level_str) {
        std::transform(level_str.begin(), level_str.end(), level_str.begin(), ::toupper);
        if (level_str == "DEBUG") spdlog::set_level(spdlog::level::debug);
        else if (level_str == "WARNING" || level_str == "WARN") spdlog::set_level(spdlog::level::warn);
        else if (level_str == "ERROR") spdlog::set_level(spdlog::level::err);
        else spdlog::set_level(spdlog::level::info);
    }
};

#endif