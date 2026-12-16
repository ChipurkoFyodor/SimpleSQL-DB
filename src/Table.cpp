#include "Table.hpp"

#include "BinaryIO.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
void CheckRowUnique(
    const Row& row, const std::vector<Column>& cols, const std::set<std::string>& unique_keys) {
    for (size_t i = 0; i < cols.size(); ++i) {
        if (cols[i].is_unique) {
            const std::string key = cols[i].name + "\x1F" + row.Fields()[i]->ToString();
            if (unique_keys.contains(key)) {
                throw std::runtime_error(
                    "UNIQUE constraint failed: " + cols[i].name + " = " +
                    row.Fields()[i]->ToString());
            }
        }
    }
}

/**
 * @brief вставка уникальных полей strong exception guarantee
 */
void InsertRowUnique(
    const Row& row, const std::vector<Column>& cols, std::set<std::string>& unique_keys) {
    std::vector<std::set<std::string>::iterator> hist;
    hist.reserve(std::ranges::count_if(cols.begin(), cols.end(), [](const Column& c) {
        return c.is_unique;
    }));
    for (size_t i = 0; i < cols.size(); ++i) {
        if (cols[i].is_unique) {
            const std::string unique_tag = cols[i].name + "\x1F" + row.Fields()[i]->ToString();
            try {
                hist.push_back(unique_keys.insert(unique_tag).first);
            } catch (...) {
                while (!hist.empty()) {
                    unique_keys.erase(hist.back());
                    hist.pop_back();
                }
                throw;
            }
        }
    }
}

/**
 * @brief Проверяет, совпадают ли соответствующие типы полей строки и типы столбцов
 * @return 0 -- если не совпадают
           1 -- если совпадают
           2 -- если количество записей в строке не совпадает количеством столбцов
 */
uint8_t CheckTypes(const Row& row, const std::vector<Column>& cols) {
    if (row.Fields().size() == cols.size()) {
        for (size_t i = 0; i < cols.size(); ++i) {
            if (cols[i].type != row.Fields()[i]->GetType()) {
                return 0;
            }
        }
        return 1;
    }
    return 2;
}
}  // namespace

Table::Table(std::string name, const std::vector<Column>& columns)
    : name_(std::move(name)), columns_order_(columns) {
    for (size_t i = 0; i < columns_order_.size(); ++i) {
        columns_order_[i].index = i;
        std::string key = columns_order_[i].name;
        std::ranges::transform(
            key.begin(), key.end(), key.begin(), [](unsigned char c) { return std::toupper(c); });
        columns_map_[key] = columns_order_[i];
    }
    RebuildUniqueKeys();
}

Table::Table(const Table& other)
    : name_(other.name_)
    , columns_order_(other.columns_order_)
    , columns_map_(other.columns_map_)
    , unique_keys_(other.unique_keys_) {
    for (const auto& r : other.rows_) {
        rows_.push_back(r.Clone());
    }
}

Table& Table::operator=(const Table& other) {
    if (this != &other) {
        name_ = other.name_;
        columns_order_ = other.columns_order_;
        columns_map_ = other.columns_map_;
        unique_keys_ = other.unique_keys_;
        rows_.clear();
        for (const auto& r : other.rows_) {
            rows_.push_back(r.Clone());
        }
    }
    return *this;
}

const std::string& Table::GetName() const noexcept {
    return name_;
}

const std::vector<Column>& Table::GetColumns() const noexcept {
    return columns_order_;
}

const std::map<std::string, Column>& Table::GetColumnsMap() const noexcept {
    return columns_map_;
}

int Table::GetColumnIndex(const std::string& col_name) const {
    std::string key = col_name;
    std::ranges::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    const auto it = columns_map_.find(key);
    if (it == columns_map_.end()) {
        return -1;
    }
    return static_cast<int>(it->second.index);
}

void Table::InsertRow(const std::vector<std::string>& raw_values) {
    if (raw_values.size() != columns_order_.size()) {
        throw std::invalid_argument("Column count mismatch in INSERT");
    }
    Row new_row;
    for (size_t i = 0; i < columns_order_.size(); ++i) {
        const auto& col = columns_order_[i];
        const std::string& val = raw_values[i];
        if (col.type == FieldType::INTEGER) {
            int parsed = 0;
            try {
                size_t pos = 0;
                parsed = std::stoi(val, &pos);
                if (pos != val.size()) {
                    throw std::invalid_argument("Invalid integer");
                }
            } catch (...) {
                throw std::invalid_argument(
                    "Type error: expected INT for column " + col.name + ", got '" + val + "'");
            }
            new_row.Fields().push_back(std::make_shared<IntegerField>(parsed));
        } else if (col.type == FieldType::STRING) {
            new_row.Fields().push_back(std::make_shared<StringField>(val));
        } else if (col.type == FieldType::BLOB) {
            new_row.Fields().push_back(std::make_shared<BlobField>(val));
        }
    }
    InsertTypedRow(new_row);
}

