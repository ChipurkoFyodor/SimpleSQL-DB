#include "SQLCommand.hpp"
#include "DatabaseEngine.hpp"
#include "RPN.hpp"
#include "Logger.hpp"
#include <sstream>
#include <algorithm>
#include <iomanip>
#include <stdexcept>
#include <limits>

const std::set<std::string> SQLParser::reservedKeywords_ = {
    "SELECT", "FROM", "WHERE", "ORDER", "BY", "ASC", "DESC",
    "INSERT", "INTO", "VALUES", "CREATE", "TABLE", "DROP",
    "UPDATE", "SET", "DELETE", "COUNT", "SUM", "AVG", "MIN", "MAX",
    "AND", "OR", "NOT", "INT", "INTEGER", "TEXT", "STRING", "BLOB", "UNIQUE"
};

const std::set<std::string>& SQLParser::getReservedKeywords() {
    return reservedKeywords_;
}

namespace {
std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string toUpper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::toupper);
    return s;
}

std::string stripQuotes(const std::string& s) {
    std::string t = trim(s);
    if (t.size() >= 2 && ((t.front() == '\'' && t.back() == '\'') || (t.front() == '"' && t.back() == '"'))) {
        return t.substr(1, t.size() - 2);
    }
    return t;
}

std::vector<std::string> splitCommaOutsideQuotes(const std::string& s) {
    std::vector<std::string> result;
    std::string current;
    bool inQuotes = false;
    char quoteChar = '\0';
    for (char c : s) {
        if ((c == '\'' || c == '"') && (!inQuotes || c == quoteChar)) {
            if (!inQuotes) { inQuotes = true; quoteChar = c; }
            else { inQuotes = false; }
            current += c;
        } else if (c == ',' && !inQuotes) {
            result.push_back(trim(current));
            current.clear();
        } else {
            current += c;
        }
    }
    if (!trim(current).empty()) {
        result.push_back(trim(current));
    }
    return result;
}
} // namespace

// --- CreateTableCommand ---
CreateTableCommand::CreateTableCommand(const std::string& tableName, const std::vector<Column>& columns)
    : tableName_(tableName), columns_(columns) {}

std::string CreateTableCommand::execute(DatabaseEngine& engine) {
    engine.createTable(tableName_, columns_);
    return "Table '" + tableName_ + "' created successfully.";
}

// --- DropTableCommand ---
DropTableCommand::DropTableCommand(const std::string& tableName)
    : tableName_(tableName) {}

std::string DropTableCommand::execute(DatabaseEngine& engine) {
    engine.dropTable(tableName_);
    return "Table '" + tableName_ + "' dropped successfully.";
}

// --- InsertCommand ---
InsertCommand::InsertCommand(const std::string& tableName, const std::vector<std::string>& values)
    : tableName_(tableName), values_(values) {}

std::string InsertCommand::execute(DatabaseEngine& engine) {
    Table& table = engine.getTable(tableName_);
    table.insertRow(values_);
    return "1 row inserted into '" + tableName_ + "'.";
}

// --- SelectCommand ---
SelectCommand::SelectCommand(const std::string& tableName,
                             const std::vector<std::string>& selectedColumns,
                             const std::vector<AggregateSpec>& aggregates,
                             const std::string& whereClause,
                             const std::string& orderByColumn,
                             bool orderAscending)
    : tableName_(tableName),
      selectedColumns_(selectedColumns),
      aggregates_(aggregates),
      whereClause_(whereClause),
      orderByColumn_(orderByColumn),
      orderAscending_(orderAscending) {}

