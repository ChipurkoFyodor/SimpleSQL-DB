#include "Table.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

Table::Table(const std::string& name, const std::vector<Column>& columns)
    : name_(name), columnsOrder_(columns) {
    for (size_t i = 0; i < columnsOrder_.size(); ++i) {
        columnsOrder_[i].index = i;
        std::string key = columnsOrder_[i].name;
        std::transform(key.begin(), key.end(), key.begin(), ::toupper);
        columnsMap_[key] = columnsOrder_[i];
    }
}

Table::Table(const Table& other)
    : name_(other.name_)
    , columnsOrder_(other.columnsOrder_)
    , columnsMap_(other.columnsMap_)
    , uniqueKeys_(other.uniqueKeys_) {
    for (const auto& r : other.rows_) {
        rows_.push_back(r.clone());
    }
}

Table& Table::operator=(const Table& other) {
    if (this != &other) {
        name_ = other.name_;
        columnsOrder_ = other.columnsOrder_;
        columnsMap_ = other.columnsMap_;
        uniqueKeys_ = other.uniqueKeys_;
        rows_.clear();
        for (const auto& r : other.rows_) {
            rows_.push_back(r.clone());
        }
    }
    return *this;
}

const std::string& Table::getName() const {
    return name_;
}

const std::vector<Column>& Table::getColumns() const {
    return columnsOrder_;
}

const std::map<std::string, Column>& Table::getColumnsMap() const {
    return columnsMap_;
}

int Table::getColumnIndex(const std::string& colName) const {
    std::string key = colName;
    std::transform(key.begin(), key.end(), key.begin(), ::toupper);
    auto it = columnsMap_.find(key);
    if (it == columnsMap_.end()) {
        return -1;
    }
    return static_cast<int>(it->second.index);
}

void Table::insertRow(const std::vector<std::string>& rawValues) {
    if (rawValues.size() != columnsOrder_.size()) {
        throw std::invalid_argument("Column count mismatch in INSERT");
    }
    Row newRow;
    for (size_t i = 0; i < columnsOrder_.size(); ++i) {
        const auto& col = columnsOrder_[i];
        const std::string& val = rawValues[i];
        if (col.isUnique) {
            std::string uniqueTag = col.name + ":" + val;
            if (uniqueKeys_.count(uniqueTag) > 0) {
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
            newRow.fields.push_back(std::make_shared<IntegerField>(parsed));
        } else if (col.type == FieldType::STRING) {
            newRow.fields.push_back(std::make_shared<StringField>(val));
        } else if (col.type == FieldType::BLOB) {
            newRow.fields.push_back(std::make_shared<BlobField>(val));
        }
    }
    for (size_t i = 0; i < columnsOrder_.size(); ++i) {
        if (columnsOrder_[i].isUnique) {
            uniqueKeys_.insert(columnsOrder_[i].name + ":" + rawValues[i]);
        }
    }
    rows_.push_back(newRow);
}

void Table::insertTypedRow(const Row& row) {
    rows_.push_back(row.clone());
    rebuildUniqueKeys();
}

std::vector<Row>& Table::getRows() {
    return rows_;
}

const std::vector<Row>& Table::getRows() const {
    return rows_;
}

size_t Table::getRowCount() const {
    return rows_.size();
}

void Table::rebuildUniqueKeys() {
    uniqueKeys_.clear();
    for (const auto& row : rows_) {
        for (size_t i = 0; i < columnsOrder_.size(); ++i) {
            if (columnsOrder_[i].isUnique) {
                uniqueKeys_.insert(columnsOrder_[i].name + ":" + row.fields[i]->toString());
            }
        }
    }
}

void Table::exportToCSV(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) {
        throw std::runtime_error("Cannot open file for CSV export: " + filepath);
    }

    for (size_t i = 0; i < columnsOrder_.size(); ++i) {
        out << columnsOrder_[i].name << ":" << Field::typeToString(columnsOrder_[i].type);
        if (i + 1 < columnsOrder_.size()) {
            out << ",";
        }
    }
    out << "\n";

    for (auto it = cbegin(); it != cend(); ++it) {
        for (size_t i = 0; i < it->fields.size(); ++i) {
            out << it->fields[i]->toString();
            if (i + 1 < it->fields.size()) {
                out << ",";
            }
        }
        out << "\n";
    }
}

