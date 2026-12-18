#ifndef BINARY_IO_HPP_SRC
#define BINARY_IO_HPP_SRC

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

template <typename T>
requires std::is_trivially_copyable_v<T> && (!std::is_const_v<T>)
void Read(std::istream& in, T* value) {
    if (value == nullptr) {
        throw std::invalid_argument("Null pointer passed to read");
    }
    std::array<char, sizeof(T)> buf{};
    if (!in.read(buf.data(), static_cast<std::streamsize>(buf.size()))) {
        throw std::ios_base::failure("Input file is corrupted");
    }
    *value = std::bit_cast<T>(buf);
}

template <typename T>
requires std::is_trivially_copyable_v<T> && (!std::is_array_v<T>)
void Write(std::ostream& out, const T& value) {
    auto buf = std::bit_cast<std::array<char, sizeof(T)>>(value);
    if (!out.write(buf.data(), static_cast<std::streamsize>(buf.size()))) {
        throw std::ios_base::failure("Output file is corrupted");
    }
}

inline void Read(std::istream& in, std::string* s, std::uint64_t max_len = 10'000'000) {
    if (s == nullptr) {
        throw std::invalid_argument("Null pointer passed to read");
    }
    std::uint64_t len = 0;
    Read<std::uint64_t>(in, &len);
    if (len > max_len) {
        throw std::runtime_error("Cannot read over limit. Check serialized file");
    }
    s->resize(s->size() + len);
    if (!in.read(
            std::next(s->data(), static_cast<std::ptrdiff_t>(s->size() - len)),
            static_cast<std::streamsize>(len))) {
        throw std::ios_base::failure("Input file is corrupted");
    }
}

inline void Write(std::ostream& out, const std::string& s) {
    Write<std::uint64_t>(out, s.size());
    if (!out.write(s.data(), static_cast<std::streamsize>(s.size()))) {
        throw std::ios_base::failure("Output file is corrupted");
    }
}

inline void Read(
    std::istream& in, std::vector<std::uint8_t>* blob, std::uint64_t max_len = 10'000'000) {
    if (blob == nullptr) {
        throw std::invalid_argument("Null pointer passed to read");
    }
    std::uint64_t len = 0;
    Read<std::uint64_t>(in, &len);
    if (len > max_len) {
        throw std::runtime_error("Cannot read over limit. Check serialized file");
    }
    const std::size_t start = blob->size();
    blob->resize(blob->size() + len);
    std::array<char, 128> buf{};
    for (std::size_t i = start; i < blob->size(); i += 128) {
        const int block = std::min(128, static_cast<int>(blob->size() - i));
        if (!in.read(buf.data(), block)) {
            throw std::ios_base::failure("Input file is corrupted");
        }
        std::ranges::copy(
            buf.begin(), std::next(buf.begin(), block),
            blob->begin() + static_cast<std::ptrdiff_t>(i));
    }
}

inline void Write(std::ostream& out, const std::vector<std::uint8_t>& blob) {
    Write<std::uint64_t>(out, static_cast<std::uint64_t>(blob.size()));
    std::array<char, 128> buf{};
    for (std::size_t i = 0; i < blob.size(); i += 128) {
        const int block = std::min(128, static_cast<int>(blob.size() - i));
        std::ranges::copy(
            std::next(blob.begin(), static_cast<std::ptrdiff_t>(i)),
            std::next(blob.begin(), static_cast<std::ptrdiff_t>(i) + block), buf.begin());
        if (!out.write(buf.data(), block)) {
            throw std::ios_base::failure("Output file is corrupted");
        }
    }
}

#endif