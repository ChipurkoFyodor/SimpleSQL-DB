#ifndef DATABASE_HPP_SRC
#define DATABASE_HPP_SRC

#include "MyList.hpp"
#include "Table.hpp"

#include <string>
#include <unordered_map>
#include <vector>

enum class Role : uint8_t {kAdmin, kReader, kNone};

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

class Database {
   private:
    std::map<std::string, Table> tables_;
    MyList<TransactionRecord> history_;
    std::unordered_map<std::string, Role> users_;
    bool CheckAccessToRead(const std::string& name) const;
    bool CheckAccessToModify(const std::string& name) const;

   public:
    Database() = default;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) = default;
    Database& operator=(Database&&) = default;
    ~Database() = default;

    // --- Управление таблицами ---
    void CreateTable(const std::string& name, const std::vector<Column>& columns, const std::string& username);
    void DropTable(const std::string& name, const std::string& username);
    [[nodiscard]] Table& GetTable(const std::string& name, const std::string& username);
    [[nodiscard]] const Table& GetTable(const std::string& name, const std::string& username) const;
    [[nodiscard]] std::vector<std::string> ListTables(const std::string& username) const;
    [[nodiscard]] std::map<std::string, Table>& GetTables(const std::string& username);

    // --- Импорт / Экспорт и Бинарная сериализация ---
    void SaveBinaryDump(const std::string& filepath, const std::string& username) const;
    void LoadBinaryDump(const std::string& filepath, const std::string& username);
    void ExportTableCSV(const std::string& table_name, const std::string& filepath, const std::string& username) const;
    void ImportTableCSV(const std::string& table_name, const std::string& filepath, const std::string& username);

    // --- Журнал операций и Undo (через MyList) ---
    [[nodiscard]] MyList<TransactionRecord>& GetHistory(const std::string& username);
    void ClearHistory(const std::string& username);
    bool UndoLastOperation(const std::string& username);

    // --- Выполнение SQL и скриптов ---
    std::string ExecuteSQL(const std::string& sql, const std::string& username);
    std::string ExecuteScript(const std::string& filepath, const std::string& username);
};

#endif