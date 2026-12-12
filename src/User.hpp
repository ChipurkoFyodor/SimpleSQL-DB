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
    User(const std::string& username, const std::string& password);
    virtual ~User() noexcept = default;

    [[nodiscard]] const std::string& GetUsername() const noexcept;
    [[nodiscard]] bool CheckPassword(const std::string& password) const noexcept;

    [[nodiscard]] virtual bool CanRead() const noexcept = 0;
    [[nodiscard]] virtual bool CanWrite() const noexcept = 0;
    [[nodiscard]] virtual bool CanManageUsers() const noexcept = 0;
    [[nodiscard]] virtual std::string GetRole() const = 0;
};

/**
 * @brief Пользователь с правами только на чтение (SELECT).
 */
class ReadOnlyUser : public User {
public:
    ReadOnlyUser(const std::string& username, const std::string& password);
    [[nodiscard]] bool CanRead() const noexcept override;
    [[nodiscard]] bool CanWrite() const noexcept override;
    [[nodiscard]] bool CanManageUsers() const noexcept override;
    [[nodiscard]] std::string GetRole() const override;
};

/**
 * @brief Администратор с полными правами доступа (DDL, DML, управление
 * пользователями).
 */
class AdminUser : public User {
public:
    AdminUser(const std::string& username, const std::string& password);
    [[nodiscard]] bool CanRead() const noexcept override;
    [[nodiscard]] bool CanWrite() const noexcept override;
    [[nodiscard]] bool CanManageUsers() const noexcept override;
    [[nodiscard]] std::string GetRole() const override;
};

#endif