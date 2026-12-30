#include "Session.hpp"
#include "DataCatalog.hpp"

Session::Session(DataCatalog* info) : all_info_(info) {
}

bool Session::Login(const std::string& username, const std::string& password) {
    if (all_info_->Login(username, password)) {
        name_ = username;
        return true;
    }
    return false;
}

std::vector<std::shared_ptr<Database>> Session::GetAllAvailableDBNamed(const std::string& table_name) {
    return all_info_->GetDB(name_, table_name);
}

void Session::SelectDB(std::shared_ptr<Database> db) {
    current_bd_ = std::move(db);
}