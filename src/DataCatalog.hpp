#ifndef DATA_CATALOG_HPP
#define DATA_CATALOG_HPP

#include "Database.hpp"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class DataCatalog {
   public:
   DataCatalog();
    explicit DataCatalog(std::string file_path);
    ~DataCatalog();
    DataCatalog(const DataCatalog&) = delete;
    DataCatalog(DataCatalog&&) = delete;
    DataCatalog& operator=(const DataCatalog&) = delete;
    DataCatalog& operator=(DataCatalog&&) = delete;
    void Save(const std::string& file_path = "") const;

    /**
     * @brief  Задает, будет ли сохраняться каталог автоматически при вызове деструктора (по умолчанию будет)
     */
    void ChangeMode(bool mode);

    bool Login(const std::string& username, const std::string& password) const;

    bool AddUser(const std::string& username, const std::string& password);

    void AddTable(const std::string& table_name, const std::string& file_path, 
        std::unordered_map<std::string, Role> users, std::weak_ptr<Database> db);

    std::vector<std::shared_ptr<Database>> GetDB(const std::string& username, const std::string& table_name);

   private:
    class DBInfo;

    std::unordered_map<std::string, std::string> all_users_;
    // --- по названию таблицы хранит её расположение на диске и либо weak_ptr на базу данных, либо роли всех её пользователей ---
    std::unordered_multimap<std::string, DBInfo> all_tables_;
    std::string file_path_;
    //  --- автоматически сохранять весь каталог при вызове деструктора ---
    bool save_mode_ = true;
};

#endif