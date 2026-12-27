#ifndef ESA_BYTE_STRINGS_H
#define ESA_BYTE_STRINGS_H
#include <string>

namespace esa {

// Recovered from Hempuli.mfx (owned MMF build), expressions 0/1:
// 0x10002220 and 0x100022c0. These operate on bytes at a zero-based index,
// use C-string lengths, and replace with only the first non-NUL source byte.
inline std::string byte_at(const std::string& value, int index) {
    const std::size_t length = std::char_traits<char>::length(value.c_str());
    return index >= 0 && static_cast<std::size_t>(index) < length
        ? std::string(1, value[index]) : std::string();
}

inline std::string replace_byte(const std::string& value, int index, const std::string& replacement) {
    std::string result(value.c_str());
    if (index >= 0 && static_cast<std::size_t>(index) < result.size()
        && !replacement.empty() && replacement[0]) result[index] = replacement[0];
    return result;
}

} // namespace esa
#endif