std::string SelectCommand::execute(DatabaseEngine& engine) {
    const Table& table = engine.getTable(tableName_);
    std::vector<RPNToken> rpn;
    if (!whereClause_.empty()) {
        rpn = RPNEvaluator::toRPN(RPNEvaluator::tokenize(whereClause_));
    }

    // Фильтрация строк с использованием std::find_if и итераторов
    std::vector<Row> filteredRows;
    auto it = table.cbegin();
    while (it != table.cend()) {
        it = std::find_if(it, table.cend(), [&](const Row& r) {
            return rpn.empty() || RPNEvaluator::evaluate(rpn, r, table);
        });
        if (it != table.cend()) {
            filteredRows.push_back(*it);
            ++it;
        }
    }

    // Вычисление агрегатных функций (COUNT, SUM, AVG, MIN, MAX)
    if (!aggregates_.empty()) {
        std::ostringstream oss;
        for (size_t i = 0; i < aggregates_.size(); ++i) {
            const auto& agg = aggregates_[i];
            std::string func = toUpper(agg.func);
            std::string header = func + "(" + agg.column + ")";

            if (func == "COUNT") {
                oss << header << " = " << filteredRows.size();
            } else {
                int colIdx = table.getColumnIndex(agg.column);
                if (colIdx < 0) throw std::runtime_error("Unknown column in aggregate: " + agg.column);

                if (filteredRows.empty()) {
                    oss << header << " = NULL";
                } else if (func == "SUM" || func == "AVG") {
                    double sum = 0.0;
                    for (const auto& r : filteredRows) {
                        sum += r.fields[colIdx]->toDouble();
                    }
                    double val = (func == "SUM") ? sum : (sum / filteredRows.size());
                    oss << header << " = " << val;
                } else if (func == "MIN") {
                    std::shared_ptr<Field> minField = filteredRows[0].fields[colIdx];
                    for (const auto& r : filteredRows) {
                        if (r.fields[colIdx]->lessThan(*minField)) minField = r.fields[colIdx];
                    }
                    oss << header << " = " << minField->toString();
                } else if (func == "MAX") {
                    std::shared_ptr<Field> maxField = filteredRows[0].fields[colIdx];
                    for (const auto& r : filteredRows) {
                        if (maxField->lessThan(*r.fields[colIdx])) maxField = r.fields[colIdx];
                    }
                    oss << header << " = " << maxField->toString();
                }
            }
            if (i + 1 < aggregates_.size()) oss << " | ";
        }
        oss << "\n";
        return oss.str();
    }

    // Сортировка ORDER BY с использованием std::sort и лямбда-выражения
    if (!orderByColumn_.empty()) {
        int sortIdx = table.getColumnIndex(orderByColumn_);
        if (sortIdx < 0) {
            throw std::runtime_error("Unknown column in ORDER BY: " + orderByColumn_);
        }
        std::sort(filteredRows.begin(), filteredRows.end(),
                  [sortIdx, this](const Row& a, const Row& b) {
                      if (orderAscending_) {
                          return a.fields[sortIdx]->lessThan(*b.fields[sortIdx]);
                      } else {
                          return b.fields[sortIdx]->lessThan(*a.fields[sortIdx]);
                      }
                  });
    }

    // Определение выводимых колонок
    std::vector<int> colIndices;
    std::vector<std::string> colHeaders;
    if (selectedColumns_.size() == 1 && selectedColumns_[0] == "*") {
        for (const auto& col : table.getColumns()) {
            colIndices.push_back(static_cast<int>(col.index));
            colHeaders.push_back(col.name);
        }
    } else {
        for (const auto& colName : selectedColumns_) {
            int idx = table.getColumnIndex(colName);
            if (idx < 0) throw std::runtime_error("Unknown column in SELECT: " + colName);
            colIndices.push_back(idx);
            colHeaders.push_back(table.getColumns()[idx].name);
        }
    }

    // Форматированный табличный вывод с использованием std::for_each
    std::ostringstream oss;
    std::for_each(colHeaders.begin(), colHeaders.end(), [&oss](const std::string& h) {
        oss << std::left << std::setw(15) << h << "| ";
    });
    oss << "\n" << std::string(colHeaders.size() * 17, '-') << "\n";

    std::for_each(filteredRows.cbegin(), filteredRows.cend(), [&](const Row& r) {
        for (int idx : colIndices) {
            oss << std::left << std::setw(15) << r.fields[idx]->toString() << "| ";
        }
        oss << "\n";
    });
    oss << "(" << filteredRows.size() << " rows)\n";
    return oss.str();
}

// --- UpdateCommand ---
UpdateCommand::UpdateCommand(const std::string& tableName,
                             const std::vector<std::pair<std::string, std::string>>& assignments,
                             const std::string& whereClause)
    : tableName_(tableName), assignments_(assignments), whereClause_(whereClause) {}

std::string UpdateCommand::execute(DatabaseEngine& engine) {
    Table& table = engine.getTable(tableName_);
    std::vector<RPNToken> rpn;
    if (!whereClause_.empty()) {
        rpn = RPNEvaluator::toRPN(RPNEvaluator::tokenize(whereClause_));
    }

    size_t updatedCount = 0;
    auto& rows = table.getRows();
    auto it = rows.begin();
    while (it != rows.end()) {
        it = std::find_if(it, rows.end(), [&](const Row& r) {
            return rpn.empty() || RPNEvaluator::evaluate(rpn, r, table);
        });
        if (it != rows.end()) {
            for (const auto& assign : assignments_) {
                int colIdx = table.getColumnIndex(assign.first);
                if (colIdx < 0) throw std::runtime_error("Unknown column in UPDATE: " + assign.first);
                FieldType type = table.getColumns()[colIdx].type;
                if (type == FieldType::INTEGER) {
                    it->fields[colIdx] = std::make_shared<IntegerField>(std::stoi(assign.second));
                } else if (type == FieldType::STRING) {
                    it->fields[colIdx] = std::make_shared<StringField>(assign.second);
                } else {
                    it->fields[colIdx] = std::make_shared<BlobField>(assign.second);
                }
            }
            ++updatedCount;
            ++it;
        }
    }
    table.rebuildUniqueKeys();
    return std::to_string(updatedCount) + " row(s) updated.";
}

