#ifndef MENU_HPP_SRC
#define MENU_HPP_SRC

#include "Database.hpp"
#include "DatabaseEngine.hpp"
#include <stdexcept>
#include <string>

/**
 * @brief Конфигурация запуска из аргументов командной строки.
 */
struct CLIConfig {
    std::string db_file;
    std::string execute_query;
    std::string script_file;
    std::string log_level = "INFO";
    std::string username = "admin";
    std::string password = "1234";
    bool log_console = false;
    bool show_help = false;
};

/**
 * @brief Класс пользовательского интерфейса (двухуровневое консольное меню и CLI).
 */
class Menu {
public:
    explicit Menu(DatabaseEngine* engine, Database* db) : engine_(engine), db_(db) {
        if (engine_ == nullptr) {
            throw std::invalid_argument("Engine cannot be null");
        }
        if (db_ == nullptr) {
            throw std::invalid_argument("Database cannot be null");
        }
    }

    /**
     * @brief Разбирает и валидирует аргументы командной строки.
     * @throws std::invalid_argument При неизвестном флаге или некорректном значении аргумента.
     */
    [[nodiscard]] static CLIConfig ParseArgs(int argc, char* argv[]);

    /**
     * @brief Печатает справку по использованию аргументов командной строки.
     */
    static void PrintHelp();

    /**
     * @brief Точка входа пользовательского интерфейса и CLI-режимов.
     */
    int RunApplication(int argc, char* argv[]);

private:
    void ShowMainMenu();
    void InteractiveSQLConsole();
    void DatabaseManagementMenu();
    void UserAdminMenu();
    void ImportExportMenu();
    void TransactionLogMenu();

    DatabaseEngine* engine_ = nullptr;
    Database* db_ = nullptr;
};

#endif