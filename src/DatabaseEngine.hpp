#ifndef DATABASE_ENGINE_HPP_SRC
#define DATABASE_ENGINE_HPP_SRC

#include "Table.hpp"
#include "User.hpp"
#include "MyList.hpp"
#include <map>
#include <string>
#include <memory>
#include <vector>

/**
 * @brief Запись в транзакционном журнале (истории операций).
 */
struct TransactionRecord {
    std::string timestamp;
    std::string username;
    std::string query;
    bool isMutating;
    std::map<std::string, Table> snapshotBefore;

    bool operator==(const TransactionRecord& other) const {
        return timestamp == other.timestamp && query == other.query && username == other.username;
    }
};

/**
 * @brief Единственный экземпляр ядра СУБД (Паттерн Singleton).
 */
class DatabaseEngine {
private:
    std::map<std::string, Table> tables_;
    std::map<std::string, std::shared_ptr<User>> users_;
    std::shared_ptr<User> currentUser_;
    MyList<TransactionRecord> history_;

    DatabaseEngine();

public:
    DatabaseEngine(const DatabaseEngine&) = delete;
    DatabaseEngine& operator=(const DatabaseEngine&) = delete;

    /**
     * @brief Возвращает единственный экземпляр DatabaseEngine.
     */
    static DatabaseEngine& getInstance();

    /**
     * @brief Сбрасывает состояние БД к начальному (удобно для модульных тестов).
     */
    void reset();

    // --- Управление пользователями и правами ---
    bool login(const std::string& username, const std::string& password);
    void addUser(const std::string& username, const std::string& password, bool isAdmin);
    void changeUserRole(const std::string& username, bool makeAdmin);
    std::shared_ptr<User> getCurrentUser() const;
    std::vector<std::shared_ptr<User>> getAllUsers() const;

    // --- Выполнение SQL и скриптов ---
    std::string executeSQL(const std::string& sql);
    std::string executeScript(const std::string& filepath);

    // --- Управление таблицами ---
    void createTable(const std::string& name, const std::vector<Column>& columns);
    void dropTable(const std::string& name);
    Table& getTable(const std::string& name);
    const Table& getTable(const std::string& name) const;
    std::vector<std::string> listTables() const;

    // --- Импорт / Экспорт и Бинарная сериализация ---
    void saveBinaryDump(const std::string& filepath) const;
    void loadBinaryDump(const std::string& filepath);
    void exportTableCSV(const std::string& tableName, const std::string& filepath) const;
    void importTableCSV(const std::string& tableName, const std::string& filepath);

    // --- Журнал операций и Undo (через MyList) ---
    const MyList<TransactionRecord>& getHistory() const;
    void clearHistory();
    bool undoLastOperation();
};

#endif