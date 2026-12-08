#ifndef USER_HPP_SRC
#define USER_HPP_SRC

#include <string>

/**
 * @brief Базовый абстрактный класс пользователя СУБД.
 */
class User {
protected:
  std::string username_;
  std::string password_;

public:
  User(const std::string &username, const std::string &password);
  virtual ~User() = default;

  const std::string &getUsername() const;
  bool checkPassword(const std::string &password) const;

  virtual bool canRead() const = 0;
  virtual bool canWrite() const = 0;
  virtual bool canManageUsers() const = 0;
  virtual std::string getRole() const = 0;
};

/**
 * @brief Пользователь с правами только на чтение (SELECT).
 */
class ReadOnlyUser : public User {
public:
  ReadOnlyUser(const std::string &username, const std::string &password);
  bool canRead() const override;
  bool canWrite() const override;
  bool canManageUsers() const override;
  std::string getRole() const override;
};

/**
 * @brief Администратор с полными правами доступа (DDL, DML, управление
 * пользователями).
 */
class AdminUser : public User {
public:
  AdminUser(const std::string &username, const std::string &password);
  bool canRead() const override;
  bool canWrite() const override;
  bool canManageUsers() const override;
  std::string getRole() const override;
};

#endif