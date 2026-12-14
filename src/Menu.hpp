#ifndef MENU_HPP_SRC
#define MENU_HPP_SRC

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
    static int RunApplication(int argc, char* argv[]);

private:
    static void ShowMainMenu();
    static void InteractiveSQLConsole();
    static void DatabaseManagementMenu();
    static void UserAdminMenu();
    static void ImportExportMenu();
    static void TransactionLogMenu();
};

#endif