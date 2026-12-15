#ifndef FIELD_HPP_SRC
#define FIELD_HPP_SRC

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief Перечисление поддерживаемых типов полей таблицы.
 */
enum class FieldType : uint8_t { INTEGER = 1, STRING = 2, BLOB = 3 };

/**
 * @brief Базовый абстрактный класс поля записи БД.
 */
class Field {
   public:
    Field() noexcept = default;
    virtual ~Field() noexcept = default;

    [[nodiscard]] virtual FieldType GetType() const noexcept = 0;
    [[nodiscard]] virtual std::string ToString() const = 0;
    [[nodiscard]] virtual int ToInt() const noexcept = 0;
    [[nodiscard]] virtual double ToDouble() const noexcept = 0;
    [[nodiscard]] virtual std::shared_ptr<Field> Clone() const = 0;

    [[nodiscard]] virtual bool Equals(const Field& other) const = 0;
    [[nodiscard]] virtual bool LessThan(const Field& other) const = 0;

    virtual void Serialize(std::ostream& out) const = 0;
    [[nodiscard]] static std::shared_ptr<Field> Deserialize(std::istream& in);

    [[nodiscard]] static std::string TypeToString(FieldType type);
    [[nodiscard]] static FieldType StringToType(const std::string& str);

   protected:
    Field(const Field&) noexcept = default;
    Field& operator=(const Field&) noexcept = default;
    Field(Field&&) noexcept = default;
    Field& operator=(Field&&) noexcept = default;
};

/**
 * @brief Поле для хранения целочисленных значений.
 */
class IntegerField : public Field {
   public:
    explicit IntegerField(int value = 0) noexcept;
    [[nodiscard]] FieldType GetType() const noexcept override;
    [[nodiscard]] std::string ToString() const override;
    [[nodiscard]] int ToInt() const noexcept override;
    [[nodiscard]] double ToDouble() const noexcept override;
    [[nodiscard]] std::shared_ptr<Field> Clone() const override;
    [[nodiscard]] bool Equals(const Field& other) const override;
    [[nodiscard]] bool LessThan(const Field& other) const override;
    void Serialize(std::ostream& out) const override;

   private:
    int value_;
};

/**
 * @brief Поле для хранения строк фиксированной или произвольной длины.
 */
class StringField : public Field {
   public:
    explicit StringField(const std::string& value = "", size_t max_length = 0);
    explicit StringField(std::string&& value, size_t max_length = 0);
    [[nodiscard]] FieldType GetType() const noexcept override;
    [[nodiscard]] std::string ToString() const override;
    [[nodiscard]] int ToInt() const noexcept override;
    [[nodiscard]] double ToDouble() const noexcept override;
    [[nodiscard]] std::shared_ptr<Field> Clone() const override;
    [[nodiscard]] bool Equals(const Field& other) const override;
    [[nodiscard]] bool LessThan(const Field& other) const override;
    void Serialize(std::ostream& out) const override;

   private:
    std::string value_;
    size_t max_length_;
};

/**
 * @brief Поле для хранения бинарных объектов (BLOB) или путей к файлам.
 */
class BlobField : public Field {
   public:
    explicit BlobField(const std::string& raw_or_path = "");
    explicit BlobField(const std::vector<uint8_t>& bytes);
    [[nodiscard]] FieldType GetType() const noexcept override;
    [[nodiscard]] std::string ToString() const override;
    [[nodiscard]] int ToInt() const noexcept override;
    [[nodiscard]] double ToDouble() const noexcept override;
    [[nodiscard]] std::shared_ptr<Field> Clone() const override;
    [[nodiscard]] bool Equals(const Field& other) const override;
    [[nodiscard]] bool LessThan(const Field& other) const override;
    void Serialize(std::ostream& out) const override;
    [[nodiscard]] const std::vector<uint8_t>& GetBytes() const noexcept;

   private:
    std::vector<uint8_t> data_;
};

#endif