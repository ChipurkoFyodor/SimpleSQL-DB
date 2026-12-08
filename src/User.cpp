#include "User.hpp"

User::User(const std::string &username, const std::string &password)
    : username_(username), password_(password) {}

const std::string &User::getUsername() const { return username_; }

bool User::checkPassword(const std::string &password) const {
  return password_ == password;
}

ReadOnlyUser::ReadOnlyUser(const std::string &username,
                           const std::string &password)
    : User(username, password) {}

bool ReadOnlyUser::canRead() const { return true; }

bool ReadOnlyUser::canWrite() const { return false; }

bool ReadOnlyUser::canManageUsers() const { return false; }

std::string ReadOnlyUser::getRole() const { return "READ_ONLY"; }

AdminUser::AdminUser(const std::string &username, const std::string &password)
    : User(username, password) {}

bool AdminUser::canRead() const { return true; }
bool AdminUser::canWrite() const { return true; }
bool AdminUser::canManageUsers() const { return true; }
std::string AdminUser::getRole() const { return "ADMIN"; }