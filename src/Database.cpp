#include "Database.hpp"

#include "BinaryIO.hpp"
#include <SQLCommand.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <spdlog/spdlog.h>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
std::string NormalizeName(std::string s) {
    std::ranges::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return s;
}

std::string CurrentTimestamp() {
    return std::format(
        "{:%Y-%m-%d %H:%M:%S}",
        std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
}

}  // namespace

bool Database::CheckAccessToRead(const std::string& username) const {
    auto it = users_.find(username);
    return it != users_.end();
}

bool Database::CheckAccessToModify(const std::string& username) const {
    auto it = users_.find(username);
    return it != users_.end() && it->second == Role::kAdmin;
}

void Database::CreateTable(const std::string& name, const std::vector<Column>& columns, const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    if (!CheckAccessToModify(username)) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot create tables");
    }
    std::string key = NormalizeName(name);
    if (tables_.contains(key)) {
        throw std::runtime_error("Table already exists: " + name);
    }
    tables_[key] = Table(name, columns);
}

void Database::DropTable(const std::string& name, const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    if (!CheckAccessToModify(username)) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot drop tables");
    }
    const std::string key = NormalizeName(name);
    if (tables_.erase(key) == 0) {
        throw std::runtime_error("Table does not exist: " + name);
    }
}

Table& Database::GetTable(const std::string& name, const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    const std::string key = NormalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

const Table& Database::GetTable(const std::string& name, const std::string& username) const {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    const std::string key = NormalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

std::vector<std::string> Database::ListTables(const std::string& username) const {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    std::vector<std::string> names;
    names.reserve(tables_.size());
    for (const auto& kv : tables_) {
        names.push_back(kv.second.GetName());
    }
    return names;
}

std::map<std::string, Table>& Database::GetTables(const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    return tables_;
}

void Database::SaveBinaryDump(const std::string& filepath, const std::string& username) const {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    std::ofstream out(filepath, std::ios::binary);
    if (!out.is_open()) {
        spdlog::error("Cannot open binary file for writing: {}", filepath);
        throw std::runtime_error("Cannot open binary file for writing: " + filepath);
    }
    Write(out, std::string("SSQL"));
    Write<std::uint64_t>(out, tables_.size());
    for (const auto& kv : tables_) {
        kv.second.Serialize(out);
    }
    spdlog::info("Database saved to binary dump: {}", filepath);
}

void Database::LoadBinaryDump(const std::string& filepath, const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    if (!CheckAccessToModify(username)) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot load binary dumps");
    }
    std::ifstream in(filepath, std::ios::binary);
    if (!in.is_open()) {
        spdlog::error("Cannot open binary file for reading: {}", filepath);
        throw std::runtime_error("Cannot open binary file for reading: " + filepath);
    }
    std::string magic;
    Read(in, &magic);
    if (magic != "SSQL") {
        throw std::runtime_error("Invalid binary database file format");
    }
    std::uint64_t count{};
    Read<std::uint64_t>(in, &count);
    tables_.clear();
    for (std::size_t i = 0; i < count; ++i) {
        Table t = Table::Deserialize(in);
        tables_[NormalizeName(t.GetName())] = std::move(t);
    }
    spdlog::info("Database loaded from binary dump: {}", filepath);
}

void Database::ExportTableCSV(
    const std::string& table_name, const std::string& filepath, const std::string& username) const {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    if (filepath.ends_with(".csv")) {
        GetTable(table_name, username).ExportToCSV(filepath);
        spdlog::info("Exported table '{}' to CSV: {}", table_name, filepath);
    } else {
        GetTable(table_name, username).ExportToCSV(filepath + ".csv");
        spdlog::info("Exported table '{}' to CSV: {}", table_name, filepath + ".csv");
    }
}

void Database::ImportTableCSV(const std::string& table_name, const std::string& filepath, const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    if (!CheckAccessToModify(username)) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot import tables");
    }
    std::string key = NormalizeName(table_name);
    if (!tables_.contains(key)) {
        tables_[key] = Table(table_name, {});
    }
    if (filepath.ends_with(".csv")) {
        tables_[key].ImportFromCSV(filepath);
        spdlog::info("Imported table '{}' from CSV: {}", table_name, filepath);
    } else {
        tables_[key].ImportFromCSV(filepath + ".csv");
        spdlog::info("Imported table '{}' from CSV: {}", table_name, filepath + ".csv");
    }
}

MyList<TransactionRecord>& Database::GetHistory(const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    return history_;
}

void Database::ClearHistory(const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    if (!CheckAccessToModify(username)) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot clear histories");
    }
    history_.Clear();
    spdlog::info("Transaction history cleared");
}

bool Database::UndoLastOperation(const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }
    if (!CheckAccessToModify(username)) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot undo operations");
    }
    std::size_t idx = history_.Size();
    auto it = history_.Cend();
    while (it != history_.Cbegin()) {
        --it;
        --idx;
        if (it->is_mutating) {
            tables_ = it->snapshot_before;
            spdlog::info("Undid operation: {}", it->query);
            history_.RemoveAt(idx);
            return true;
        }
    }
    return false;
}

std::string Database::ExecuteSQL(const std::string& sql, const std::string& username) {
    if (!CheckAccessToRead(username)) {
        throw std::runtime_error("Access denied: you don't have access to this database");
    }

    try {
        auto cmd = SQLParser::Parse(sql);

        if (cmd->IsMutating() && !!CheckAccessToModify(username)) {
            spdlog::warn(
                "Access denied for ReadOnlyUser '{}' on query: {}", username,
                sql);
            throw std::runtime_error(
                "Access denied: user '" + username + "' has READ_ONLY privileges");
        }

        TransactionRecord record;
        record.timestamp = CurrentTimestamp();
        record.username = username;
        record.query = sql;
        record.is_mutating = cmd->IsMutating();
        if (cmd->IsMutating()) {
            record.snapshot_before = tables_;
        }

        std::string output = cmd->Execute(*this);
        history_.PushBack(record);
        spdlog::info("Executed SQL by '{}': {}", username, sql);
        return output;
    } catch (const std::exception& ex) {
        spdlog::error("SQL execution error: {}", ex.what());
        throw;
    }
}

std::string Database::ExecuteScript(const std::string& filepath, const std::string& username) {
    std::ifstream in(filepath);
    if (!in.is_open()) {
        spdlog::error("Failed to open SQL script file: {}", filepath);
        throw std::runtime_error("Cannot open script file: " + filepath);
    }

    std::ostringstream total_output;
    std::string line;
    std::string accumulated;
    while (std::getline(in, line)) {
        auto comment_pos = line.find("--");
        if (comment_pos != std::string::npos) {
            line = line.substr(0, comment_pos);
        }
        accumulated += " " + line;
        if (line.find(';') != std::string::npos) {
            total_output << ExecuteSQL(accumulated, username) << "\n";
            accumulated.clear();
        }
    }
    if (!accumulated.empty() && accumulated.find_first_not_of(" \t\r\n") != std::string::npos) {
        total_output << ExecuteSQL(accumulated, username) << "\n";
    }
    return total_output.str();
}