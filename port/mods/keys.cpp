#include "keys.hpp"

#include <algorithm>

namespace port::mods {

bool is_key(std::string_view key) {
    constexpr std::size_t kLongest = 48;
    const auto letter = [](char c) { return c >= 'a' && c <= 'z'; };
    return !key.empty() && key.size() <= kLongest && letter(key.front()) &&
           std::ranges::all_of(key, [&](char c) { return letter(c) || (c >= '0' && c <= '9') || c == '_'; });
}

std::string full_key(std::string_view mod, std::string_view name) {
    return name.find('/') != std::string_view::npos ? std::string(name) : std::string(mod).append("/").append(name);
}

} // namespace port::mods
