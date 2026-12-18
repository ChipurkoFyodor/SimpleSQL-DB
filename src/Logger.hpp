#ifndef LOGGER_HPP_SRC
#define LOGGER_HPP_SRC

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

/**
 * @brief Менеджер журналирования событий на базе spdlog.
 */
class Logger {
public:
    /**
     * @brief Проверяет корректность строкового названия уровня логирования.
     * @param level_str Строка уровня (DEBUG, INFO, WARNING, WARN, ERROR).
     * @return true, если уровень поддерживается.
     */
    [[nodiscard]] static bool IsValidLevel(std::string level_str) {
        std::ranges::transform(level_str.begin(), level_str.end(), level_str.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        return level_str == "DEBUG" || level_str == "INFO" ||
               level_str == "WARNING" || level_str == "WARN" || level_str == "ERROR";
    }

    /**
     * @brief Инициализирует логгер с выводом в файл database.log и опционально в консоль.
     * @details Повторный вызов без принудительной перенастройки не перезаписывает уже созданный логгер.
     * @param level_str Уровень логирования (DEBUG, INFO, WARNING, ERROR).
     * @param log_to_console Включить ли дублирование логов в консоль.
     */
    static void Init(const std::string& level_str = "INFO", bool log_to_console = false) {
        if (spdlog::get("db_logger") != nullptr) {
            return;
        }
        Reconfigure(level_str, log_to_console);
    }

    /**
     * @brief Принудительно пересоздаёт логгер с новыми параметрами уровня и вывода.
     * @param level_str Уровень логирования (DEBUG, INFO, WARNING, ERROR).
     * @param log_to_console Включить ли вывод логов в консоль.
     */
    static void Reconfigure(const std::string& level_str = "INFO", bool log_to_console = false) {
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

    /**
     * @brief Устанавливает уровень логирования по строковому коду.
     * @throws std::invalid_argument Если передан неизвестный уровень.
     */
    static void SetLevel(std::string level_str) {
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
};

#endif