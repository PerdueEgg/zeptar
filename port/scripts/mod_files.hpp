// The files in the folders of the mods in use, for what scripts and stories name. Any thread.
#ifndef PORT_SCRIPTS_MOD_FILES_HPP
#define PORT_SCRIPTS_MOD_FILES_HPP

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace port::scripts {

// "my-mod/sounds/bell.ogg"; nothing when that mod is not in use, there is no such file, it is larger, or the path leads out of the folder
std::optional<std::vector<std::byte>> bytes_of_mod_file(std::string_view file, std::size_t most_bytes);

} // namespace port::scripts

#endif
