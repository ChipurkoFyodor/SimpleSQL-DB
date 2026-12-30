#include "SQLCommand.hpp"
#include "Logger.hpp"
#include "RPN.hpp"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

const std::set<std::string> SQLParser::kReservedKeywords = {
    "SELECT", "FROM", "WHERE", "ORDER", "BY", "ASC", "DESC",
    "INSERT", "INTO", "VALUES", "CREATE", "TABLE", "DROP",
    "UPDATE", "SET", "DELETE", "COUNT", "SUM", "AVG", "MIN", "MAX",
    "AND", "OR", "NOT", "INT", "INTEGER", "TEXT", "STRING", "BLOB", "UNIQUE"
};

const std::set<std::string>& SQLParser::GetReservedKeywords() noexcept {
    return kReservedKeywords;
}

namespace {
std::string Trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string ToUpper(std::string s) {
    std::ranges::transform(s.begin(), s.end(), s.begin(), ::toupper);
    return s;
}

std::string StripQuotes(const std::string& s) {
    std::string t = Trim(s);
    if (t.size() >= 2 && ((t.front() == '\'' && t.back() == '\'') || (t.front() == '"' && t.back() == '"'))) {
        return t.substr(1, t.size() - 2);
    }
    return t;
}

std::vector<std::string> SplitCommaOutsideQuotes(const std::string& s) {
    std::vector<std::string> result;
    std::string current;
    bool in_quotes = false;
    char quote_char = '\0';
    for (char c : s) {
        if ((c == '\'' || c == '"') && (!in_quotes || c == quote_char)) {
            if (!in_quotes) {
                in_quotes = true;
                quote_char = c;
            } else {
                in_quotes = false;
            }
            current += c;
        } else if (c == ',' && !in_quotes) {
            result.push_back(Trim(current));
            current.clear();
        } else {
            current += c;
        }
    }
    if (!Trim(current).empty()) {
        result.push_back(Trim(current));
    }
    return result;
}
} // namespace

// --- CreateTableCommand ---
CreateTableCommand::CreateTableCommand(std::string table_name, const std::vector<Column>& columns)
    : table_name_(std::move(table_name)), columns_(columns) {}

std::string CreateTableCommand::Execute(Database& db, const std::string& username) {
    db.CreateTable(table_name_, columns_, username);
    return "Table '" + table_name_ + "' created successfully.";
}

// --- DropTableCommand ---
DropTableCommand::DropTableCommand(std::string table_name)
    : table_name_(std::move(table_name)) {}

std::string DropTableCommand::Execute(Database& db, const std::string& username) {
    db.DropTable(table_name_, username);
    return "Table '" + table_name_ + "' dropped successfully.";
}

// --- InsertCommand ---
InsertCommand::InsertCommand(std::string table_name, const std::vector<std::string>& values)
    : table_name_(std::move(table_name)), values_(values) {}

std::string InsertCommand::Execute(Database& db, const std::string& username) {
    Table& table = db.GetTable(table_name_, username);
    table.InsertRow(values_);
    return "1 row inserted into '" + table_name_ + "'.";
}

// --- SelectCommand ---
SelectCommand::SelectCommand(std::string table_name,
                             const std::vector<std::string>& selected_columns,
                             const std::vector<AggregateSpec>& aggregates,
                             std::string where_clause,
                             std::string order_by_column,
                             bool order_ascending)
    : table_name_(std::move(table_name)),
      selected_columns_(selected_columns),
      aggregates_(aggregates),
      where_clause_(std::move(where_clause)),
      order_by_column_(std::move(order_by_column)),
      order_ascending_(order_ascending) {}

