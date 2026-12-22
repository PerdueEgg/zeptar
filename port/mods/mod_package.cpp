#include "mod_package.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <memory>
#include <system_error>
#include <utility>

#include "cJSON.h"
#include "mod_list.hpp"

namespace port::mods {

namespace {

namespace fs = std::filesystem;
constexpr std::uintmax_t kMostPackageBytes = 256U << 20;
constexpr std::size_t kMostUnpackedBytes = std::size_t{512} << 20;
constexpr std::size_t kLongestPath = 200;
constexpr std::size_t kLongestId = 60;
constexpr const char *kCannotWrite = "The mods folder cannot be written.";
constexpr const char *kNotAMod = "It is not a mod for Zeptar: it has no mod.json.";

struct JsonGone {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};

std::string lower(std::string_view text) {
    std::string out(text);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

// A name of a file or folder on every system: not "..", "C:", "con.txt" or "name."
bool is_plain_name(std::string_view name) {
    constexpr std::array<std::string_view, 6> kDevices{"con", "prn", "aux", "nul", "com", "lpt"};
    const std::string stem = lower(name.substr(0, name.find('.')));
    const bool numbered = stem.size() == 4 && std::isdigit(static_cast<unsigned char>(stem[3])) != 0;
    const bool device = std::ranges::any_of(kDevices, [&](std::string_view device_name) {
        const bool port = device_name == "com" || device_name == "lpt";
        return port ? numbered && stem.starts_with(device_name) : stem == device_name;
    });
    return !name.empty() && !device && !name.ends_with('.') && !name.ends_with(' ') &&
           std::ranges::none_of(name, [](unsigned char c) { 
               return c < 0x20 || std::string_view("\\/:*?\"<>|").find(static_cast<char>(c)) != std::string_view::npos;
           });
}

bool stays_inside(std::string_view path) {
    if (path.size() > kLongestPath) {
        return false;
    }
    while (true) {
        const std::size_t slash = path.find('/');
        if (!is_plain_name(path.substr(0, slash))) {
            return false;
        }
        if (slash == std::string_view::npos) {
            return true;
        }
        path.remove_prefix(slash + 1);
    }
}

// Letters, digits, '-', '_' and '.' as they are, anything else '-'. Not hidden (".x" and "_x" are passed over).
std::string id_from(std::string_view name) {
    std::string out;
    for (const char c : name.substr(0, kLongestId)) {
        const bool kept = std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_' || c == '.';
        out += kept ? c : '-';
    }
    out.erase(0, out.find_first_not_of("._"));
    while (out.ends_with('.')) {
        out.pop_back();
    }
    return is_plain_name(out) ? out : "mod";
}

fs::path path_of(const std::string &utf8) { return {std::u8string(utf8.begin(), utf8.end())}; }

std::string utf8(const fs::path &path) {
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

// The one folder everything is in, "" when there is none
std::string only_folder(const std::vector<ZipEntry> &files) {
    const std::string folder = files.empty() ? "" : files[0].path.substr(0, files[0].path.find('/') + 1);
    const bool all = std::ranges::all_of(files, [&](const ZipEntry &file) { return file.path.starts_with(folder); });
    return all ? folder : "";
}

bool write_file(const fs::path &to, const std::vector<std::uint8_t> &data) {
    std::error_code error;
    fs::create_directories(to.parent_path(), error);
    std::ofstream out(to, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
    out.close();
    return !error && out.good();
}

} // namespace

std::optional<Package> read_package(const fs::path &file, std::string &problem) {
    const auto bytes = read_file(file, kMostPackageBytes);
    auto files = bytes ? read_zip(*bytes, kMostUnpackedBytes) : std::nullopt;
    if (!files) {
        problem = "The file is damaged, or is not a mod.";
        return std::nullopt;
    }
    const bool at_top = std::ranges::any_of(*files, [](const ZipEntry &entry) { return entry.path == "mod.json"; });
    const std::string folder = at_top ? "" : only_folder(*files);
    Package out;
    out.id = id_from(folder.empty() ? utf8(file.stem()) : std::string_view(folder).substr(0, folder.size() - 1));
    for (ZipEntry &entry : *files) {
        entry.path.erase(0, folder.size());
        if (!stays_inside(entry.path)) {
            problem = "A file in it is named so that it would leave the mod's folder.";
            return std::nullopt;
        }
    }
    const auto details = std::ranges::find(*files, "mod.json", &ZipEntry::path);
    if (details == files->end()) {
        problem = kNotAMod;
        return std::nullopt;
    }
    const std::unique_ptr<cJSON, JsonGone> json(
        cJSON_ParseWithLength(reinterpret_cast<const char *>(details->data.data()), details->data.size()));
    const char *game = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json.get(), "game"));
    if (game == nullptr || game != kGame) {
        problem = json == nullptr ? "Its mod.json cannot be read." : "This mod is for another game.";
        return std::nullopt;
    }
    const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json.get(), "name"));
    out.name = name != nullptr && name[0] != 0 ? name : out.id;
    out.files = std::move(*files);
    return out;
}

std::string install_package(const Package &package, const fs::path &mods) {
    const fs::path fresh = mods / path_of(".new-" + package.id);
    const fs::path old = mods / path_of(".old-" + package.id);
    const fs::path place = mods / path_of(package.id);
    std::error_code error;
    fs::remove_all(fresh, error); // (left by a start that was cut short)
    for (const ZipEntry &file : package.files) {
        if (!write_file(fresh / path_of(file.path), file.data)) {
            fs::remove_all(fresh, error);
            return kCannotWrite;
        }
    }
    const bool replaces = fs::exists(fs::symlink_status(place, error));
    if (replaces) {
        fs::remove_all(old, error);
        fs::rename(place, old, error);
        if (error) {
            fs::remove_all(fresh, error);
            return kCannotWrite;
        }
    }
    fs::rename(fresh, place, error);
    if (!error) {
        return "";
    }
    if (replaces) {
        fs::rename(old, place, error);
    }
    fs::remove_all(fresh, error);
    return kCannotWrite;
}

std::vector<Installed> install_waiting(const fs::path &mods) {
    std::vector<fs::path> waiting;
    std::error_code error;
    for (fs::directory_iterator it(mods, error), end; !error && it != end; it.increment(error)) {
        if (lower(utf8(it->path().extension())) == kPackageExtension && !utf8(it->path().filename()).starts_with('.')) {
            waiting.push_back(it->path());
        }
    }
    std::ranges::sort(waiting);
    std::vector<Installed> out;
    for (const fs::path &file : waiting) {
        Installed &one = out.emplace_back();
        one.file = utf8(file.filename());
        const auto package = read_package(file, one.problem);
        if (!package) {
            continue;
        }
        one.problem = install_package(*package, mods);
        if (!one.problem.empty()) {
            continue;
        }
        one.id = package->id;
        fs::create_directories(mods / ".installed", error);
        fs::rename(file, mods / ".installed" / file.filename(), error);
        if (error) {
            one.problem = "The file could not be moved away, so it is installed again at each start.";
        }
    }
    return out;
}

} // namespace port::mods
