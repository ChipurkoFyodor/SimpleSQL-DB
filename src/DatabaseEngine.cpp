#include "DatabaseEngine.hpp"

#include "Database.hpp"
#include "Logger.hpp"
#include "SQLCommand.hpp"

#include <algorithm>
#include <chrono>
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

std::string DatabaseEngine::ExecuteSQL(Database& db, const std::string& sql) {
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
            record.snapshot_before = db.GetTables();
        }

        std::string output = cmd->Execute(db);
        db.GetHistory().PushBack(record);
        spdlog::info("Executed SQL by '{}': {}", current_user_->GetUsername(), sql);
        return output;
    } catch (const std::exception& ex) {
        spdlog::error("SQL execution error: {}", ex.what());
        throw;
    }
}

std::string DatabaseEngine::ExecuteScript(Database& db, const std::string& filepath) {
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
            total_output << ExecuteSQL(db, accumulated) << "\n";
            accumulated.clear();
        }
    }
    if (!accumulated.empty() && accumulated.find_first_not_of(" \t\r\n") != std::string::npos) {
        total_output << ExecuteSQL(db, accumulated) << "\n";
    }
    return total_output.str();
}

void DatabaseEngine::CreateTable(Database& db, const std::string& name, const std::vector<Column>& columns) {
    if (!current_user_->CanWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot create tables");
    }
    db.CreateTable(name, columns);
}

void DatabaseEngine::DropTable(Database& db, const std::string& name) {
    if (!current_user_->CanWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot drop tables");
    }
    db.DropTable(name);
}

Table& DatabaseEngine::GetTable(Database& db, const std::string& name) {
    return db.GetTable(name);
}

const Table& DatabaseEngine::GetTable(const Database& db, const std::string& name) const {
    return db.GetTable(name);
}

std::vector<std::string> DatabaseEngine::ListTables(const Database& db) const {
    return db.ListTables();
}

void DatabaseEngine::SaveBinaryDump(const Database& db, const std::string& filepath) const {
    db.SaveBinaryDump(filepath);
}

void DatabaseEngine::LoadBinaryDump(Database& db, const std::string& filepath) {
    if (!current_user_->CanWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot load binary dumps");
    }
    db.LoadBinaryDump(filepath);
}

void DatabaseEngine::ExportTableCSV(
    const Database& db, const std::string& table_name, const std::string& filepath) const {
    db.ExportTableCSV(table_name, filepath);
}

void DatabaseEngine::ImportTableCSV(
    Database& db, const std::string& table_name, const std::string& filepath) {
    if (!current_user_->CanWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot import tables");
    }
    db.ImportTableCSV(table_name, filepath);
}

const MyList<TransactionRecord>& DatabaseEngine::GetHistory(Database& db) const noexcept {
    return db.GetHistory();
}

void DatabaseEngine::ClearHistory(Database& db) {
    if (!current_user_->CanWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot clear histories");
    }
    db.ClearHistory();
}

bool DatabaseEngine::UndoLastOperation(Database& db) {
    if (!current_user_->CanWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot undo operations");
    }
    return db.UndoLastOperation();
}