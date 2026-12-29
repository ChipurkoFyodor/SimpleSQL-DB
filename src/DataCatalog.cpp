#include "DataCatalog.hpp"

#include "BinaryIO.hpp"
#include "Database.hpp"
#include "spdlog/spdlog.h"

#include <cstdint>
#include <fstream>
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class DataCatalog::DBInfo {
   private:
    std::string file_path_;
    std::unordered_map<std::string, Role> users_;
    std::weak_ptr<Database> db_;
   public:
    void Serialize(std::ostream& out) const;
    void Deserialize(std::istream& in);
    friend class DataCatalog;
};

void DataCatalog::DBInfo::Serialize(std::ostream& out) const {
    Write(out, file_path_);
    Write<uint64_t>(out, users_.size());
    for (const auto& [str, role] : users_) {
        Write(out, str);
        Write(out, role);
    }
}

void DataCatalog::DBInfo::Deserialize(std::istream& in) {
    Read(in, &file_path_);
    uint64_t users_size = 0ULL;
    Read<uint64_t>(in, &users_size);
    for (uint64_t i = 0; i < users_size; ++i) {
        std::string str;
        Role role = Role::kNone;
        Read(in, &str);
        Read(in, &role);
        users_.emplace(std::move(str), role);
    }
}

DataCatalog::DataCatalog() : file_path_("base_DataCatalog") {
}

DataCatalog::DataCatalog(std::string file_path) : file_path_(std::move(file_path)) {
    std::ifstream in(file_path_, std::ios::binary);
    uint64_t count_users = 0ULL;
    Read<uint64_t>(in, &count_users);
    for (uint64_t i = 0; i < count_users; ++i) {
        std::string username;
        std::string password;
        Read(in, &username);
        Read(in, &password);
        all_users_[username] = password;
    }
    uint64_t count_tables = 0ULL;
    Read<uint64_t>(in, &count_tables);
    for (uint64_t i = 0; i < count_tables; ++i) {
        std::string table_name;
        DBInfo current;
        Read(in, &table_name);
        current.Deserialize(in);
        all_tables_.emplace(table_name, current);
    }
}

DataCatalog::~DataCatalog() {
    if (save_mode_) {
        try {
            Save("_copy_before_delete" + file_path_);
        } catch(...){
            spdlog::warn("Error saving data catalog with path {} during deleting", file_path_);
        }
    }
}

void DataCatalog::ChangeMode(bool mode) {
    save_mode_ = mode;
}

void DataCatalog::Save(const std::string& file_path) const {
    const std::string& path = file_path == "" ? file_path_ : file_path;
    std::ofstream out;
    out.open(path, std::ios::binary);
    Write<uint64_t>(out, all_users_.size());
    for (const auto& [username, password] : all_users_) {
        Write(out, username);
        Write(out, password);
    }
    Write<uint64_t>(out, all_tables_.size());
    for (const auto& [table_name, dbinf] : all_tables_) {
        Write(out, table_name);
        dbinf.Serialize(out);
    }
}

bool DataCatalog::Login(const std::string& username, const std::string& password) const {
    auto it = all_users_.find(username);
    return it != all_users_.end() && it->second == password;
}

std::vector<std::shared_ptr<Database>> DataCatalog::GetDB(const std::string& username, const std::string& table_name) {
    auto p_it = all_tables_.equal_range(table_name);
    std::vector<std::shared_ptr<Database>> ans;
    for (auto it = p_it.first; it != p_it.second; ++it) {
        if (it->second.users_.contains(username)) {
            auto ptr = it->second.db_.lock();
            if (!ptr) {
                // Используем new вместо make_shared, чтобы память объекта освободилась сразу
                // после обнуления shared_ptr, не дожидаясь удаления всех weak_ptr.
                ptr = std::shared_ptr<Database>(new Database()); // NOLINT(modernize-make-shared)
                ptr->LoadBinaryDump(it->second.file_path_);
                it->second.db_ = ptr;
            }
            ans.emplace_back(std::move(ptr));
        }
    }
    return ans;
}

bool DataCatalog::AddUser(const std::string& username, const std::string& password) {
    if (all_users_.contains(username)) {
        return false;
    }
    all_users_[username] = password;
    return true;
}

void DataCatalog::AddTable(const std::string& table_name, const std::string& file_path, 
        std::unordered_map<std::string, Role> users, std::weak_ptr<Database> db) {
            DBInfo dbi;
            dbi.users_ = std::move(users);
            dbi.db_ = std::move(db);
            dbi.file_path_ = file_path;
            all_tables_.emplace(table_name, std::move(dbi));
        }