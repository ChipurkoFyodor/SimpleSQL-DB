#ifndef SESSION_HPP
#define SESSION_HPP

#include "Database.hpp"
#include "DataCatalog.hpp"

#include <memory>
#include <string>
#include <vector>

class Session {
   public:
    explicit Session(DataCatalog* info);
    bool Login(const std::string& username, const std::string& password);
    void SelectDB(std::shared_ptr<Database> db);
    std::vector<std::shared_ptr<Database>> GetAllAvailableDBNamed(const std::string& table_name);
    std::string ExecuteSQL(const std::string& sql);

   private:
    std::string name_;
    DataCatalog* all_info_;
    std::shared_ptr<Database> current_bd_;
};


#endif