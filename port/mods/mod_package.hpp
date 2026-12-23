// A mod in one file to share, NAME.stmod: a zip of its folder, with mod.json at the top or in the one folder there is.
// The mod's id is that folder's name, else the file's. Files only, no game. Any thread, one call at a time per folder.
#ifndef PORT_MODS_MOD_PACKAGE_HPP
#define PORT_MODS_MOD_PACKAGE_HPP

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "zip_file.hpp"

namespace port::mods {

inline constexpr std::string_view kPackageExtension = ".stmod";

struct Package {
    std::string id;              // the name of the folder it gets
    std::string name;            // mod.json's, or the id
    std::vector<ZipEntry> files; // paths in the mod's folder, each checked to stay in it
};

// Read and checked, nothing written. nullopt with `problem`, a sentence for the player.
std::optional<Package> read_package(const std::filesystem::path &file, std::string &problem);

// Writes it to <mods>/<id>. A mod that was there is kept as <mods>/.old-<id>, in place of an older one. "" when done,
// else what went wrong; then what was there is still there.
std::string install_package(const Package &package, const std::filesystem::path &mods);

struct Installed {
    std::string file;    // the package's name
    std::string id;      // "" when it was not installed
    std::string problem; // why not
};
// Every package that lies in the mods folder installed, before the folder is read. One that was goes to <mods>/.installed,
// one that cannot be stays where it is.
std::vector<Installed> install_waiting(const std::filesystem::path &mods);

} // namespace port::mods

#endif
