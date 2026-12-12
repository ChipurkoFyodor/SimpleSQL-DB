#include "Menu.hpp"
#include "DatabaseEngine.hpp"
#include "Logger.hpp"
#include <iostream>
#include <sstream>
#include <algorithm>

CLIConfig Menu::parseArgs(int argc, char* argv[]) {
    CLIConfig cfg;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("--file=", 0) == 0) cfg.dbFile = arg.substr(7);
        else if (arg.rfind("--execute=", 0) == 0) cfg.executeQuery = arg.substr(10);
        else if (arg.rfind("--script=", 0) == 0) cfg.scriptFile = arg.substr(9);
        else if (arg.rfind("--log-level=", 0) == 0) cfg.logLevel = arg.substr(12);
        else if (arg.rfind("--user=", 0) == 0) cfg.username = arg.substr(7);
        else if (arg.rfind("--password=", 0) == 0) cfg.password = arg.substr(11);
    }
    return cfg;
}

int Menu::runApplication(int argc, char* argv[]) {
    CLIConfig cfg = parseArgs(argc, argv);
    Logger::init(cfg.logLevel, cfg.logLevel == "DEBUG");

    auto& engine = DatabaseEngine::getInstance();
    if (!engine.login(cfg.username, cfg.password)) {
        std::cerr << "Authentication failed for user: " << cfg.username << "\n";
        return 1;
    }

    if (!cfg.dbFile.empty()) {
        try {
            engine.loadBinaryDump(cfg.dbFile);
            std::cout << "Loaded database file: " << cfg.dbFile << "\n";
        } catch (const std::exception& e) {
            std::cerr << "Warning: could not load file '" << cfg.dbFile << "': " << e.what() << "\n";
        }
    }

    if (!cfg.executeQuery.empty()) {
        try {
            std::cout << engine.executeSQL(cfg.executeQuery);
            return 0;
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << "\n";
            return 1;
        }
    }

    if (!cfg.scriptFile.empty()) {
        try {
            std::cout << engine.executeScript(cfg.scriptFile);
            return 0;
        } catch (const std::exception& e) {
            std::cerr << "Script error: " << e.what() << "\n";
            return 1;
        }
    }

    showMainMenu();
    return 0;
}

void Menu::showMainMenu() {
    auto& engine = DatabaseEngine::getInstance();
    while (true) {
        std::cout << "\n========================================\n"
                  << "      SimpleSQL-DB — Главное меню       \n"
                  << "  Текущий пользователь: " << engine.getCurrentUser()->getUsername()
                  << " [" << engine.getCurrentUser()->getRole() << "]\n"
                  << "========================================\n"
                  << "1. Интерактивная SQL-консоль\n"
                  << "2. Управление базами данных и таблицами\n"
                  << "3. Администрирование пользователей и прав\n"
                  << "4. Импорт / Экспорт данных\n"
                  << "5. Журнал операций (история)\n"
                  << "6. Выход\n"
                  << "Выберите пункт: ";

        std::string choice;
        if (!std::getline(std::cin, choice)) break;

        if (choice == "1") interactiveSQLConsole();
        else if (choice == "2") databaseManagementMenu();
        else if (choice == "3") userAdminMenu();
        else if (choice == "4") importExportMenu();
        else if (choice == "5") transactionLogMenu();
        else if (choice == "6") {
            std::cout << "Завершение работы SimpleSQL-DB.\n";
            break;
        } else {
            std::cout << "Неверный выбор. Попробуйте снова.\n";
        }
    }
}

