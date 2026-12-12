#include "Field.hpp"

#include <algorithm>
#include <stdexcept>

std::string Field::TypeToString(FieldType type) {
    switch (type) {
        case FieldType::INTEGER: return "INT";
        case FieldType::STRING:  return "TEXT";
        case FieldType::BLOB:    return "BLOB";
    }
    return "UNKNOWN";
}

FieldType Field::StringToType(const std::string& str) {
    std::string up = str;
    std::transform(up.begin(), up.end(), up.begin(), ::toupper);
    if (up == "INT" || up == "INTEGER") return FieldType::INTEGER;
    if (up == "TEXT" || up == "STRING" || up == "VARCHAR") return FieldType::STRING;
    if (up == "BLOB") return FieldType::BLOB;
    throw std::invalid_argument("Unknown field type: " + str);
}

std::shared_ptr<Field> Field::Deserialize(std::istream& in) {
    uint8_t raw_type = 0;
    in.read(reinterpret_cast<char*>(&raw_type), sizeof(raw_type));
    FieldType type = static_cast<FieldType>(raw_type);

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
IntegerField::IntegerField(int value) noexcept : value_(value) {
}

FieldType IntegerField::GetType() const noexcept {
    return FieldType::INTEGER;
}

std::string IntegerField::ToString() const {
    return std::to_string(value_);
}

int IntegerField::ToInt() const noexcept {
    return value_;
}

double IntegerField::ToDouble() const noexcept {
    return static_cast<double>(value_);
}

std::shared_ptr<Field> IntegerField::Clone() const {
    return std::make_shared<IntegerField>(value_);
}

bool IntegerField::Equals(const Field& other) const {
    if (other.GetType() == FieldType::INTEGER) {
        return value_ == other.ToInt();
    }
    return ToString() == other.ToString();
}

bool IntegerField::LessThan(const Field& other) const {
    if (other.GetType() == FieldType::INTEGER) {
        return value_ < other.ToInt();
    }
    return ToString() < other.ToString();
}

void IntegerField::Serialize(std::ostream& out) const {
    uint8_t t = static_cast<uint8_t>(FieldType::INTEGER);
    out.write(reinterpret_cast<const char*>(&t), sizeof(t));
    out.write(reinterpret_cast<const char*>(&value_), sizeof(value_));
}

// --- StringField ---
StringField::StringField(const std::string& value, size_t max_length)
    : value_(value), max_length_(max_length) {
    if (max_length_ > 0 && value_.size() > max_length_) {
        value_ = value_.substr(0, max_length_);
    }
}

FieldType StringField::GetType() const noexcept {
    return FieldType::STRING;
}

std::string StringField::ToString() const {
    return value_;
}

int StringField::ToInt() const noexcept {
    try {
        return std::stoi(value_);
    } catch (...) {
        return 0;
    }
}

double StringField::ToDouble() const noexcept {
    try {
        return std::stod(value_);
    } catch (...) {
        return 0.0;
    }
}

std::shared_ptr<Field> StringField::Clone() const {
    return std::make_shared<StringField>(value_, max_length_);
}

bool StringField::Equals(const Field& other) const {
    return value_ == other.ToString();
}

bool StringField::LessThan(const Field& other) const {
    return value_ < other.ToString();
}

void StringField::Serialize(std::ostream& out) const {
    uint8_t t = static_cast<uint8_t>(FieldType::STRING);
    out.write(reinterpret_cast<const char*>(&t), sizeof(t));
    size_t len = value_.size();
    out.write(reinterpret_cast<const char*>(&len), sizeof(len));
    out.write(value_.data(), len);
}

// --- BlobField ---
BlobField::BlobField(const std::string& raw_or_path)
    : data_(raw_or_path.begin(), raw_or_path.end()) {
}

BlobField::BlobField(const std::vector<uint8_t>& bytes) : data_(bytes) {
}

FieldType BlobField::GetType() const noexcept {
    return FieldType::BLOB;
}

std::string BlobField::ToString() const {
    return std::string(data_.begin(), data_.end());
}

int BlobField::ToInt() const noexcept {
    return static_cast<int>(data_.size());
}

double BlobField::ToDouble() const noexcept {
    return static_cast<double>(data_.size());
}

std::shared_ptr<Field> BlobField::Clone() const {
    return std::make_shared<BlobField>(data_);
}

bool BlobField::Equals(const Field& other) const {
    return ToString() == other.ToString();
}

bool BlobField::LessThan(const Field& other) const {
    return ToString() < other.ToString();
}

void BlobField::Serialize(std::ostream& out) const {
    uint8_t t = static_cast<uint8_t>(FieldType::BLOB);
    out.write(reinterpret_cast<const char*>(&t), sizeof(t));
    size_t len = data_.size();
    out.write(reinterpret_cast<const char*>(&len), sizeof(len));
    if (len > 0) {
        out.write(reinterpret_cast<const char*>(data_.data()), len);
    }
}

const std::vector<uint8_t>& BlobField::GetBytes() const noexcept {
    return data_;
}