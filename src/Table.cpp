#include "Table.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

Table::Table(const std::string& name, const std::vector<Column>& columns)
    : name_(name), columns_order_(columns) {
    for (size_t i = 0; i < columns_order_.size(); ++i) {
        columns_order_[i].index = i;
        std::string key = columns_order_[i].name;
        std::transform(key.begin(), key.end(), key.begin(), ::toupper);
        columns_map_[key] = columns_order_[i];
    }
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
    std::transform(key.begin(), key.end(), key.begin(), ::toupper);
    auto it = columns_map_.find(key);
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
        if (col.is_unique) {
            std::string unique_tag = col.name + ":" + val;
            if (unique_keys_.count(unique_tag) > 0) {
                throw std::runtime_error("UNIQUE constraint failed: " + col.name + " = " + val);
            }
        }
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
            new_row.fields.push_back(std::make_shared<IntegerField>(parsed));
        } else if (col.type == FieldType::STRING) {
            new_row.fields.push_back(std::make_shared<StringField>(val));
        } else if (col.type == FieldType::BLOB) {
            new_row.fields.push_back(std::make_shared<BlobField>(val));
        }
    }
    for (size_t i = 0; i < columns_order_.size(); ++i) {
        if (columns_order_[i].is_unique) {
            unique_keys_.insert(columns_order_[i].name + ":" + raw_values[i]);
        }
    }
    rows_.push_back(new_row);
}

void Table::InsertTypedRow(const Row& row) {
    rows_.push_back(row.Clone());
    RebuildUniqueKeys();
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
                unique_keys_.insert(columns_order_[i].name + ":" + row.fields[i]->ToString());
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
        out << columns_order_[i].name << ":" << Field::TypeToString(columns_order_[i].type);
        if (i + 1 < columns_order_.size()) {
            out << ",";
        }
    }
    out << "\n";

    for (auto it = Cbegin(); it != Cend(); ++it) {
        for (size_t i = 0; i < it->fields.size(); ++i) {
            out << it->fields[i]->ToString();
            if (i + 1 < it->fields.size()) {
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
            auto colon = col_def.find(':');
            std::string col_name = (colon == std::string::npos) ? col_def : col_def.substr(0, colon);
            std::string col_type = (colon == std::string::npos) ? "TEXT" : col_def.substr(colon + 1);
            Column c{col_name, Field::StringToType(col_type), idx++, false};
            columns_order_.push_back(c);
            std::string key = col_name;
            std::transform(key.begin(), key.end(), key.begin(), ::toupper);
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
    size_t name_len = name_.size();
    out.write(reinterpret_cast<const char*>(&name_len), sizeof(name_len));
    out.write(name_.data(), name_len);

    size_t col_count = columns_order_.size();
    out.write(reinterpret_cast<const char*>(&col_count), sizeof(col_count));
    for (const auto& col : columns_order_) {
        size_t c_len = col.name.size();
        out.write(reinterpret_cast<const char*>(&c_len), sizeof(c_len));
        out.write(col.name.data(), c_len);
        uint8_t t = static_cast<uint8_t>(col.type);
        out.write(reinterpret_cast<const char*>(&t), sizeof(t));
        uint8_t u = col.is_unique ? 1 : 0;
        out.write(reinterpret_cast<const char*>(&u), sizeof(u));
    }

    size_t row_count = rows_.size();
    out.write(reinterpret_cast<const char*>(&row_count), sizeof(row_count));
    for (const auto& row : rows_) {
        for (const auto& field : row.fields) {
            field->Serialize(out);
        }
    }
}

Table Table::Deserialize(std::istream& in) {
    size_t name_len = 0;
    in.read(reinterpret_cast<char*>(&name_len), sizeof(name_len));
    std::string t_name(name_len, '\0');
    in.read(&t_name[0], name_len);

    size_t col_count = 0;
    in.read(reinterpret_cast<char*>(&col_count), sizeof(col_count));
    std::vector<Column> cols;
    for (size_t i = 0; i < col_count; ++i) {
        size_t c_len = 0;
        in.read(reinterpret_cast<char*>(&c_len), sizeof(c_len));
        std::string c_name(c_len, '\0');
        in.read(&c_name[0], c_len);
        uint8_t t = 0;
        in.read(reinterpret_cast<char*>(&t), sizeof(t));
        uint8_t u = 0;
        in.read(reinterpret_cast<char*>(&u), sizeof(u));
        cols.push_back(Column{c_name, static_cast<FieldType>(t), i, u != 0});
    }

    Table table(t_name, cols);
    size_t row_count = 0;
    in.read(reinterpret_cast<char*>(&row_count), sizeof(row_count));
    for (size_t r = 0; r < row_count; ++r) {
        Row row;
        for (size_t c = 0; c < col_count; ++c) {
            row.fields.push_back(Field::Deserialize(in));
        }
        table.InsertTypedRow(row);
    }
    return table;
}

std::string Table::DescribeSchema() const {
    std::ostringstream oss;
    oss << "Table: " << name_ << " (" << rows_.size() << " rows)\n";
    std::for_each(columns_order_.begin(), columns_order_.end(), [&oss](const Column& c) {
        oss << "  - " << c.name << " [" << Field::TypeToString(c.type) << "]"
            << (c.is_unique ? " UNIQUE" : "") << "\n";
    });
    return oss.str();
}