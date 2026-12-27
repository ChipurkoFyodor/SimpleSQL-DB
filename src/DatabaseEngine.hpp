#ifndef DATABASE_ENGINE_HPP_SRC
#define DATABASE_ENGINE_HPP_SRC

#include "MyList.hpp"
#include "Database.hpp"
#include "Table.hpp"
#include "User.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

class DatabaseEngine {
   private:
    std::map<std::string, std::shared_ptr<User>> users_;
    std::shared_ptr<User> current_user_;
    
   public:
    DatabaseEngine();
    DatabaseEngine(const DatabaseEngine&) = delete;
    DatabaseEngine& operator=(const DatabaseEngine&) = delete;
    DatabaseEngine(DatabaseEngine&&) = default;
    DatabaseEngine& operator=(DatabaseEngine&&) = default;
    ~DatabaseEngine() = default;

    // --- Управление пользователями и правами ---
    [[nodiscard]] bool Login(const std::string& username, const std::string& password);
    void AddUser(const std::string& username, const std::string& password, bool is_admin);
    void ChangeUserRole(const std::string& username, bool make_admin);
    [[nodiscard]] std::shared_ptr<User> GetCurrentUser() const noexcept;
    [[nodiscard]] std::vector<std::shared_ptr<User>> GetAllUsers() const;

    // --- Выполнение SQL и скриптов ---
    std::string ExecuteSQL(Database& db, const std::string& sql);
    std::string ExecuteScript(Database& db, const std::string& filepath);

    // --- Управление таблицами ---
    void CreateTable(Database& db, const std::string& name, const std::vector<Column>& columns);
    void DropTable(Database& db, const std::string& name);
    [[nodiscard]] Table& GetTable(Database& db, const std::string& name);
    [[nodiscard]] const Table& GetTable(const Database& db, const std::string& name) const;
    [[nodiscard]] std::vector<std::string> ListTables(const Database& db) const;

    // --- Импорт / Экспорт и Бинарная сериализация ---
    void SaveBinaryDump(const Database& db, const std::string& filepath) const;
    void LoadBinaryDump(Database& db, const std::string& filepath);
    void ExportTableCSV(const Database& db, const std::string& table_name, const std::string& filepath) const;
    void ImportTableCSV(Database& db, const std::string& table_name, const std::string& filepath);

    // --- Журнал операций и Undo (через MyList) ---
    [[nodiscard]] const MyList<TransactionRecord>& GetHistory(Database& db) const noexcept;
    void ClearHistory(Database& db);
    bool UndoLastOperation(Database& db);
};

#endif