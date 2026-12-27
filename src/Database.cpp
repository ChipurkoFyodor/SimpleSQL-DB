#include "Database.hpp"

#include "BinaryIO.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <spdlog/spdlog.h>
#include <stdexcept>
#include <utility>

namespace {
std::string NormalizeName(std::string s) {
    std::ranges::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return s;
}
}  // namespace

void Database::CreateTable(const std::string& name, const std::vector<Column>& columns) {
    std::string key = NormalizeName(name);
    if (tables_.contains(key)) {
        throw std::runtime_error("Table already exists: " + name);
    }
    tables_[key] = Table(name, columns);
}

void Database::DropTable(const std::string& name) {
    const std::string key = NormalizeName(name);
    if (tables_.erase(key) == 0) {
        throw std::runtime_error("Table does not exist: " + name);
    }
}

Table& Database::GetTable(const std::string& name) {
    const std::string key = NormalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

const Table& Database::GetTable(const std::string& name) const {
    const std::string key = NormalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

std::vector<std::string> Database::ListTables() const {
    std::vector<std::string> names;
    names.reserve(tables_.size());
    for (const auto& kv : tables_) {
        names.push_back(kv.second.GetName());
    }
    return names;
}

std::map<std::string, Table>& Database::GetTables() {
    return tables_;
}

void Database::SaveBinaryDump(const std::string& filepath) const {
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

void Database::LoadBinaryDump(const std::string& filepath) {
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
    const std::string& table_name, const std::string& filepath) const {
    if (filepath.ends_with(".csv")) {
        GetTable(table_name).ExportToCSV(filepath);
        spdlog::info("Exported table '{}' to CSV: {}", table_name, filepath);
    } else {
        GetTable(table_name).ExportToCSV(filepath + ".csv");
        spdlog::info("Exported table '{}' to CSV: {}", table_name, filepath + ".csv");
    }
}

void Database::ImportTableCSV(const std::string& table_name, const std::string& filepath) {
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

MyList<TransactionRecord>& Database::GetHistory() noexcept {
    return history_;
}

void Database::ClearHistory() {
    history_.Clear();
    spdlog::info("Transaction history cleared");
}

bool Database::UndoLastOperation() {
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