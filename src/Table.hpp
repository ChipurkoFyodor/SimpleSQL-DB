#ifndef TABLE_HPP_SRC
#define TABLE_HPP_SRC

#include "Field.hpp"
#include <vector>
#include <map>
#include <set>
#include <string>
#include <memory>
#include <iostream>

/**
 * @brief Метаданные столбца таблицы.
 */
struct Column {
    std::string name;
    FieldType type;
    size_t index;
    bool isUnique;
};

/**
 * @brief Физическая строка (запись) таблицы.
 */
struct Row {
    std::vector<std::shared_ptr<Field>> fields;

    Row() = default;
    explicit Row(const std::vector<std::shared_ptr<Field>>& f) : fields(f) {}

    Row clone() const {
        Row copy;
        for (const auto& f : fields) {
            copy.fields.push_back(f->clone());
        }
        return copy;
    }
};

/**
 * @brief Класс реляционной таблицы БД.
 */
class Table {
public:
    using iterator = std::vector<Row>::iterator;
    using const_iterator = std::vector<Row>::const_iterator;

    Table() = default;
    Table(const std::string& name, const std::vector<Column>& columns);
    Table(const Table& other);
    Table& operator=(const Table& other);

    const std::string& getName() const;
    const std::vector<Column>& getColumns() const;
    const std::map<std::string, Column>& getColumnsMap() const;
    int getColumnIndex(const std::string& colName) const;

    void insertRow(const std::vector<std::string>& rawValues);
    void insertTypedRow(const Row& row);

    std::vector<Row>& getRows();
    const std::vector<Row>& getRows() const;
    size_t getRowCount() const;

    void rebuildUniqueKeys();

    void exportToCSV(const std::string& filepath) const;
    void importFromCSV(const std::string& filepath);

    void serialize(std::ostream& out) const;
    static Table deserialize(std::istream& in);

    std::string describeSchema() const;

    iterator begin() { return rows_.begin(); }
    iterator end() { return rows_.end(); }
    const_iterator begin() const { return rows_.begin(); }
    const_iterator end() const { return rows_.end(); }
    const_iterator cbegin() const { return rows_.cbegin(); }
    const_iterator cend() const { return rows_.cend(); }

private:
    std::string name_;
    std::vector<Column> columnsOrder_;
    std::map<std::string, Column> columnsMap_;
    std::vector<Row> rows_;
    std::set<std::string> uniqueKeys_;

};

#endif