std::string SelectCommand::Execute(Database& db, const std::string& username) {
    const Table& table = db.GetTable(table_name_, username);
    std::vector<RPNToken> rpn;
    if (!where_clause_.empty()) {
        rpn = RPNEvaluator::ToRPN(RPNEvaluator::Tokenize(where_clause_));
    }

    // Фильтрация строк с использованием std::find_if и итераторов
    std::vector<Row> filtered_rows;
    auto it = table.Cbegin();
    while (it != table.Cend()) {
        it = std::find_if(it, table.Cend(), [&](const Row& r) {
            return rpn.empty() || RPNEvaluator::Evaluate(rpn, r, table);
        });
        if (it != table.Cend()) {
            filtered_rows.push_back(*it);
            ++it;
        }
    }

    // Вычисление агрегатных функций (COUNT, SUM, AVG, MIN, MAX)
    if (!aggregates_.empty()) {
        std::ostringstream oss;
        for (size_t i = 0; i < aggregates_.size(); ++i) {
            const auto& agg = aggregates_[i];
            std::string func = ToUpper(agg.func);
            std::string header = func + "(" + agg.column + ")";

            if (func == "COUNT") {
                oss << header << " = " << filtered_rows.size();
            } else {
                int col_idx = table.GetColumnIndex(agg.column);
                if (col_idx < 0) {
                    throw std::runtime_error("Unknown column in aggregate: " + agg.column);
                }

                if (filtered_rows.empty()) {
                    oss << header << " = NULL";
                } else if (func == "SUM" || func == "AVG") {
                    double sum = 0.0;
                    for (const auto& r : filtered_rows) {
                        sum += r.Fields()[col_idx]->ToDouble();
                    }
                    double val = (func == "SUM") ? sum : (sum / filtered_rows.size());
                    oss << header << " = " << val;
                } else if (func == "MIN") {
                    std::shared_ptr<Field> min_field = filtered_rows[0].Fields()[col_idx];
                    for (const auto& r : filtered_rows) {
                        if (r.Fields()[col_idx]->LessThan(*min_field)) {
                            min_field = r.Fields()[col_idx];
                        }
                    }
                    oss << header << " = " << min_field->ToString();
                } else if (func == "MAX") {
                    std::shared_ptr<Field> max_field = filtered_rows[0].Fields()[col_idx];
                    for (const auto& r : filtered_rows) {
                        if (max_field->LessThan(*r.Fields()[col_idx])) {
                            max_field = r.Fields()[col_idx];
                        }
                    }
                    oss << header << " = " << max_field->ToString();
                }
            }
            if (i + 1 < aggregates_.size()) {
                oss << " | ";
            }
        }
        oss << "\n";
        return oss.str();
    }

    // Сортировка ORDER BY с использованием std::sort и лямбда-выражения
    if (!order_by_column_.empty()) {
        int sort_idx = table.GetColumnIndex(order_by_column_);
        if (sort_idx < 0) {
            throw std::runtime_error("Unknown column in ORDER BY: " + order_by_column_);
        }
        std::ranges::sort(filtered_rows,
                  [sort_idx, this](const Row& a, const Row& b) {
                      if (order_ascending_) {
                          return a.Fields()[sort_idx]->LessThan(*b.Fields()[sort_idx]);
                      }
                      return b.Fields()[sort_idx]->LessThan(*a.Fields()[sort_idx]);
                  });
    }

    // Определение выводимых колонок
    std::vector<int> col_indices;
    std::vector<std::string> col_headers;
    if (selected_columns_.size() == 1 && selected_columns_[0] == "*") {
        for (const auto& col : table.GetColumns()) {
            col_indices.push_back(static_cast<int>(col.index));
            col_headers.push_back(col.name);
        }
    } else {
        for (const auto& col_name : selected_columns_) {
            int idx = table.GetColumnIndex(col_name);
            if (idx < 0) {
                throw std::runtime_error("Unknown column in SELECT: " + col_name);
            }
            col_indices.push_back(idx);
            col_headers.push_back(table.GetColumns()[idx].name);
        }
    }

    // Форматированный табличный вывод с использованием std::for_each
    std::ostringstream oss;
    std::ranges::for_each(col_headers, [&oss](const std::string& h) {
        oss << std::left << std::setw(15) << h << "| ";
    });
    oss << "\n" << std::string(col_headers.size() * 17, '-') << "\n";

    std::ranges::for_each(filtered_rows, [&](const Row& r) {
        for (int idx : col_indices) {
            oss << std::left << std::setw(15) << r.Fields()[idx]->ToString() << "| ";
        }
        oss << "\n";
    });
    oss << "(" << filtered_rows.size() << " rows)\n";
    return oss.str();
}

