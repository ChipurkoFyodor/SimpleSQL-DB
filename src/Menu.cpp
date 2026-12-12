#include "Menu.hpp"
#include "DatabaseEngine.hpp"
#include "Logger.hpp"
#include <algorithm>
#include <iostream>
#include <sstream>

CLIConfig Menu::ParseArgs(int argc, char* argv[]) {
    CLIConfig cfg;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("--file=", 0) == 0) cfg.db_file = arg.substr(7);
        else if (arg.rfind("--execute=", 0) == 0 || arg.rfind("--Execute=", 0) == 0) cfg.execute_query = arg.substr(10);
        else if (arg.rfind("--script=", 0) == 0) cfg.script_file = arg.substr(9);
        else if (arg.rfind("--log-level=", 0) == 0) cfg.log_level = arg.substr(12);
        else if (arg.rfind("--user=", 0) == 0) cfg.username = arg.substr(7);
        else if (arg.rfind("--password=", 0) == 0) cfg.password = arg.substr(11);
    }
    return cfg;
}

int Menu::RunApplication(int argc, char* argv[]) {
    CLIConfig cfg = ParseArgs(argc, argv);
    Logger::Init(cfg.log_level, cfg.log_level == "DEBUG");

    auto& engine = DatabaseEngine::GetInstance();
    if (!engine.Login(cfg.username, cfg.password)) {
        std::cerr << "Authentication failed for user: " << cfg.username << "\n";
        return 1;
    }

    if (!cfg.db_file.empty()) {
        try {
            engine.LoadBinaryDump(cfg.db_file);
            std::cout << "Loaded database file: " << cfg.db_file << "\n";
        } catch (const std::exception& e) {
            std::cerr << "Warning: could not load file '" << cfg.db_file << "': " << e.what() << "\n";
        }
    }

    if (!cfg.execute_query.empty()) {
        try {
            std::cout << engine.ExecuteSQL(cfg.execute_query);
            return 0;
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << "\n";
            return 1;
        }
    }

    if (!cfg.script_file.empty()) {
        try {
            std::cout << engine.ExecuteScript(cfg.script_file);
            return 0;
        } catch (const std::exception& e) {
            std::cerr << "Script error: " << e.what() << "\n";
            return 1;
        }
    }

    ShowMainMenu();
    return 0;
}

void Menu::ShowMainMenu() {
    auto& engine = DatabaseEngine::GetInstance();
    while (true) {
        std::cout << "\n========================================\n"
                  << "      SimpleSQL-DB — Главное меню       \n"
                  << "  Текущий пользователь: " << engine.GetCurrentUser()->GetUsername()
                  << " [" << engine.GetCurrentUser()->GetRole() << "]\n"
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

        if (choice == "1") InteractiveSQLConsole();
        else if (choice == "2") DatabaseManagementMenu();
        else if (choice == "3") UserAdminMenu();
        else if (choice == "4") ImportExportMenu();
        else if (choice == "5") TransactionLogMenu();
        else if (choice == "6") {
            std::cout << "Завершение работы SimpleSQL-DB.\n";
            break;
        } else {
            std::cout << "Неверный выбор. Попробуйте снова.\n";
        }
    }
}

void Menu::InteractiveSQLConsole() {
    auto& engine = DatabaseEngine::GetInstance();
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
            std::cout << engine.ExecuteSQL(line) << "\n";
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::DatabaseManagementMenu() {
    auto& engine = DatabaseEngine::GetInstance();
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
                std::string t_name;
                std::getline(std::cin, t_name);
                std::cout << "Определение столбцов (например: id INT UNIQUE, name TEXT): ";
                std::string cols;
                std::getline(std::cin, cols);
                std::cout << engine.ExecuteSQL("CREATE TABLE " + t_name + " (" + cols + ");") << "\n";
            } else if (ch == "2") {
                std::cout << "Имя таблицы для удаления: ";
                std::string t_name;
                std::getline(std::cin, t_name);
                std::cout << engine.ExecuteSQL("DROP TABLE " + t_name + ";") << "\n";
            } else if (ch == "3") {
                std::cout << "Имя таблицы: ";
                std::string t_name;
                std::getline(std::cin, t_name);
                std::cout << engine.GetTable(t_name).DescribeSchema();
            } else if (ch == "4") {
                auto list = engine.ListTables();
                std::cout << "Таблицы (" << list.size() << "):\n";
                for (const auto& t : list) std::cout << "  * " << t << "\n";
            }
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::UserAdminMenu() {
    auto& engine = DatabaseEngine::GetInstance();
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
                if (engine.Login(u, p)) std::cout << "Успешный вход под " << u << "\n";
                else std::cout << "Неверный логин или пароль.\n";
            } else if (ch == "2") {
                std::string u, p, r;
                std::cout << "Новый логин: "; std::getline(std::cin, u);
                std::cout << "Пароль: "; std::getline(std::cin, p);
                std::cout << "Роль (1 - ADMIN, 0 - READ_ONLY): "; std::getline(std::cin, r);
                engine.AddUser(u, p, r == "1");
                std::cout << "Пользователь добавлен.\n";
            } else if (ch == "3") {
                std::string u, r;
                std::cout << "Логин пользователя: "; std::getline(std::cin, u);
                std::cout << "Новые права (1 - ADMIN, 0 - READ_ONLY): "; std::getline(std::cin, r);
                engine.ChangeUserRole(u, r == "1");
                std::cout << "Права обновлены.\n";
            }
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::ImportExportMenu() {
    auto& engine = DatabaseEngine::GetInstance();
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
                engine.ExportTableCSV(t, f);
                std::cout << "Экспорт выполнен.\n";
            } else if (ch == "2") {
                std::string t, f;
                std::cout << "Имя таблицы: "; std::getline(std::cin, t);
                std::cout << "Путь к CSV-файлу: "; std::getline(std::cin, f);
                engine.ImportTableCSV(t, f);
                std::cout << "Импорт выполнен.\n";
            } else if (ch == "3") {
                std::string f;
                std::cout << "Имя файла дампа (например, dump.bin_db): "; std::getline(std::cin, f);
                engine.SaveBinaryDump(f);
                std::cout << "Бинарный дамп сохранен.\n";
            } else if (ch == "4") {
                std::string f;
                std::cout << "Имя файла дампа: "; std::getline(std::cin, f);
                engine.LoadBinaryDump(f);
                std::cout << "Бинарный дамп загружен.\n";
            }
        } catch (const std::exception& e) {
            std::cout << "[Ошибка]: " << e.what() << "\n";
        }
    }
}

void Menu::TransactionLogMenu() {
    auto& engine = DatabaseEngine::GetInstance();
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
                const auto& hist = engine.GetHistory();
                if (hist.Empty()) {
                    std::cout << "Журнал пуст.\n";
                } else {
                    for (size_t i = 0; i < hist.Size(); ++i) {
                        const auto& rec = hist.Get(i);
                        std::cout << "[" << i + 1 << "] " << rec.timestamp
                                  << " (" << rec.username << ") "
                                  << (rec.is_mutating ? "[WRITE] " : "[READ] ")
                                  << rec.query << "\n";
                    }
                }
            } else if (ch == "2") {
                engine.ClearHistory();
                std::cout << "Журнал очищен.\n";
            } else if (ch == "3") {
                if (engine.UndoLastOperation()) {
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