#ifndef TABLE_HPP_SRC
#define TABLE_HPP_SRC

#include "Field.hpp"
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

/**
 * @brief Метаданные столбца таблицы.
 */
struct Column {
    std::string name;
    FieldType type;
    size_t index;
    bool is_unique;
};

/**
 * @brief Физическая строка (запись) таблицы.
 */
class Row {
   public:
    Row() noexcept = default;
    explicit Row(const std::vector<std::shared_ptr<Field>>& f) : fields_(f) {}

    [[nodiscard]] Row Clone() const {
        Row copy;
        for (const auto& f : fields_) {
            copy.fields_.push_back(f->Clone());
        }
        return copy;
    }

    [[nodiscard]] auto& Fields() {
        return fields_;
    }

    [[nodiscard]] const auto& Fields() const {
        return fields_;
    }

   private:
    std::vector<std::shared_ptr<Field>> fields_;
};

/**
 * @brief Класс реляционной таблицы БД.
 */
class Table {
public:
    using Iterator = std::vector<Row>::iterator;
    using ConstIterator = std::vector<Row>::const_iterator;

    Table() noexcept = default;
    Table(std::string name, const std::vector<Column>& columns);
    Table(const Table& other);
    Table(Table&& other) noexcept = default;
    ~Table() = default;
    Table& operator=(const Table& other);
    Table& operator=(Table&& other) noexcept = default;

    [[nodiscard]] const std::string& GetName() const noexcept;
    [[nodiscard]] const std::vector<Column>& GetColumns() const noexcept;
    [[nodiscard]] const std::map<std::string, Column>& GetColumnsMap() const noexcept;
    [[nodiscard]] int GetColumnIndex(const std::string& col_name) const;

    void InsertRow(const std::vector<std::string>& raw_values);
    void InsertTypedRow(const Row& row);

    [[nodiscard]] std::vector<Row>& GetRows() noexcept;
    [[nodiscard]] const std::vector<Row>& GetRows() const noexcept;
    [[nodiscard]] size_t GetRowCount() const noexcept;

    void RebuildUniqueKeys();

    void ExportToCSV(const std::string& filepath) const;
    void ImportFromCSV(const std::string& filepath);

    void Serialize(std::ostream& out) const;
    [[nodiscard]] static Table Deserialize(std::istream& in);

    [[nodiscard]] std::string DescribeSchema() const;

    [[nodiscard]] Iterator Begin() noexcept { return rows_.begin(); }
    [[nodiscard]] Iterator End() noexcept { return rows_.end(); }
    [[nodiscard]] ConstIterator Begin() const noexcept { return rows_.begin(); }
    [[nodiscard]] ConstIterator End() const noexcept { return rows_.end(); }
    [[nodiscard]] ConstIterator Cbegin() const noexcept { return rows_.cbegin(); }
    [[nodiscard]] ConstIterator Cend() const noexcept { return rows_.cend(); }

private:
    std::string name_;
    std::vector<Column> columns_order_;
    std::map<std::string, Column> columns_map_;
    std::vector<Row> rows_;
    std::set<std::string> unique_keys_;
};

#endif