#include "User.hpp"

User::User(const std::string& username, const std::string& password)
    : username_(username), password_(password) {}

const std::string& User::GetUsername() const noexcept { return username_; }

bool User::CheckPassword(const std::string& password) const noexcept {
    return password_ == password;
}

ReadOnlyUser::ReadOnlyUser(const std::string& username, const std::string& password)
    : User(username, password) {}

bool ReadOnlyUser::CanRead() const noexcept { return true; }
bool ReadOnlyUser::CanWrite() const noexcept { return false; }
bool ReadOnlyUser::CanManageUsers() const noexcept { return false; }
std::string ReadOnlyUser::GetRole() const { return "READ_ONLY"; }

std::shared_ptr<User> ReadOnlyUser::WithRole(bool is_admin) const {
    if (is_admin) {
        return std::make_shared<AdminUser>(username_, password_);
    }
    return std::make_shared<ReadOnlyUser>(username_, password_);
}

AdminUser::AdminUser(const std::string& username, const std::string& password)
    : User(username, password) {}

bool AdminUser::CanRead() const noexcept { return true; }
bool AdminUser::CanWrite() const noexcept { return true; }
bool AdminUser::CanManageUsers() const noexcept { return true; }
std::string AdminUser::GetRole() const { return "ADMIN"; }

std::shared_ptr<User> AdminUser::WithRole(bool is_admin) const {
    if (is_admin) {
        return std::make_shared<AdminUser>(username_, password_);
    }
    return std::make_shared<ReadOnlyUser>(username_, password_);
}