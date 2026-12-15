#include "Field.hpp"

#include <BinaryIO.hpp>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

std::string Field::TypeToString(FieldType type) {
    switch (type) {
        case FieldType::INTEGER:
            return "INT";
        case FieldType::STRING:
            return "TEXT";
        case FieldType::BLOB:
            return "BLOB";
    }
    return "UNKNOWN";
}

FieldType Field::StringToType(const std::string& str) {
    std::string up = str;
    std::ranges::transform(
        up.begin(), up.end(), up.begin(), [](unsigned char c) { return std::toupper(c); });
    if (up == "INT" || up == "INTEGER") {
        return FieldType::INTEGER;
    }
    if (up == "TEXT" || up == "STRING" || up == "VARCHAR") {
        return FieldType::STRING;
    }
    if (up == "BLOB") {
        return FieldType::BLOB;
    }
    throw std::invalid_argument("Unknown field type: " + str);
}

std::shared_ptr<Field> Field::Deserialize(std::istream& in) {
    uint8_t raw_type = 0;
    Read<uint8_t>(in, &raw_type);
    auto type = static_cast<FieldType>(raw_type);

    if (type == FieldType::INTEGER) {
        int val = 0;
        Read<int>(in, &val);
        return std::make_shared<IntegerField>(val);
    }
    if (type == FieldType::STRING) {
        std::string s;
        Read(in, &s);
        return std::make_shared<StringField>(s);
    }
    if (type == FieldType::BLOB) {
        std::vector<uint8_t> bytes;
        Read(in, &bytes);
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
    auto t = static_cast<uint8_t>(FieldType::INTEGER);
    Write<uint8_t>(out, t);
    Write<int>(out, value_);
}

// --- StringField ---
StringField::StringField(const std::string& value, size_t max_length)
    : value_(value), max_length_(max_length) {
    if (max_length_ > 0 && value_.size() > max_length_) {
        value_ = value_.substr(0, max_length_);
    }
}

StringField::StringField(std::string&& value, size_t max_length)
    : value_(std::move(value)), max_length_(max_length) {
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
    auto t = static_cast<uint8_t>(FieldType::STRING);
    Write<uint8_t>(out, t);
    Write(out, value_);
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
    return {data_.begin(), data_.end()};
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
    auto t = static_cast<uint8_t>(FieldType::BLOB);
    Write<uint8_t>(out, t);
    Write(out, data_);
}

const std::vector<uint8_t>& BlobField::GetBytes() const noexcept {
    return data_;
}