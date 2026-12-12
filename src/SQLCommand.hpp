#ifndef SQLCOMMAND_HPP_SRC
#define SQLCOMMAND_HPP_SRC

#include "Table.hpp"
#include <string>
#include <vector>
#include <memory>
#include <set>
#include <utility>

class DatabaseEngine;

/**
 * @brief Базовый абстрактный класс SQL-команды (паттерн Command).
 */
class SQLCommand {
public:
    virtual ~SQLCommand() = default;

    /**
     * @brief Выполняет команду над ядром базы данных.
     * @param engine Ссылка на ядро БД.
     * @return Текстовый результат выполнения команды.
     */
    virtual std::string execute(DatabaseEngine& engine) = 0;

    /**
     * @brief Показывает, требует ли команда прав на запись (модификацию).
     */
    virtual bool isMutating() const = 0;
};

/**
 * @brief Базовый класс для команд определения схемы данных (DDL).
 */
class DDLCommand : public SQLCommand {
public:
    bool isMutating() const override { return true; }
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
    std::string tableName_;
    std::vector<Column> columns_;
public:
    CreateTableCommand(const std::string& tableName, const std::vector<Column>& columns);
    std::string execute(DatabaseEngine& engine) override;
};

/**
 * @brief Команда DROP TABLE.
 */
class DropTableCommand : public DDLCommand {
private:
    std::string tableName_;
public:
    explicit DropTableCommand(const std::string& tableName);
    std::string execute(DatabaseEngine& engine) override;
};

/**
 * @brief Команда INSERT INTO.
 */
class InsertCommand : public DMLCommand {
private:
    std::string tableName_;
    std::vector<std::string> values_;
public:
    InsertCommand(const std::string& tableName, const std::vector<std::string>& values);
    std::string execute(DatabaseEngine& engine) override;
    bool isMutating() const override { return true; }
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
    std::string tableName_;
    std::vector<std::string> selectedColumns_;
    std::vector<AggregateSpec> aggregates_;
    std::string whereClause_;
    std::string orderByColumn_;
    bool orderAscending_;
public:
    SelectCommand(const std::string& tableName,
                  const std::vector<std::string>& selectedColumns,
                  const std::vector<AggregateSpec>& aggregates,
                  const std::string& whereClause,
                  const std::string& orderByColumn,
                  bool orderAscending = true);
    std::string execute(DatabaseEngine& engine) override;
    bool isMutating() const override { return false; }
};

/**
 * @brief Команда UPDATE ... SET ... WHERE ...
 */
class UpdateCommand : public DMLCommand {
private:
    std::string tableName_;
    std::vector<std::pair<std::string, std::string>> assignments_;
    std::string whereClause_;
public:
    UpdateCommand(const std::string& tableName,
                  const std::vector<std::pair<std::string, std::string>>& assignments,
                  const std::string& whereClause);
    std::string execute(DatabaseEngine& engine) override;
    bool isMutating() const override { return true; }
};

/**
 * @brief Команда DELETE FROM ... WHERE ...
 */
class DeleteCommand : public DMLCommand {
private:
    std::string tableName_;
    std::string whereClause_;
public:
    DeleteCommand(const std::string& tableName, const std::string& whereClause);
    std::string execute(DatabaseEngine& engine) override;
    bool isMutating() const override { return true; }
};

/**
 * @brief Парсер SQL-запросов в объекты команд.
 */
class SQLParser {
private:
    static const std::set<std::string> reservedKeywords_;
public:
    static std::unique_ptr<SQLCommand> parse(const std::string& sql);
    static const std::set<std::string>& getReservedKeywords();
};

#endif