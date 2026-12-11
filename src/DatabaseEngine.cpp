#include "DatabaseEngine.hpp"
#include "SQLCommand.hpp"
#include "Logger.hpp"
#include <fstream>
#include <sstream>
#include <ctime>
#include <algorithm>
#include <stdexcept>

namespace {
std::string currentTimestamp() {
    std::time_t now = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    return std::string(buf);
}

std::string normalizeName(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::toupper);
    return s;
}
} // namespace

DatabaseEngine::DatabaseEngine() {
    Logger::init("INFO", false);
    reset();
}

DatabaseEngine& DatabaseEngine::getInstance() {
    static DatabaseEngine instance;
    return instance;
}

void DatabaseEngine::reset() {
    tables_.clear();
    users_.clear();
    history_.clear();

    auto admin = std::make_shared<AdminUser>("admin", "1234");
    auto guest = std::make_shared<ReadOnlyUser>("guest", "guest");
    users_["admin"] = admin;
    users_["guest"] = guest;
    currentUser_ = admin;
}

bool DatabaseEngine::login(const std::string& username, const std::string& password) {
    auto it = users_.find(username);
    if (it != users_.end() && it->second->checkPassword(password)) {
        currentUser_ = it->second;
        spdlog::info("User '{}' logged in with role {}", username, currentUser_->getRole());
        return true;
    }
    spdlog::warn("Failed login attempt for user '{}'", username);
    return false;
}

void DatabaseEngine::addUser(const std::string& username, const std::string& password, bool isAdmin) {
    if (!currentUser_ || !currentUser_->canManageUsers()) {
        spdlog::warn("Unauthorized attempt to add user by '{}'", currentUser_ ? currentUser_->getUsername() : "none");
        throw std::runtime_error("Access denied: ADMIN role required to manage users");
    }
    if (isAdmin) {
        users_[username] = std::make_shared<AdminUser>(username, password);
    } else {
        users_[username] = std::make_shared<ReadOnlyUser>(username, password);
    }
    spdlog::info("User '{}' created (Admin: {})", username, isAdmin);
}

void DatabaseEngine::changeUserRole(const std::string& username, bool makeAdmin) {
    if (!currentUser_ || !currentUser_->canManageUsers()) {
        spdlog::warn("Unauthorized attempt to change role by '{}'", currentUser_ ? currentUser_->getUsername() : "none");
        throw std::runtime_error("Access denied: ADMIN role required to change user privileges");
    }
    auto it = users_.find(username);
    if (it == users_.end()) {
        throw std::runtime_error("User not found: " + username);
    }
    // Сохраняем старый объект или пересоздаём с паролем по умолчанию "1234", если меняем роль
    if (makeAdmin) {
        users_[username] = std::make_shared<AdminUser>(username, "1234");
    } else {
        users_[username] = std::make_shared<ReadOnlyUser>(username, "1234");
    }
    if (currentUser_->getUsername() == username) {
        currentUser_ = users_[username];
    }
    spdlog::info("Role for user '{}' changed to {}", username, users_[username]->getRole());
}

std::shared_ptr<User> DatabaseEngine::getCurrentUser() const {
    return currentUser_;
}

std::vector<std::shared_ptr<User>> DatabaseEngine::getAllUsers() const {
    std::vector<std::shared_ptr<User>> res;
    for (const auto& kv : users_) {
        res.push_back(kv.second);
    }
    return res;
}

std::string DatabaseEngine::executeSQL(const std::string& sql) {
    if (!currentUser_) {
        spdlog::warn("Attempt to execute SQL without active user session");
        throw std::runtime_error("Authentication required");
    }

    try {
        auto cmd = SQLParser::parse(sql);

        if (cmd->isMutating() && !currentUser_->canWrite()) {
            spdlog::warn("Access denied for ReadOnlyUser '{}' on query: {}", currentUser_->getUsername(), sql);
            throw std::runtime_error("Access denied: user '" + currentUser_->getUsername() + "' has READ_ONLY privileges");
        }

        TransactionRecord record;
        record.timestamp = currentTimestamp();
        record.username = currentUser_->getUsername();
        record.query = sql;
        record.isMutating = cmd->isMutating();
        if (cmd->isMutating()) {
            record.snapshotBefore = tables_;
        }

        std::string output = cmd->execute(*this);
        history_.push_back(record);
        spdlog::info("Executed SQL by '{}': {}", currentUser_->getUsername(), sql);
        return output;
    } catch (const std::exception& ex) {
        spdlog::error("SQL execution error: {}", ex.what());
        throw;
    }
}