void Table::InsertTypedRow(const Row& row) {
    switch (CheckTypes(row, columns_order_)) {
        case 0:
            throw std::invalid_argument("Row fields' types and columns' types differ");
        case 1:
            CheckRowUnique(row, columns_order_, unique_keys_);
            rows_.push_back(row.Clone());
            try {
                InsertRowUnique(row, columns_order_, unique_keys_);
            } catch (...) {
                rows_.pop_back();
                throw;
            }
            break;
        case 2:
            throw std::invalid_argument("Column count mismatch in INSERT");
        default:
            throw std::runtime_error("Unknown result");
    }
}

std::vector<Row>& Table::GetRows() noexcept {
    return rows_;
}

const std::vector<Row>& Table::GetRows() const noexcept {
    return rows_;
}

size_t Table::GetRowCount() const noexcept {
    return rows_.size();
}

void Table::RebuildUniqueKeys() {
    unique_keys_.clear();
    for (const auto& row : rows_) {
        for (size_t i = 0; i < columns_order_.size(); ++i) {
            if (columns_order_[i].is_unique) {
                unique_keys_.insert(columns_order_[i].name + "\x1F" + row.Fields()[i]->ToString());
            }
        }
    }
}

void Table::ExportToCSV(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) {
        throw std::runtime_error("Cannot open file for CSV export: " + filepath);
    }

    for (size_t i = 0; i < columns_order_.size(); ++i) {
        out << columns_order_[i].name << "\x1F" << Field::TypeToString(columns_order_[i].type)
            << "\x1F" << (columns_order_[i].is_unique ? "1" : "0");
        if (i + 1 < columns_order_.size()) {
            out << ",";
        }
    }
    out << "\n";

    for (const auto& it : rows_) {
        for (size_t i = 0; i < it.Fields().size(); ++i) {
            out << it.Fields()[i]->ToString();
            if (i + 1 < it.Fields().size()) {
                out << ",";
            }
        }
        out << "\n";
    }
}

void Table::ImportFromCSV(const std::string& filepath) {
    std::ifstream in(filepath);
    if (!in.is_open()) {
        throw std::runtime_error("Cannot open file for CSV import: " + filepath);
    }

    std::string header_line;
    if (!std::getline(in, header_line)) {
        return;
    }

    if (columns_order_.empty()) {
        std::stringstream ss(header_line);
        std::string col_def;
        size_t idx = 0;
        while (std::getline(ss, col_def, ',')) {
            const auto first_sep = col_def.find('\x1F');
            const auto last_sep = col_def.rfind('\x1F');

            std::string col_name = col_def;
            std::string col_type = "TEXT";
            bool col_unique = false;

            if (first_sep != std::string::npos) {
                col_name = col_def.substr(0, first_sep);
                if (first_sep == last_sep) {
                    col_type = col_def.substr(first_sep + 1);
                } else {
                    col_type = col_def.substr(first_sep + 1, last_sep - first_sep - 1);
                    col_unique = (col_def.substr(last_sep + 1) == "1");
                }
            }
            auto c = Column(col_name, Field::StringToType(col_type), idx++, col_unique);
            columns_order_.push_back(c);
            std::string key = col_name;
            std::ranges::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
                return std::toupper(c);
            });
            columns_map_[key] = c;
        }
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        std::stringstream ss(line);
        std::string cell;
        std::vector<std::string> values;
        while (std::getline(ss, cell, ',')) {
            values.push_back(cell);
        }
        if (!values.empty()) {
            InsertRow(values);
        }
    }
}

void Table::Serialize(std::ostream& out) const {
    Write(out, name_);
    Write<uint64_t>(out, columns_order_.size());
    for (const auto& col : columns_order_) {
        Write(out, col.name);
        Write<uint8_t>(out, static_cast<uint8_t>(col.type));
        const uint8_t u = col.is_unique ? 1 : 0;
        Write<uint8_t>(out, u);
    }

    Write<uint64_t>(out, rows_.size());
    for (const auto& row : rows_) {
        for (const auto& field : row.Fields()) {
            field->Serialize(out);
        }
    }
}

Table Table::Deserialize(std::istream& in) {
    std::string t_name;
    Read(in, &t_name);

    uint64_t col_count = 0;
    Read<uint64_t>(in, &col_count);
    std::vector<Column> cols;
    for (size_t i = 0; i < col_count; ++i) {
        std::string c_name;
        Read(in, &c_name);
        uint8_t t = 0;
        Read<uint8_t>(in, &t);
        uint8_t u = 0;
        Read<uint8_t>(in, &u);
        cols.emplace_back(c_name, static_cast<FieldType>(t), i, u != 0);
    }

    Table table(t_name, cols);
    uint64_t row_count = 0;
    Read<uint64_t>(in, &row_count);
    for (size_t r = 0; r < row_count; ++r) {
        Row row;
        for (size_t c = 0; c < col_count; ++c) {
            row.Fields().push_back(Field::Deserialize(in));
        }
        table.InsertTypedRow(row);
    }
    return table;
}

std::string Table::DescribeSchema() const {
    std::ostringstream oss;
    oss << "Table: " << name_ << " (" << rows_.size() << " rows)\n";
    std::ranges::for_each(columns_order_.begin(), columns_order_.end(), [&oss](const Column& c) {
        oss << "  - " << c.name << " [" << Field::TypeToString(c.type) << "]"
            << (c.is_unique ? " UNIQUE" : "") << "\n";
    });
    return oss.str();
}