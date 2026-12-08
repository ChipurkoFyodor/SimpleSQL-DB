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