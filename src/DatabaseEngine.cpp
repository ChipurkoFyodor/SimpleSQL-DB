#include "DatabaseEngine.hpp"

#include "BinaryIO.hpp"
#include "Logger.hpp"
#include "SQLCommand.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
std::string CurrentTimestamp() {
    return std::format(
        "{:%Y-%m-%d %H:%M:%S}",
        std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
}

std::string NormalizeName(std::string s) {
    std::ranges::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return s;
}
}  // namespace

DatabaseEngine::DatabaseEngine() {
    Logger::Init("INFO", false);
    Reset();
}

DatabaseEngine& DatabaseEngine::GetInstance() {
    static DatabaseEngine instance;
    return instance;
}

void DatabaseEngine::Reset() {
    tables_.clear();
    users_.clear();
    history_.Clear();

    auto admin = std::make_shared<AdminUser>("admin", "1234");
    auto guest = std::make_shared<ReadOnlyUser>("guest", "guest");
    users_["admin"] = admin;
    users_["guest"] = guest;
    current_user_ = admin;
}

bool DatabaseEngine::Login(const std::string& username, const std::string& password) {
    auto it = users_.find(username);
    if (it != users_.end() && it->second->CheckPassword(password)) {
        current_user_ = it->second;
        spdlog::info("User '{}' logged in with role {}", username, current_user_->GetRole());
        return true;
    }
    spdlog::warn("Failed login attempt for user '{}'", username);
    return false;
}

void DatabaseEngine::AddUser(
    const std::string& username, const std::string& password, bool is_admin) {
    if (!current_user_ || !current_user_->CanManageUsers()) {
        spdlog::warn(
            "Unauthorized attempt to add user by '{}'",
            current_user_ ? current_user_->GetUsername() : "none");
        throw std::runtime_error("Access denied: ADMIN role required to manage users");
    }
    if (is_admin) {
        users_[username] = std::make_shared<AdminUser>(username, password);
    } else {
        users_[username] = std::make_shared<ReadOnlyUser>(username, password);
    }
    spdlog::info("User '{}' created (Admin: {})", username, is_admin);
}

void DatabaseEngine::ChangeUserRole(const std::string& username, bool make_admin) {
    if (!current_user_ || !current_user_->CanManageUsers()) {
        spdlog::warn(
            "Unauthorized attempt to change role by '{}'",
            current_user_ ? current_user_->GetUsername() : "none");
        throw std::runtime_error("Access denied: ADMIN role required to change user privileges");
    }
    auto it = users_.find(username);
    if (it == users_.end()) {
        throw std::runtime_error("User not found: " + username);
    }
    users_[username] = it->second->WithRole(make_admin);
    if (current_user_->GetUsername() == username) {
        current_user_ = users_[username];
    }
    spdlog::info("Role for user '{}' changed to {}", username, users_[username]->GetRole());
}

std::shared_ptr<User> DatabaseEngine::GetCurrentUser() const noexcept {
    return current_user_;
}

std::vector<std::shared_ptr<User>> DatabaseEngine::GetAllUsers() const {
    std::vector<std::shared_ptr<User>> res;
    res.reserve(res.size() + users_.size());
    for (const auto& kv : users_) {
        res.push_back(kv.second);
    }
    return res;
}

std::string DatabaseEngine::ExecuteSQL(const std::string& sql) {
    if (!current_user_) {
        spdlog::warn("Attempt to Execute SQL without active user session");
        throw std::runtime_error("Authentication required");
    }

    try {
        auto cmd = SQLParser::Parse(sql);

        if (cmd->IsMutating() && !current_user_->CanWrite()) {
            spdlog::warn(
                "Access denied for ReadOnlyUser '{}' on query: {}", current_user_->GetUsername(),
                sql);
            throw std::runtime_error(
                "Access denied: user '" + current_user_->GetUsername() +
                "' has READ_ONLY privileges");
        }

        TransactionRecord record;
        record.timestamp = CurrentTimestamp();
        record.username = current_user_->GetUsername();
        record.query = sql;
        record.is_mutating = cmd->IsMutating();
        if (cmd->IsMutating()) {
            record.snapshot_before = tables_;
        }

        std::string output = cmd->Execute(*this);
        history_.PushBack(record);
        spdlog::info("Executed SQL by '{}': {}", current_user_->GetUsername(), sql);
        return output;
    } catch (const std::exception& ex) {
        spdlog::error("SQL execution error: {}", ex.what());
        throw;
    }
}

std::string DatabaseEngine::ExecuteScript(const std::string& filepath) {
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
            total_output << ExecuteSQL(accumulated) << "\n";
            accumulated.clear();
        }
    }
    if (!accumulated.empty() && accumulated.find_first_not_of(" \t\r\n") != std::string::npos) {
        total_output << ExecuteSQL(accumulated) << "\n";
    }
    return total_output.str();
}

void DatabaseEngine::CreateTable(const std::string& name, const std::vector<Column>& columns) {
    std::string key = NormalizeName(name);
    if (tables_.contains(key)) {
        throw std::runtime_error("Table already exists: " + name);
    }
    tables_[key] = Table(name, columns);
}

void DatabaseEngine::DropTable(const std::string& name) {
    const std::string key = NormalizeName(name);
    if (tables_.erase(key) == 0) {
        throw std::runtime_error("Table does not exist: " + name);
    }
}

Table& DatabaseEngine::GetTable(const std::string& name) {
    const std::string key = NormalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

const Table& DatabaseEngine::GetTable(const std::string& name) const {
    const std::string key = NormalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

std::vector<std::string> DatabaseEngine::ListTables() const {
    std::vector<std::string> names;
    names.reserve(tables_.size());
    for (const auto& kv : tables_) {
        names.push_back(kv.second.GetName());
    }
    return names;
}

void DatabaseEngine::SaveBinaryDump(const std::string& filepath) const {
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

void DatabaseEngine::LoadBinaryDump(const std::string& filepath) {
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

void DatabaseEngine::ExportTableCSV(
    const std::string& table_name, const std::string& filepath) const {
    if (filepath.ends_with(".csv")) {
        GetTable(table_name).ExportToCSV(filepath);
        spdlog::info("Exported table '{}' to CSV: {}", table_name, filepath);
    } else {
        GetTable(table_name).ExportToCSV(filepath + ".csv");
        spdlog::info("Exported table '{}' to CSV: {}", table_name, filepath + ".csv");
    }
}

void DatabaseEngine::ImportTableCSV(const std::string& table_name, const std::string& filepath) {
    if (!current_user_->CanWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot import CSV");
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

const MyList<TransactionRecord>& DatabaseEngine::GetHistory() const noexcept {
    return history_;
}

void DatabaseEngine::ClearHistory() {
    history_.Clear();
    spdlog::info("Transaction history cleared");
}

bool DatabaseEngine::UndoLastOperation() {
    if (!current_user_->CanWrite()) {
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