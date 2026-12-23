#include "mod_files.hpp"

#include <algorithm>
#include <filesystem>
#include <span>
#include <string>

#include "../mods/used_mods.hpp"

namespace port::scripts {

std::optional<std::vector<std::byte>> bytes_of_mod_file(std::string_view file, std::size_t most_bytes) {
    const std::size_t cut = file.find('/');
    if (cut == std::string_view::npos || !port::mods::is_path_within(file.substr(cut + 1))) {
        return std::nullopt;
    }
    const auto mods = port::mods::used_mods();
    const auto mod = std::ranges::find(mods, file.substr(0, cut), &port::mods::Mod::id);
    if (mod == mods.end()) {
        return std::nullopt;
    }
    const std::string path(file.substr(cut + 1));
    const auto read = port::mods::read_file(mod->folder / std::filesystem::path(std::u8string(path.begin(), path.end())), most_bytes);
    if (!read) {
        return std::nullopt;
    }
    const auto bytes = std::as_bytes(std::span(*read));
    return std::vector<std::byte>(bytes.begin(), bytes.end());
}

} // namespace port::scripts