// --- UpdateCommand ---
UpdateCommand::UpdateCommand(std::string table_name,
                             const std::vector<std::pair<std::string, std::string>>& assignments,
                             std::string where_clause)
    : table_name_(std::move(table_name)), assignments_(assignments), where_clause_(std::move(where_clause)) {}

std::string UpdateCommand::Execute(Database& db, const std::string& username) {
    Table& table = db.GetTable(table_name_, username);
    std::vector<RPNToken> rpn;
    if (!where_clause_.empty()) {
        rpn = RPNEvaluator::ToRPN(RPNEvaluator::Tokenize(where_clause_));
    }
    Table updated_table = table;
    size_t updated_count = 0;
    auto& rows = updated_table.GetRows();
    for (auto& row : rows) {
        if (rpn.empty() || RPNEvaluator::Evaluate(rpn, row, updated_table)) {
            for (const auto& assign : assignments_) {
                int col_idx = updated_table.GetColumnIndex(assign.first);
                if (col_idx < 0) {
                    throw std::runtime_error("Unknown column in UPDATE: " + assign.first);
                }
                FieldType type = updated_table.GetColumns()[col_idx].type;
                if (type == FieldType::INTEGER) {
                    size_t pos = 0;
                    int val = std::stoi(assign.second, &pos);
                    if (pos != assign.second.size()) {
                        throw std::invalid_argument("Invalid integer in UPDATE: " + assign.second);
                    }
                    row.Fields()[col_idx] = std::make_shared<IntegerField>(val);
                } else if (type == FieldType::STRING) {
                    row.Fields()[col_idx] = std::make_shared<StringField>(assign.second);
                } else {
                    row.Fields()[col_idx] = std::make_shared<BlobField>(assign.second);
                }
            }
            ++updated_count;
        }
    }

    for (size_t col_idx = 0; col_idx < updated_table.GetColumns().size(); ++col_idx) {
        const auto& col = updated_table.GetColumns()[col_idx];
        if (!col.is_unique) {
            continue;
        }
        std::set<std::string> seen;
        for (const auto& row : rows) {
            const std::string val_str = row.Fields()[col_idx]->ToString();
            if (!seen.insert(val_str).second) {
                throw std::runtime_error(
                    "UNIQUE constraint failed on UPDATE: " + col.name + " = " + val_str);
            }
        }
    }

    updated_table.RebuildUniqueKeys();
    table = std::move(updated_table);
    return std::to_string(updated_count) + " row(s) updated.";
}

// --- DeleteCommand ---
DeleteCommand::DeleteCommand(std::string table_name, std::string where_clause)
    : table_name_(std::move(table_name)), where_clause_(std::move(where_clause)) {}

std::string DeleteCommand::Execute(Database& db, const std::string& username) {
    Table& table = db.GetTable(table_name_, username);
    std::vector<RPNToken> rpn;
    if (!where_clause_.empty()) {
        rpn = RPNEvaluator::ToRPN(RPNEvaluator::Tokenize(where_clause_));
    }

    auto& rows = table.GetRows();
    size_t removed_count = 0;
    auto it = rows.begin();
    while (it != rows.end()) {
        it = std::find_if(it, rows.end(), [&](const Row& r) {
            return rpn.empty() || RPNEvaluator::Evaluate(rpn, r, table);
        });
        if (it != rows.end()) {
            it = rows.erase(it);
            ++removed_count;
        }
    }
    table.RebuildUniqueKeys();
    return std::to_string(removed_count) + " row(s) deleted.";
}

