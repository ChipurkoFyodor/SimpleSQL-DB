#ifndef NEMU_HPP_SRC
#define NEMU_HPP_SRC

#include <string>

/**
 * @brief Конфигурация запуска из аргументов командной строки.
 */
struct CLIConfig {
    std::string dbFile;
    std::string executeQuery;
    std::string scriptFile;
    std::string logLevel = "INFO";
    std::string username = "admin";
    std::string password = "1234";
};

/**
 * @brief Класс пользовательского интерфейса (двухуровневое консольное меню и CLI).
 */
class Menu {
public:
    static CLIConfig parseArgs(int argc, char* argv[]);
    static int runApplication(int argc, char* argv[]);

private:
    static void showMainMenu();
    static void interactiveSQLConsole();
    static void databaseManagementMenu();
    static void userAdminMenu();
    static void importExportMenu();
    static void transactionLogMenu();
};

#endif