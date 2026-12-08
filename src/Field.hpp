#ifndef FIELD_HPP_SRC
#define FIELD_HPP_SRC

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief Перечисление поддерживаемых типов полей таблицы.
 */
enum class FieldType : uint8_t {
    INTEGER = 1,
    STRING = 2,
    BLOB = 3
};

/**
 * @brief Базовый абстрактный класс поля записи БД.
 */
class Field {
public:
    virtual ~Field() = default;

    virtual FieldType getType() const = 0;
    virtual std::string toString() const = 0;
    virtual int toInt() const = 0;
    virtual double toDouble() const = 0;
    virtual std::shared_ptr<Field> clone() const = 0;

    virtual bool equals(const Field& other) const = 0;
    virtual bool lessThan(const Field& other) const = 0;

    virtual void serialize(std::ostream& out) const = 0;
    static std::shared_ptr<Field> deserialize(std::istream& in);

    static std::string typeToString(FieldType type);
    static FieldType stringToType(const std::string& str);
};


/**
 * @brief Поле для хранения целочисленных значений.
 */
class IntegerField : public Field {
   public:
    explicit IntegerField(int value = 0);
    FieldType getType() const override;
    std::string toString() const override;
    int toInt() const override;
    double toDouble() const override;
    std::shared_ptr<Field> clone() const override;
    bool equals(const Field& other) const override;
    bool lessThan(const Field& other) const override;
    void serialize(std::ostream& out) const override;
    
   private:
    int value_;
};


/**
 * @brief Поле для хранения строк фиксированной или произвольной длины.
 */
class StringField : public Field {
   public:
    explicit StringField(const std::string& value = "", size_t maxLength = 0);
    FieldType getType() const override;
    std::string toString() const override;
    int toInt() const override;
    double toDouble() const override;
    std::shared_ptr<Field> clone() const override;
    bool equals(const Field& other) const override;
    bool lessThan(const Field& other) const override;
    void serialize(std::ostream& out) const override;

   private:
    std::string value_;
    size_t maxLength_;
};

/**
 * @brief Поле для хранения бинарных объектов (BLOB) или путей к файлам.
 */
class BlobField : public Field {
   public:
    explicit BlobField(const std::string& rawOrPath = "");
    explicit BlobField(const std::vector<uint8_t>& bytes);
    FieldType getType() const override;
    std::string toString() const override;
    int toInt() const override;
    double toDouble() const override;
    std::shared_ptr<Field> clone() const override;
    bool equals(const Field& other) const override;
    bool lessThan(const Field& other) const override;
    void serialize(std::ostream& out) const override;
    const std::vector<uint8_t>& getBytes() const;

   private:
    std::vector<uint8_t> data_;
};

#endif