// --- SQLParser ---
std::unique_ptr<SQLCommand> SQLParser::Parse(const std::string& raw_sql) {
    std::string sql = Trim(raw_sql);
    while (!sql.empty() && sql.back() == ';') {
        sql.pop_back();
    }
    sql = Trim(sql);
    if (sql.empty()) {
        throw std::invalid_argument("Empty SQL query");
    }

    spdlog::debug("Parsing SQL query: {}", sql);
    std::string upper_sql = ToUpper(sql);

    // 1. CREATE TABLE <name> (col1 TYPE [UNIQUE], ...)
    if (upper_sql.rfind("CREATE TABLE ", 0) == 0) {
        size_t open_paren = sql.find('(');
        size_t close_paren = sql.rfind(')');
        if (open_paren == std::string::npos || close_paren == std::string::npos || close_paren < open_paren) {
            throw std::invalid_argument("Syntax error in CREATE TABLE: missing parentheses");
        }
        std::string table_name = Trim(sql.substr(13, open_paren - 13));
        std::string cols_part = sql.substr(open_paren + 1, close_paren - open_paren - 1);
        auto col_defs = SplitCommaOutsideQuotes(cols_part);
        if (col_defs.empty()) {
            throw std::invalid_argument("CREATE TABLE requires at least one column");
        }

        std::vector<Column> columns;
        for (size_t i = 0; i < col_defs.size(); ++i) {
            std::istringstream iss(col_defs[i]);
            std::string col_name;
            std::string col_type;
            std::string extra;
            iss >> col_name >> col_type >> extra;
            if (col_name.empty() || col_type.empty()) {
                throw std::invalid_argument("Invalid column definition: " + col_defs[i]);
            }
            bool is_unique = (ToUpper(extra) == "UNIQUE" || ToUpper(extra) == "PRIMARY");
            columns.push_back(Column{.name=col_name, .type=Field::StringToType(col_type), .index=i, .is_unique=is_unique});
        }
        return std::make_unique<CreateTableCommand>(table_name, columns);
    }

    // 2. DROP TABLE <name>
    if (upper_sql.rfind("DROP TABLE ", 0) == 0) {
        std::string table_name = Trim(sql.substr(11));
        if (table_name.empty()) {
            throw std::invalid_argument("Syntax error in DROP TABLE");
        }
        return std::make_unique<DropTableCommand>(table_name);
    }

    // 3. INSERT INTO <name> VALUES (...)
    if (upper_sql.rfind("INSERT INTO ", 0) == 0) {
        size_t values_pos = upper_sql.find(" VALUES");
        if (values_pos == std::string::npos) {
            throw std::invalid_argument("Syntax error in INSERT INTO: missing VALUES");
        }
        std::string table_header = Trim(sql.substr(12, values_pos - 12));
        auto paren_in_header = table_header.find('(');
        std::string table_name = (paren_in_header == std::string::npos) ? table_header : Trim(table_header.substr(0, paren_in_header));

        size_t open_paren = sql.find('(', values_pos);
        size_t close_paren = sql.rfind(')');
        if (open_paren == std::string::npos || close_paren == std::string::npos || close_paren < open_paren) {
            throw std::invalid_argument("Syntax error in INSERT VALUES");
        }
        std::string vals_str = sql.substr(open_paren + 1, close_paren - open_paren - 1);
        auto raw_vals = SplitCommaOutsideQuotes(vals_str);
        for (auto& v : raw_vals) {
            v = StripQuotes(v);
        }
        return std::make_unique<InsertCommand>(table_name, raw_vals);
    }

    // 4. SELECT <cols> FROM <table> [WHERE <expr>] [ORDER BY <col> [ASC|DESC]]
    if (upper_sql.rfind("SELECT ", 0) == 0) {
        size_t from_pos = upper_sql.find(" FROM ");
        if (from_pos == std::string::npos) {
            throw std::invalid_argument("Syntax error in SELECT: missing FROM");
        }
        std::string select_part = Trim(sql.substr(7, from_pos - 7));
        std::string rest = sql.substr(from_pos + 6);
        std::string upper_rest = upper_sql.substr(from_pos + 6);

        size_t where_pos = upper_rest.find(" WHERE ");
        size_t order_pos = upper_rest.find(" ORDER BY ");

        std::string table_name;
        std::string where_clause;
        std::string order_by_col;
        bool asc = true;

        if (where_pos != std::string::npos) {
            table_name = Trim(rest.substr(0, where_pos));
            if (order_pos != std::string::npos && order_pos > where_pos) {
                where_clause = Trim(rest.substr(where_pos + 7, order_pos - (where_pos + 7)));
                std::string order_part = Trim(rest.substr(order_pos + 10));
                std::istringstream iss(order_part);
                std::string dir;
                iss >> order_by_col >> dir;
                if (ToUpper(dir) == "DESC") {
                    asc = false;
                }
            } else {
                where_clause = Trim(rest.substr(where_pos + 7));
            }
        } else if (order_pos != std::string::npos) {
            table_name = Trim(rest.substr(0, order_pos));
            std::string order_part = Trim(rest.substr(order_pos + 10));
            std::istringstream iss(order_part);
            std::string dir;
            iss >> order_by_col >> dir;
            if (ToUpper(dir) == "DESC") {
                asc = false;
            }
        } else {
            table_name = Trim(rest);
        }

        auto items = SplitCommaOutsideQuotes(select_part);
        std::vector<std::string> cols;
        std::vector<AggregateSpec> aggs;
        for (const auto& item : items) {
            auto lp = item.find('(');
            auto rp = item.find(')');
            if (lp != std::string::npos && rp != std::string::npos && rp > lp) {
                std::string fn = Trim(item.substr(0, lp));
                std::string arg = Trim(item.substr(lp + 1, rp - lp - 1));
                aggs.push_back({fn, arg});
            } else {
                cols.push_back(Trim(item));
            }
        }

        return std::make_unique<SelectCommand>(table_name, cols, aggs, where_clause, order_by_col, asc);
    }

    // 5. UPDATE <table> SET col1 = val1, ... [WHERE <expr>]
    if (upper_sql.rfind("UPDATE ", 0) == 0) {
        size_t set_pos = upper_sql.find(" SET ");
        if (set_pos == std::string::npos) {
            throw std::invalid_argument("Syntax error in UPDATE: missing SET");
        }
        std::string table_name = Trim(sql.substr(7, set_pos - 7));
        std::string rest = sql.substr(set_pos + 5);
        std::string upper_rest = upper_sql.substr(set_pos + 5);

        size_t where_pos = upper_rest.find(" WHERE ");
        std::string set_part = (where_pos == std::string::npos) ? Trim(rest) : Trim(rest.substr(0, where_pos));
        std::string where_clause = (where_pos == std::string::npos) ? "" : Trim(rest.substr(where_pos + 7));

        auto pairs = SplitCommaOutsideQuotes(set_part);
        std::vector<std::pair<std::string, std::string>> assignments;
        for (const auto& p : pairs) {
            auto eq = p.find('=');
            if (eq == std::string::npos) {
                throw std::invalid_argument("Invalid SET assignment: " + p);
            }
            std::string col = Trim(p.substr(0, eq));
            std::string val = StripQuotes(p.substr(eq + 1));
            assignments.emplace_back(col, val);
        }
        return std::make_unique<UpdateCommand>(table_name, assignments, where_clause);
    }

    // 6. DELETE FROM <table> [WHERE <expr>]
    if (upper_sql.rfind("DELETE FROM ", 0) == 0) {
        std::string rest = sql.substr(12);
        std::string upper_rest = upper_sql.substr(12);
        size_t where_pos = upper_rest.find(" WHERE ");
        std::string table_name = (where_pos == std::string::npos) ? Trim(rest) : Trim(rest.substr(0, where_pos));
        std::string where_clause = (where_pos == std::string::npos) ? "" : Trim(rest.substr(where_pos + 7));
        return std::make_unique<DeleteCommand>(table_name, where_clause);
    }

    throw std::invalid_argument("Unsupported or malformed SQL command: " + sql);
}