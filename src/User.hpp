#ifndef USER_HPP_SRC
#define USER_HPP_SRC

#include <memory>
#include <string>

/**
 * @brief Базовый абстрактный класс пользователя СУБД.
 */
class User {
protected:
    std::string username_;
    std::string password_;

public:
    /**
     * @brief Конструктор пользователя.
     * @param username Логин пользователя.
     * @param password Пароль пользователя.
     */
    User(const std::string& username, const std::string& password);
    virtual ~User() noexcept = default;

    /**
     * @brief Возвращает имя пользователя.
     */
    [[nodiscard]] const std::string& GetUsername() const noexcept;

    /**
     * @brief Проверяет совпадение пароля.
     */
    [[nodiscard]] bool CheckPassword(const std::string& password) const noexcept;

    /**
     * @brief Проверяет наличие прав на чтение (SELECT).
     */
    [[nodiscard]] virtual bool CanRead() const noexcept = 0;

    /**
     * @brief Проверяет наличие прав на запись/изменение схемы (DML/DDL).
     */
    [[nodiscard]] virtual bool CanWrite() const noexcept = 0;

    /**
     * @brief Проверяет наличие прав администратора на управление пользователями.
     */
    [[nodiscard]] virtual bool CanManageUsers() const noexcept = 0;

    /**
     * @brief Возвращает строковое название роли пользователя.
     */
    [[nodiscard]] virtual std::string GetRole() const = 0;

    /**
     * @brief Создаёт копию пользователя с новой ролью и сохранением пароля.
     */
    [[nodiscard]] virtual std::shared_ptr<User> WithRole(bool is_admin) const = 0;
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
    [[nodiscard]] std::shared_ptr<User> WithRole(bool is_admin) const override;
};

/**
 * @brief Администратор с полными правами доступа (DDL, DML, управление пользователями).
 */
class AdminUser : public User {
public:
    AdminUser(const std::string& username, const std::string& password);
    [[nodiscard]] bool CanRead() const noexcept override;
    [[nodiscard]] bool CanWrite() const noexcept override;
    [[nodiscard]] bool CanManageUsers() const noexcept override;
    [[nodiscard]] std::string GetRole() const override;
    [[nodiscard]] std::shared_ptr<User> WithRole(bool is_admin) const override;
};

#endif