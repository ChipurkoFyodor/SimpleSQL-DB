#ifndef SQLCOMMAND_HPP_SRC
#define SQLCOMMAND_HPP_SRC

#include "Table.hpp"
#include "Database.hpp"
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

/**
 * @brief Базовый абстрактный класс SQL-команды (паттерн Command).
 */
class SQLCommand {
public:
    SQLCommand() noexcept = default;
    SQLCommand(const SQLCommand&) noexcept = default;
    SQLCommand(SQLCommand&&) noexcept = default;
    SQLCommand& operator=(const SQLCommand&) = default;
    SQLCommand& operator=(SQLCommand&&) = default;
    virtual ~SQLCommand() noexcept = default;

    /**
     * @brief Выполняет команду над ядром базы данных.
     * @param db Ссылка на БД.
     * @return Текстовый результат выполнения команды.
     */
    virtual std::string Execute(Database& db, const std::string& username) = 0;

    /**
     * @brief Показывает, требует ли команда прав на запись (модификацию).
     */
    [[nodiscard]] virtual bool IsMutating() const noexcept = 0;
};

/**
 * @brief Базовый класс для команд определения схемы данных (DDL).
 */
class DDLCommand : public SQLCommand {
public:
    [[nodiscard]] bool IsMutating() const noexcept override { return true; }
};

/**
 * @brief Базовый класс для команд манипуляции данными (DML).
 */
class DMLCommand : public SQLCommand {};

/**
 * @brief Команда CREATE TABLE.
 */
class CreateTableCommand : public DDLCommand {
private:
    std::string table_name_;
    std::vector<Column> columns_;

public:
    CreateTableCommand(std::string table_name, const std::vector<Column>& columns);
    std::string Execute(Database& db, const std::string& username) override;
};

/**
 * @brief Команда DROP TABLE.
 */
class DropTableCommand : public DDLCommand {
private:
    std::string table_name_;

public:
    explicit DropTableCommand(std::string table_name);
    std::string Execute(Database& db, const std::string& username) override;
};

/**
 * @brief Команда INSERT INTO.
 */
class InsertCommand : public DMLCommand {
private:
    std::string table_name_;
    std::vector<std::string> values_;

public:
    InsertCommand(std::string table_name, const std::vector<std::string>& values);
    std::string Execute(Database& db, const std::string& username) override;
    [[nodiscard]] bool IsMutating() const noexcept override { return true; }
};

/**
 * @brief Описание агрегатной функции в SELECT.
 */
struct AggregateSpec {
    std::string func; // COUNT, SUM, AVG, MIN, MAX
    std::string column;
};

/**
 * @brief Команда SELECT ... WHERE ... ORDER BY ... с поддержкой агрегатных функций.
 */
class SelectCommand : public DMLCommand {
private:
    std::string table_name_;
    std::vector<std::string> selected_columns_;
    std::vector<AggregateSpec> aggregates_;
    std::string where_clause_;
    std::string order_by_column_;
    bool order_ascending_;

public:
    SelectCommand(std::string table_name,
                  const std::vector<std::string>& selected_columns,
                  const std::vector<AggregateSpec>& aggregates,
                  std::string where_clause,
                  std::string order_by_column,
                  bool order_ascending = true);
    std::string Execute(Database& db, const std::string& username) override;
    [[nodiscard]] bool IsMutating() const noexcept override { return false; }
};

/**
 * @brief Команда UPDATE ... SET ... WHERE ...
 */
class UpdateCommand : public DMLCommand {
private:
    std::string table_name_;
    std::vector<std::pair<std::string, std::string>> assignments_;
    std::string where_clause_;

public:
    UpdateCommand(std::string table_name,
                  const std::vector<std::pair<std::string, std::string>>& assignments,
                  std::string where_clause);
    std::string Execute(Database& db, const std::string& username) override;
    [[nodiscard]] bool IsMutating() const noexcept override { return true; }
};

/**
 * @brief Команда DELETE FROM ... WHERE ...
 */
class DeleteCommand : public DMLCommand {
private:
    std::string table_name_;
    std::string where_clause_;

public:
    DeleteCommand(std::string table_name, std::string where_clause);
    std::string Execute(Database& db, const std::string& username) override;
    [[nodiscard]] bool IsMutating() const noexcept override { return true; }
};

/**
 * @brief Парсер SQL-запросов в объекты команд.
 */
class SQLParser {
private:
    static const std::set<std::string> kReservedKeywords;

public:
    [[nodiscard]] static std::unique_ptr<SQLCommand> Parse(const std::string& raw_sql);
    [[nodiscard]] static const std::set<std::string>& GetReservedKeywords() noexcept;
};

#endif