std::string DatabaseEngine::executeScript(const std::string& filepath) {
    std::ifstream in(filepath);
    if (!in.is_open()) {
        spdlog::error("Failed to open SQL script file: {}", filepath);
        throw std::runtime_error("Cannot open script file: " + filepath);
    }

    std::ostringstream totalOutput;
    std::string line;
    std::string accumulated;
    while (std::getline(in, line)) {
        auto commentPos = line.find("--");
        if (commentPos != std::string::npos) {
            line = line.substr(0, commentPos);
        }
        accumulated += " " + line;
        if (line.find(';') != std::string::npos) {
            totalOutput << executeSQL(accumulated) << "\n";
            accumulated.clear();
        }
    }
    if (!accumulated.empty() && accumulated.find_first_not_of(" \t\r\n") != std::string::npos) {
        totalOutput << executeSQL(accumulated) << "\n";
    }
    return totalOutput.str();
}

void DatabaseEngine::createTable(const std::string& name, const std::vector<Column>& columns) {
    std::string key = normalizeName(name);
    if (tables_.count(key) > 0) {
        throw std::runtime_error("Table already exists: " + name);
    }
    tables_[key] = Table(name, columns);
}

void DatabaseEngine::dropTable(const std::string& name) {
    std::string key = normalizeName(name);
    if (tables_.erase(key) == 0) {
        throw std::runtime_error("Table does not exist: " + name);
    }
}

Table& DatabaseEngine::getTable(const std::string& name) {
    std::string key = normalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

const Table& DatabaseEngine::getTable(const std::string& name) const {
    std::string key = normalizeName(name);
    auto it = tables_.find(key);
    if (it == tables_.end()) {
        throw std::runtime_error("Table not found: " + name);
    }
    return it->second;
}

std::vector<std::string> DatabaseEngine::listTables() const {
    std::vector<std::string> names;
    for (const auto& kv : tables_) {
        names.push_back(kv.second.getName());
    }
    return names;
}

void DatabaseEngine::saveBinaryDump(const std::string& filepath) const {
    std::ofstream out(filepath, std::ios::binary);
    if (!out.is_open()) {
        spdlog::error("Cannot open binary file for writing: {}", filepath);
        throw std::runtime_error("Cannot open binary file for writing: " + filepath);
    }
    const char magic[4] = {'S', 'S', 'Q', 'L'};
    out.write(magic, 4);
    size_t count = tables_.size();
    out.write(reinterpret_cast<const char*>(&count), sizeof(count));
    for (const auto& kv : tables_) {
        kv.second.serialize(out);
    }
    spdlog::info("Database saved to binary dump: {}", filepath);
}

void DatabaseEngine::loadBinaryDump(const std::string& filepath) {
    std::ifstream in(filepath, std::ios::binary);
    if (!in.is_open()) {
        spdlog::error("Cannot open binary file for reading: {}", filepath);
        throw std::runtime_error("Cannot open binary file for reading: " + filepath);
    }
    char magic[4] = {0};
    in.read(magic, 4);
    if (std::string(magic, 4) != "SSQL") {
        throw std::runtime_error("Invalid binary database file format");
    }
    size_t count = 0;
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    tables_.clear();
    for (size_t i = 0; i < count; ++i) {
        Table t = Table::deserialize(in);
        tables_[normalizeName(t.getName())] = t;
    }
    spdlog::info("Database loaded from binary dump: {}", filepath);
}

void DatabaseEngine::exportTableCSV(const std::string& tableName, const std::string& filepath) const {
    getTable(tableName).exportToCSV(filepath);
    spdlog::info("Exported table '{}' to CSV: {}", tableName, filepath);
}

void DatabaseEngine::importTableCSV(const std::string& tableName, const std::string& filepath) {
    if (!currentUser_->canWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot import CSV");
    }
    std::string key = normalizeName(tableName);
    if (tables_.count(key) == 0) {
        tables_[key] = Table(tableName, {});
    }
    tables_[key].importFromCSV(filepath);
    spdlog::info("Imported table '{}' from CSV: {}", tableName, filepath);
}

const MyList<TransactionRecord>& DatabaseEngine::getHistory() const {
    return history_;
}

void DatabaseEngine::clearHistory() {
    history_.clear();
    spdlog::info("Transaction history cleared");
}

bool DatabaseEngine::undoLastOperation() {
    if (!currentUser_->canWrite()) {
        throw std::runtime_error("Access denied: READ_ONLY user cannot undo operations");
    }
    for (int i = static_cast<int>(history_.size()) - 1; i >= 0; --i) {
        const auto& rec = history_.get(static_cast<size_t>(i));
        if (rec.isMutating) {
            tables_ = rec.snapshotBefore;
            spdlog::info("Undid operation: {}", rec.query);
            history_.removeAt(static_cast<size_t>(i));
            return true;
        }
    }
    return false;
}