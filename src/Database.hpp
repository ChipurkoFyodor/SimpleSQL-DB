#ifndef DATABASE_HPP_SRC
#define DATABASE_HPP_SRC

#include "MyList.hpp"
#include "Table.hpp"

#include <string>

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

   public:
    Database() = default;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) = default;
    Database& operator=(Database&&) = default;
    ~Database() = default;

    // --- Управление таблицами ---
    void CreateTable(const std::string& name, const std::vector<Column>& columns);
    void DropTable(const std::string& name);
    [[nodiscard]] Table& GetTable(const std::string& name);
    [[nodiscard]] const Table& GetTable(const std::string& name) const;
    [[nodiscard]] std::vector<std::string> ListTables() const;
    [[nodiscard]] std::map<std::string, Table>& GetTables();

    // --- Импорт / Экспорт и Бинарная сериализация ---
    void SaveBinaryDump(const std::string& filepath) const;
    void LoadBinaryDump(const std::string& filepath);
    void ExportTableCSV(const std::string& table_name, const std::string& filepath) const;
    void ImportTableCSV(const std::string& table_name, const std::string& filepath);

    // --- Журнал операций и Undo (через MyList) ---
    [[nodiscard]] MyList<TransactionRecord>& GetHistory() noexcept;
    void ClearHistory();
    bool UndoLastOperation();
};

#endif