#ifndef DATABASE_ENGINE_HPP_SRC
#define DATABASE_ENGINE_HPP_SRC

#include "MyList.hpp"
#include "Table.hpp"
#include "User.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief Запись в транзакционном журнале (истории операций).
 */
struct TransactionRecord {
    std::string timestamp;
    std::string username;
    std::string query;
    bool is_mutating = false;
    std::map<std::string, Table> snapshot_before;
};

[[nodiscard]] inline bool operator==(
    const TransactionRecord& lhs, const TransactionRecord& rhs) noexcept {
    return lhs.timestamp == rhs.timestamp && lhs.query == rhs.query && lhs.username == rhs.username;
}

/**
 * @brief Единственный экземпляр ядра СУБД (Паттерн Singleton).
 */
class DatabaseEngine {
   private:
    std::map<std::string, Table> tables_;
    std::map<std::string, std::shared_ptr<User>> users_;
    std::shared_ptr<User> current_user_;
    MyList<TransactionRecord> history_;

    DatabaseEngine();

   public:
    DatabaseEngine(const DatabaseEngine&) = delete;
    DatabaseEngine& operator=(const DatabaseEngine&) = delete;
    DatabaseEngine(DatabaseEngine&&) = default;
    DatabaseEngine& operator=(DatabaseEngine&&) = default;
    ~DatabaseEngine() = default;

    /**
     * @brief Возвращает единственный экземпляр DatabaseEngine.
     */
    [[nodiscard]] static DatabaseEngine& GetInstance();

    /**
     * @brief Сбрасывает состояние БД к начальному (удобно для модульных тестов).
     */
    void Reset();

    // --- Управление пользователями и правами ---
    [[nodiscard]] bool Login(const std::string& username, const std::string& password);
    void AddUser(const std::string& username, const std::string& password, bool is_admin);
    void ChangeUserRole(const std::string& username, bool make_admin);
    [[nodiscard]] std::shared_ptr<User> GetCurrentUser() const noexcept;
    [[nodiscard]] std::vector<std::shared_ptr<User>> GetAllUsers() const;

    // --- Выполнение SQL и скриптов ---
    std::string ExecuteSQL(const std::string& sql);
    std::string ExecuteScript(const std::string& filepath);

    // --- Управление таблицами ---
    void CreateTable(const std::string& name, const std::vector<Column>& columns);
    void DropTable(const std::string& name);
    [[nodiscard]] Table& GetTable(const std::string& name);
    [[nodiscard]] const Table& GetTable(const std::string& name) const;
    [[nodiscard]] std::vector<std::string> ListTables() const;

    // --- Импорт / Экспорт и Бинарная сериализация ---
    void SaveBinaryDump(const std::string& filepath) const;
    void LoadBinaryDump(const std::string& filepath);
    void ExportTableCSV(const std::string& table_name, const std::string& filepath) const;
    void ImportTableCSV(const std::string& table_name, const std::string& filepath);

    // --- Журнал операций и Undo (через MyList) ---
    [[nodiscard]] const MyList<TransactionRecord>& GetHistory() const noexcept;
    void ClearHistory();
    bool UndoLastOperation();
};

#endif