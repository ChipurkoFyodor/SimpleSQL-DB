#include "Field.hpp"

#include <algorithm>
#include <stdexcept>

std::string Field::typeToString(FieldType type) {
    switch (type) {
        case FieldType::INTEGER: return "INT";
        case FieldType::STRING:  return "TEXT";
        case FieldType::BLOB:    return "BLOB";
    }
    return "UNKNOWN";
}

FieldType Field::stringToType(const std::string& str) {
    std::string up = str;
    std::transform(up.begin(), up.end(), up.begin(), ::toupper);
    if (up == "INT" || up == "INTEGER") return FieldType::INTEGER;
    if (up == "TEXT" || up == "STRING" || up == "VARCHAR") return FieldType::STRING;
    if (up == "BLOB") return FieldType::BLOB;
    throw std::invalid_argument("Unknown field type: " + str);
}

std::shared_ptr<Field> Field::deserialize(std::istream& in) {
    uint8_t rawType = 0;
    in.read(reinterpret_cast<char*>(&rawType), sizeof(rawType));
    FieldType type = static_cast<FieldType>(rawType);

    if (type == FieldType::INTEGER) {
        int val = 0;
        in.read(reinterpret_cast<char*>(&val), sizeof(val));
        return std::make_shared<IntegerField>(val);
    } else if (type == FieldType::STRING) {
        size_t len = 0;
        in.read(reinterpret_cast<char*>(&len), sizeof(len));
        std::string s(len, '\0');
        in.read(&s[0], len);
        return std::make_shared<StringField>(s);
    } else if (type == FieldType::BLOB) {
        size_t len = 0;
        in.read(reinterpret_cast<char*>(&len), sizeof(len));
        std::vector<uint8_t> bytes(len);
        if (len > 0) {
            in.read(reinterpret_cast<char*>(bytes.data()), len);
        }
        return std::make_shared<BlobField>(bytes);
    }
    throw std::runtime_error("Corrupted binary stream while reading Field");
}

// --- IntegerField ---
IntegerField::IntegerField(int value) : value_(value) {
}

FieldType IntegerField::getType() const {
    return FieldType::INTEGER;
}

std::string IntegerField::toString() const {
    return std::to_string(value_);
}

int IntegerField::toInt() const {
    return value_;
}

double IntegerField::toDouble() const {
    return static_cast<double>(value_);
}

std::shared_ptr<Field> IntegerField::clone() const {
    return std::make_shared<IntegerField>(value_);
}

bool IntegerField::equals(const Field& other) const {
    if (other.getType() == FieldType::INTEGER) {
        return value_ == other.toInt();
    }
    return toString() == other.toString();
}

bool IntegerField::lessThan(const Field& other) const {
    if (other.getType() == FieldType::INTEGER) {
        return value_ < other.toInt();
    }
    return toString() < other.toString();
}

void IntegerField::serialize(std::ostream& out) const {
    uint8_t t = static_cast<uint8_t>(FieldType::INTEGER);
    out.write(reinterpret_cast<const char*>(&t), sizeof(t));
    out.write(reinterpret_cast<const char*>(&value_), sizeof(value_));
}

// --- StringField ---
StringField::StringField(const std::string& value, size_t maxLength)
    : value_(value), maxLength_(maxLength) {
    if (maxLength_ > 0 && value_.size() > maxLength_) {
        value_ = value_.substr(0, maxLength_);
    }
}

FieldType StringField::getType() const {
    return FieldType::STRING;
}

std::string StringField::toString() const {
    return value_;
}

int StringField::toInt() const {
    try {
        return std::stoi(value_);
    } catch (...) {
        return 0;
    }
}

double StringField::toDouble() const {
    try {return std::stod(value_);
    } catch (...) {
        return 0.0;
    }
}
std::shared_ptr<Field> StringField::clone() const {
    return std::make_shared<StringField>(value_, maxLength_);
}

bool StringField::equals(const Field& other) const {
    return value_ == other.toString();
}

bool StringField::lessThan(const Field& other) const {
    return value_ < other.toString();
}

void StringField::serialize(std::ostream& out) const {
    uint8_t t = static_cast<uint8_t>(FieldType::STRING);
    out.write(reinterpret_cast<const char*>(&t), sizeof(t));
    size_t len = value_.size();
    out.write(reinterpret_cast<const char*>(&len), sizeof(len));
    out.write(value_.data(), len);
}

// --- BlobField ---
BlobField::BlobField(const std::string& rawOrPath): data_(rawOrPath.begin(), rawOrPath.end()) {
}

BlobField::BlobField(const std::vector<uint8_t>& bytes) : data_(bytes) {
}

FieldType BlobField::getType() const {
    return FieldType::BLOB;
}

std::string BlobField::toString() const {
    return std::string(data_.begin(), data_.end());
}

int BlobField::toInt() const {
    return static_cast<int>(data_.size());
}

double BlobField::toDouble() const {
    return static_cast<double>(data_.size());
}

std::shared_ptr<Field> BlobField::clone() const {
    return std::make_shared<BlobField>(data_);
}

bool BlobField::equals(const Field& other) const {
    return toString() == other.toString();
}

bool BlobField::lessThan(const Field& other) const {
    return toString() < other.toString();
}

void BlobField::serialize(std::ostream& out) const {
    uint8_t t = static_cast<uint8_t>(FieldType::BLOB);
    out.write(reinterpret_cast<const char*>(&t), sizeof(t));
    size_t len = data_.size();
    out.write(reinterpret_cast<const char*>(&len), sizeof(len));
    if (len > 0) {
        out.write(reinterpret_cast<const char*>(data_.data()), len);
    }
}

const std::vector<uint8_t>& BlobField::getBytes() const {
    return data_;
}