void Table::importFromCSV(const std::string& filepath) {
    std::ifstream in(filepath);
    if (!in.is_open()) {
        throw std::runtime_error("Cannot open file for CSV import: " + filepath);
    }

    std::string headerLine;
    if (!std::getline(in, headerLine)) {
        return;
    }

    if (columnsOrder_.empty()) {
        std::stringstream ss(headerLine);
        std::string colDef;
        size_t idx = 0;
        while (std::getline(ss, colDef, ',')) {
            auto colon = colDef.find(':');
            std::string colName = (colon == std::string::npos) ? colDef : colDef.substr(0, colon);
            std::string colType = (colon == std::string::npos) ? "TEXT" : colDef.substr(colon + 1);
            Column c{colName, Field::stringToType(colType), idx++, false};
            columnsOrder_.push_back(c);
            std::string key = colName;
            std::transform(key.begin(), key.end(), key.begin(), ::toupper);
            columnsMap_[key] = c;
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
            insertRow(values);
        }
    }
}

void Table::serialize(std::ostream& out) const {
    size_t nameLen = name_.size();
    out.write(reinterpret_cast<const char*>(&nameLen), sizeof(nameLen));
    out.write(name_.data(), nameLen);

    size_t colCount = columnsOrder_.size();
    out.write(reinterpret_cast<const char*>(&colCount), sizeof(colCount));
    for (const auto& col : columnsOrder_) {
        size_t cLen = col.name.size();
        out.write(reinterpret_cast<const char*>(&cLen), sizeof(cLen));
        out.write(col.name.data(), cLen);
        uint8_t t = static_cast<uint8_t>(col.type);
        out.write(reinterpret_cast<const char*>(&t), sizeof(t));
        uint8_t u = col.isUnique ? 1 : 0;
        out.write(reinterpret_cast<const char*>(&u), sizeof(u));
    }

    size_t rowCount = rows_.size();
    out.write(reinterpret_cast<const char*>(&rowCount), sizeof(rowCount));
    for (const auto& row : rows_) {
        for (const auto& field : row.fields) {
            field->serialize(out);
        }
    }
}

Table Table::deserialize(std::istream& in) {
    size_t nameLen = 0;
    in.read(reinterpret_cast<char*>(&nameLen), sizeof(nameLen));
    std::string tName(nameLen, '\0');
    in.read(&tName[0], nameLen);

    size_t colCount = 0;
    in.read(reinterpret_cast<char*>(&colCount), sizeof(colCount));
    std::vector<Column> cols;
    for (size_t i = 0; i < colCount; ++i) {
        size_t cLen = 0;
        in.read(reinterpret_cast<char*>(&cLen), sizeof(cLen));
        std::string cName(cLen, '\0');
        in.read(&cName[0], cLen);
        uint8_t t = 0;
        in.read(reinterpret_cast<char*>(&t), sizeof(t));
        uint8_t u = 0;
        in.read(reinterpret_cast<char*>(&u), sizeof(u));
        cols.push_back(Column{cName, static_cast<FieldType>(t), i, u != 0});
    }

    Table table(tName, cols);
    size_t rowCount = 0;
    in.read(reinterpret_cast<char*>(&rowCount), sizeof(rowCount));
    for (size_t r = 0; r < rowCount; ++r) {
        Row row;
        for (size_t c = 0; c < colCount; ++c) {
            row.fields.push_back(Field::deserialize(in));
        }
        table.insertTypedRow(row);
    }
    return table;
}

std::string Table::describeSchema() const {
    std::ostringstream oss;
    oss << "Table: " << name_ << " (" << rows_.size() << " rows)\n";
    std::for_each(columnsOrder_.begin(), columnsOrder_.end(), [&oss](const Column& c) {
        oss << "  - " << c.name << " [" << Field::typeToString(c.type) << "]"
            << (c.isUnique ? " UNIQUE" : "") << "\n";
    });
    return oss.str();
}