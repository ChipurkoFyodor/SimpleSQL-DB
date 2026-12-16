#include "User.hpp"

User::User(std::string username, std::string password)
: username_(std::move(username)), password_(std::move(password)) {}

const std::string& User::GetUsername() const noexcept { return username_; }

bool User::CheckPassword(const std::string& password) const noexcept {
    return password_ == password;
}

std::shared_ptr<User> User::WithRole(bool is_admin) const {
    if (is_admin) {
        return std::make_shared<AdminUser>(username_, password_);
    }
    return std::make_shared<ReadOnlyUser>(username_, password_);
}

ReadOnlyUser::ReadOnlyUser(const std::string& username, const std::string& password)
    : User(username, password) {}

bool ReadOnlyUser::CanRead() const noexcept { return true; }
bool ReadOnlyUser::CanWrite() const noexcept { return false; }
bool ReadOnlyUser::CanManageUsers() const noexcept { return false; }
std::string ReadOnlyUser::GetRole() const { return "READ_ONLY"; }


AdminUser::AdminUser(const std::string& username, const std::string& password)
    : User(username, password) {}

bool AdminUser::CanRead() const noexcept { return true; }
bool AdminUser::CanWrite() const noexcept { return true; }
bool AdminUser::CanManageUsers() const noexcept { return true; }
std::string AdminUser::GetRole() const { return "ADMIN"; }