void Menu::interactiveSQLConsole() {
    auto& engine = DatabaseEngine::getInstance();
    std::cout << "\n--- Интерактивная SQL-консоль (введите EXIT для возврата) ---\n";
    std::string line;
    while (true) {
        std::cout << "SQL> ";
        if (!std::getline(std::cin, line)) break;
        std::string check = line;
        std::transform(check.begin(), check.end(), check.begin(), ::toupper);
        if (check == "EXIT" || check == "BACK" || check == "QUIT") break;
        if (line.empty()) continue;

        try {
            std::cout << engine.executeSQL(line) << "\n";
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::databaseManagementMenu() {
    auto& engine = DatabaseEngine::getInstance();
    while (true) {
        std::cout << "\n--- Управление БД и таблицами ---\n"
                  << "1. Создать таблицу\n"
                  << "2. Удалить таблицу\n"
                  << "3. Показать схему таблицы\n"
                  << "4. Список всех таблиц\n"
                  << "5. Назад\n"
                  << "Выбор: ";
        std::string ch;
        if (!std::getline(std::cin, ch) || ch == "5") break;

        try {
            if (ch == "1") {
                std::cout << "Имя таблицы: ";
                std::string tName;
                std::getline(std::cin, tName);
                std::cout << "Определение столбцов (например: id INT UNIQUE, name TEXT): ";
                std::string cols;
                std::getline(std::cin, cols);
                std::cout << engine.executeSQL("CREATE TABLE " + tName + " (" + cols + ");") << "\n";
            } else if (ch == "2") {
                std::cout << "Имя таблицы для удаления: ";
                std::string tName;
                std::getline(std::cin, tName);
                std::cout << engine.executeSQL("DROP TABLE " + tName + ";") << "\n";
            } else if (ch == "3") {
                std::cout << "Имя таблицы: ";
                std::string tName;
                std::getline(std::cin, tName);
                std::cout << engine.getTable(tName).describeSchema();
            } else if (ch == "4") {
                auto list = engine.listTables();
                std::cout << "Таблицы (" << list.size() << "):\n";
                for (const auto& t : list) std::cout << "  * " << t << "\n";
            }
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::userAdminMenu() {
    auto& engine = DatabaseEngine::getInstance();
    while (true) {
        std::cout << "\n--- Администрирование пользователей ---\n"
                  << "1. Сменить пользователя\n"
                  << "2. Добавить пользователя\n"
                  << "3. Изменить права\n"
                  << "4. Назад\n"
                  << "Выбор: ";
        std::string ch;
        if (!std::getline(std::cin, ch) || ch == "4") break;

        try {
            if (ch == "1") {
                std::string u, p;
                std::cout << "Логин: "; std::getline(std::cin, u);
                std::cout << "Пароль: "; std::getline(std::cin, p);
                if (engine.login(u, p)) std::cout << "Успешный вход под " << u << "\n";
                else std::cout << "Неверный логин или пароль.\n";
            } else if (ch == "2") {
                std::string u, p, r;
                std::cout << "Новый логин: "; std::getline(std::cin, u);
                std::cout << "Пароль: "; std::getline(std::cin, p);
                std::cout << "Роль (1 - ADMIN, 0 - READ_ONLY): "; std::getline(std::cin, r);
                engine.addUser(u, p, r == "1");
                std::cout << "Пользователь добавлен.\n";
            } else if (ch == "3") {
                std::string u, r;
                std::cout << "Логин пользователя: "; std::getline(std::cin, u);
                std::cout << "Новые права (1 - ADMIN, 0 - READ_ONLY): "; std::getline(std::cin, r);
                engine.changeUserRole(u, r == "1");
                std::cout << "Права обновлены.\n";
            }
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::importExportMenu() {
    auto& engine = DatabaseEngine::getInstance();
    while (true) {
        std::cout << "\n--- Импорт / Экспорт данных ---\n"
                  << "1. Экспорт в CSV\n"
                  << "2. Импорт из CSV\n"
                  << "3. Сохранить бинарный дамп (.bin_db)\n"
                  << "4. Загрузить бинарный дамп (.bin_db)\n"
                  << "5. Назад\n"
                  << "Выбор: ";
        std::string ch;
        if (!std::getline(std::cin, ch) || ch == "5") break;

        try {
            if (ch == "1") {
                std::string t, f;
                std::cout << "Имя таблицы: "; std::getline(std::cin, t);
                std::cout << "Путь к CSV-файлу: "; std::getline(std::cin, f);
                engine.exportTableCSV(t, f);
                std::cout << "Экспорт выполнен.\n";
            } else if (ch == "2") {
                std::string t, f;
                std::cout << "Имя таблицы: "; std::getline(std::cin, t);
                std::cout << "Путь к CSV-файлу: "; std::getline(std::cin, f);
                engine.importTableCSV(t, f);
                std::cout << "Импорт выполнен.\n";
            } else if (ch == "3") {
                std::string f;
                std::cout << "Имя файла дампа (например, dump.bin_db): "; std::getline(std::cin, f);
                engine.saveBinaryDump(f);
                std::cout << "Бинарный дамп сохранен.\n";
            } else if (ch == "4") {
                std::string f;
                std::cout << "Имя файла дампа: "; std::getline(std::cin, f);
                engine.loadBinaryDump(f);
                std::cout << "Бинарный дамп загружен.\n";
            }
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::transactionLogMenu() {
    auto& engine = DatabaseEngine::getInstance();
    while (true) {
        std::cout << "\n--- Журнал операций (история) ---\n"
                  << "1. Показать историю запросов\n"
                  << "2. Очистить журнал\n"
                  << "3. Откатить последнюю операцию (Undo)\n"
                  << "4. Назад\n"
                  << "Выбор: ";
        std::string ch;
        if (!std::getline(std::cin, ch) || ch == "4") break;

        try {
            if (ch == "1") {
                const auto& hist = engine.getHistory();
                if (hist.isEmpty()) {
                    std::cout << "Журнал пуст.\n";
                } else {
                    for (size_t i = 0; i < hist.size(); ++i) {
                        const auto& rec = hist.get(i);
                        std::cout << "[" << i + 1 << "] " << rec.timestamp
                                  << " (" << rec.username << ") "
                                  << (rec.isMutating ? "[WRITE] " : "[READ] ")
                                  << rec.query << "\n";
                    }
                }
            } else if (ch == "2") {
                engine.clearHistory();
                std::cout << "Журнал очищен.\n";
            } else if (ch == "3") {
                if (engine.undoLastOperation()) {
                    std::cout << "Последняя модифицирующая операция успешно отменена (Undo).\n";
                } else {
                    std::cout << "Нет операций для отката.\n";
                }
            }
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}