// --- DeleteCommand ---
DeleteCommand::DeleteCommand(const std::string& tableName, const std::string& whereClause)
    : tableName_(tableName), whereClause_(whereClause) {}

std::string DeleteCommand::execute(DatabaseEngine& engine) {
    Table& table = engine.getTable(tableName_);
    std::vector<RPNToken> rpn;
    if (!whereClause_.empty()) {
        rpn = RPNEvaluator::toRPN(RPNEvaluator::tokenize(whereClause_));
    }

    auto& rows = table.getRows();
    size_t removedCount = 0;
    auto it = rows.begin();
    while (it != rows.end()) {
        it = std::find_if(it, rows.end(), [&](const Row& r) {
            return rpn.empty() || RPNEvaluator::evaluate(rpn, r, table);
        });
        if (it != rows.end()) {
            it = rows.erase(it);
            ++removedCount;
        }
    }
    table.rebuildUniqueKeys();
    return std::to_string(removedCount) + " row(s) deleted.";
}

// --- SQLParser ---
std::unique_ptr<SQLCommand> SQLParser::parse(const std::string& rawSql) {
    std::string sql = trim(rawSql);
    while (!sql.empty() && sql.back() == ';') {
        sql.pop_back();
    }
    sql = trim(sql);
    if (sql.empty()) {
        throw std::invalid_argument("Empty SQL query");
    }

    spdlog::debug("Parsing SQL query: {}", sql);
    std::string upperSql = toUpper(sql);

    // 1. CREATE TABLE <name> (col1 TYPE [UNIQUE], ...)
    if (upperSql.rfind("CREATE TABLE ", 0) == 0) {
        size_t openParen = sql.find('(');
        size_t closeParen = sql.rfind(')');
        if (openParen == std::string::npos || closeParen == std::string::npos || closeParen < openParen) {
            throw std::invalid_argument("Syntax error in CREATE TABLE: missing parentheses");
        }
        std::string tableName = trim(sql.substr(13, openParen - 13));
        std::string colsPart = sql.substr(openParen + 1, closeParen - openParen - 1);
        auto colDefs = splitCommaOutsideQuotes(colsPart);
        if (colDefs.empty()) {
            throw std::invalid_argument("CREATE TABLE requires at least one column");
        }

        std::vector<Column> columns;
        for (size_t i = 0; i < colDefs.size(); ++i) {
            std::istringstream iss(colDefs[i]);
            std::string colName, colType, extra;
            iss >> colName >> colType >> extra;
            if (colName.empty() || colType.empty()) {
                throw std::invalid_argument("Invalid column definition: " + colDefs[i]);
            }
            bool isUnique = (toUpper(extra) == "UNIQUE" || toUpper(extra) == "PRIMARY");
            columns.push_back(Column{colName, Field::stringToType(colType), i, isUnique});
        }
        return std::make_unique<CreateTableCommand>(tableName, columns);
    }

    // 2. DROP TABLE <name>
    if (upperSql.rfind("DROP TABLE ", 0) == 0) {
        std::string tableName = trim(sql.substr(11));
        if (tableName.empty()) throw std::invalid_argument("Syntax error in DROP TABLE");
        return std::make_unique<DropTableCommand>(tableName);
    }

    // 3. INSERT INTO <name> VALUES (...)
    if (upperSql.rfind("INSERT INTO ", 0) == 0) {
        size_t valuesPos = upperSql.find(" VALUES");
        if (valuesPos == std::string::npos) {
            throw std::invalid_argument("Syntax error in INSERT INTO: missing VALUES");
        }
        std::string tableHeader = trim(sql.substr(12, valuesPos - 12));
        auto parenInHeader = tableHeader.find('(');
        std::string tableName = (parenInHeader == std::string::npos) ? tableHeader : trim(tableHeader.substr(0, parenInHeader));

        size_t openParen = sql.find('(', valuesPos);
        size_t closeParen = sql.rfind(')');
        if (openParen == std::string::npos || closeParen == std::string::npos || closeParen < openParen) {
            throw std::invalid_argument("Syntax error in INSERT VALUES");
        }
        std::string valsStr = sql.substr(openParen + 1, closeParen - openParen - 1);
        auto rawVals = splitCommaOutsideQuotes(valsStr);
        for (auto& v : rawVals) v = stripQuotes(v);
        return std::make_unique<InsertCommand>(tableName, rawVals);
    }

    // 4. SELECT <cols> FROM <table> [WHERE <expr>] [ORDER BY <col> [ASC|DESC]]
    if (upperSql.rfind("SELECT ", 0) == 0) {
        size_t fromPos = upperSql.find(" FROM ");
        if (fromPos == std::string::npos) {
            throw std::invalid_argument("Syntax error in SELECT: missing FROM");
        }
        std::string selectPart = trim(sql.substr(7, fromPos - 7));
        std::string rest = sql.substr(fromPos + 6);
        std::string upperRest = upperSql.substr(fromPos + 6);

        size_t wherePos = upperRest.find(" WHERE ");
        size_t orderPos = upperRest.find(" ORDER BY ");

        std::string tableName;
        std::string whereClause;
        std::string orderByCol;
        bool asc = true;

        if (wherePos != std::string::npos) {
            tableName = trim(rest.substr(0, wherePos));
            if (orderPos != std::string::npos && orderPos > wherePos) {
                whereClause = trim(rest.substr(wherePos + 7, orderPos - (wherePos + 7)));
                std::string orderPart = trim(rest.substr(orderPos + 10));
                std::istringstream iss(orderPart);
                std::string dir;
                iss >> orderByCol >> dir;
                if (toUpper(dir) == "DESC") asc = false;
            } else {
                whereClause = trim(rest.substr(wherePos + 7));
            }
        } else if (orderPos != std::string::npos) {
            tableName = trim(rest.substr(0, orderPos));
            std::string orderPart = trim(rest.substr(orderPos + 10));
            std::istringstream iss(orderPart);
            std::string dir;
            iss >> orderByCol >> dir;
            if (toUpper(dir) == "DESC") asc = false;
        } else {
            tableName = trim(rest);
        }

        auto items = splitCommaOutsideQuotes(selectPart);
        std::vector<std::string> cols;
        std::vector<AggregateSpec> aggs;
        for (const auto& item : items) {
            auto lp = item.find('(');
            auto rp = item.find(')');
            if (lp != std::string::npos && rp != std::string::npos && rp > lp) {
                std::string fn = trim(item.substr(0, lp));
                std::string arg = trim(item.substr(lp + 1, rp - lp - 1));
                aggs.push_back({fn, arg});
            } else {
                cols.push_back(trim(item));
            }
        }

        return std::make_unique<SelectCommand>(tableName, cols, aggs, whereClause, orderByCol, asc);
    }

    // 5. UPDATE <table> SET col1 = val1, ... [WHERE <expr>]
    if (upperSql.rfind("UPDATE ", 0) == 0) {
        size_t setPos = upperSql.find(" SET ");
        if (setPos == std::string::npos) {
            throw std::invalid_argument("Syntax error in UPDATE: missing SET");
        }
        std::string tableName = trim(sql.substr(7, setPos - 7));
        std::string rest = sql.substr(setPos + 5);
        std::string upperRest = upperSql.substr(setPos + 5);

        size_t wherePos = upperRest.find(" WHERE ");
        std::string setPart = (wherePos == std::string::npos) ? trim(rest) : trim(rest.substr(0, wherePos));
        std::string whereClause = (wherePos == std::string::npos) ? "" : trim(rest.substr(wherePos + 7));

        auto pairs = splitCommaOutsideQuotes(setPart);
        std::vector<std::pair<std::string, std::string>> assignments;
        for (const auto& p : pairs) {
            auto eq = p.find('=');
            if (eq == std::string::npos) throw std::invalid_argument("Invalid SET assignment: " + p);
            std::string col = trim(p.substr(0, eq));
            std::string val = stripQuotes(p.substr(eq + 1));
            assignments.push_back({col, val});
        }
        return std::make_unique<UpdateCommand>(tableName, assignments, whereClause);
    }

    // 6. DELETE FROM <table> [WHERE <expr>]
    if (upperSql.rfind("DELETE FROM ", 0) == 0) {
        std::string rest = sql.substr(12);
        std::string upperRest = upperSql.substr(12);
        size_t wherePos = upperRest.find(" WHERE ");
        std::string tableName = (wherePos == std::string::npos) ? trim(rest) : trim(rest.substr(0, wherePos));
        std::string whereClause = (wherePos == std::string::npos) ? "" : trim(rest.substr(wherePos + 7));
        return std::make_unique<DeleteCommand>(tableName, whereClause);
    }

    throw std::invalid_argument("Unsupported or malformed SQL command: " + sql);
}