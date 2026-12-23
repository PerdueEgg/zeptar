#include "mod_list.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <memory>
#include <system_error>
#include <utility>

#include "cJSON.h"

namespace port::mods {

namespace {

namespace fs = std::filesystem;
constexpr std::uintmax_t kMostJsonBytes = 1u << 20;

struct JsonGone {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};
using Json = std::unique_ptr<cJSON, JsonGone>;

std::string utf8(const fs::path &path) {
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

Json read_json(const fs::path &file) {
    const auto bytes = read_file(file, kMostJsonBytes);
    return Json(bytes ? cJSON_ParseWithLength(reinterpret_cast<const char *>(bytes->data()), bytes->size()) : nullptr);
}

std::string text_of(const cJSON *object, const char *key) {
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, key));
    return text != nullptr ? text : "";
}

std::vector<std::string> texts_of(const cJSON *object, const char *key) {
    std::vector<std::string> out;
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, cJSON_GetObjectItemCaseSensitive(object, key)) {
        if (cJSON_IsString(item)) {
            out.emplace_back(item->valuestring);
        }
    }
    return out;
}

// The names in a folder that are used, sorted; none when it cannot be read
std::vector<fs::path> entries(const fs::path &folder) {
    std::vector<fs::path> out;
    std::error_code error;
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::string name = utf8(it->path().filename());
        if (!name.starts_with('.') && !name.starts_with('_')) {
            out.push_back(it->path());
        }
    }
    std::sort(out.begin(), out.end(), [](const fs::path &a, const fs::path &b) { return utf8(a.filename()) < utf8(b.filename()); });
    return out;
}

constexpr const char *kStoryFile = "story.json";

bool has_scripts(const fs::path &folder) {
    std::error_code error;
    for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        if (it->path().extension() == ".gd") {
            return true;
        }
    }
    return false;
}

Mod read_mod(const fs::path &folder) {
    Mod mod;
    mod.id = mod.name = utf8(folder.filename());
    mod.folder = folder;
    const Json json = read_json(folder / "mod.json");
    if (!cJSON_IsObject(json.get())) {
        return mod;
    }
    mod.standing = text_of(json.get(), "game") == kGame ? Standing::off : Standing::other_game;
    if (std::string name = text_of(json.get(), "name"); !name.empty()) {
        mod.name = std::move(name);
    }
    mod.version = text_of(json.get(), "version");
    mod.author = text_of(json.get(), "author");
    mod.description = text_of(json.get(), "description");
    mod.script = text_of(json.get(), "script");
    mod.needs = texts_of(json.get(), "needs");
    mod.after = texts_of(json.get(), "after");
    mod.has_scripts = has_scripts(folder);
    std::error_code error;
    mod.has_story = fs::is_regular_file(folder / kStoryFile, error);
    const cJSON *plugin = nullptr;
    cJSON_ArrayForEach(plugin, cJSON_GetObjectItemCaseSensitive(json.get(), "plugin")) {
        if (plugin->string != nullptr && cJSON_IsString(plugin)) {
            mod.plugins[plugin->string] = plugin->valuestring;
        }
    }
    mod.settings = read_settings(json.get(), mod.problems);
    mod.keys = read_keys(json.get(), mod.problems);
    mod.has_code = cJSON_HasObjectItem(json.get(), "plugin") || mod.has_scripts;
    return mod;
}

bool names(const std::vector<std::string> &list, const std::string &id) {
    return std::find(list.begin(), list.end(), id) != list.end();
}

// By name, each after those it names; mods that name each other in a circle keep the order of their names
std::vector<Mod> in_order(std::vector<Mod> waiting) {
    std::vector<Mod> out;
    while (!waiting.empty()) {
        const auto free = std::find_if(waiting.begin(), waiting.end(), [&waiting](const Mod &mod) {
            return std::none_of(waiting.begin(), waiting.end(), [&mod](const Mod &other) {
                return other.id != mod.id && (names(mod.needs, other.id) || names(mod.after, other.id));
            });
        });
        const auto next = free != waiting.end() ? free : waiting.begin();
        out.push_back(std::move(*next));
        waiting.erase(next);
    }
    return out;
}

// Of the mods before it, that it needs all: the first that is not used
void check_needs(std::vector<Mod> &mods) {
    for (std::size_t i = 0; i < mods.size(); i++) {
        for (const std::string &need : mods[i].needs) {
            const auto before = mods.begin() + static_cast<std::ptrdiff_t>(i);
            const bool used = std::any_of(mods.begin(), before, [&need](const Mod &other) {
                return other.id == need && other.standing == Standing::used;
            });
            if (mods[i].standing == Standing::used && !used) {
                mods[i].standing = Standing::needs_other;
                mods[i].missing = need;
            }
        }
    }
}

// "0005" -> 5; -1: not a number
int number_of(const std::string &text) {
    int number = -1;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    return error == std::errc() && end == text.data() + text.size() && number >= 0 ? number : -1;
}

} // namespace

std::optional<std::vector<std::uint8_t>> read_file(const fs::path &path, std::uintmax_t most) {
    std::error_code error;
    if (!fs::is_regular_file(path, error)) {
        return std::nullopt; // (a pipe would be waited for)
    }
    const std::uintmax_t size = fs::file_size(path, error);
    if (error || size > most) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> out(static_cast<std::size_t>(size));
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char *>(out.data()), static_cast<std::streamsize>(out.size()));
    return file.gcount() == static_cast<std::streamsize>(out.size()) && file.is_open() ? std::optional(std::move(out)) : std::nullopt;
}

Choices read_choices(const fs::path &file) {
    Choices out;
    const Json json = read_json(file);
    const cJSON *mod = nullptr;
    cJSON_ArrayForEach(mod, json.get()) {
        if (mod->string == nullptr) {
            continue;
        }
        Choice &choice = out[mod->string];
        if (const cJSON *on = cJSON_GetObjectItemCaseSensitive(mod, "on"); cJSON_IsBool(on)) {
            choice.on = cJSON_IsTrue(on) != 0;
        }
        const cJSON *setting = nullptr;
        cJSON_ArrayForEach(setting, cJSON_GetObjectItemCaseSensitive(mod, "settings")) {
            if (setting->string != nullptr && cJSON_IsNumber(setting)) {
                choice.settings[setting->string] = setting->valueint;
            }
        }
    }
    return out;
}

bool write_choices(const fs::path &file, const Choices &choices) {
    const Json json(cJSON_CreateObject());
    for (const auto &[id, choice] : choices) {
        cJSON *mod = cJSON_AddObjectToObject(json.get(), id.c_str());
        if (choice.on) {
            cJSON_AddBoolToObject(mod, "on", *choice.on);
        }
        cJSON *settings = choice.settings.empty() ? nullptr : cJSON_AddObjectToObject(mod, "settings");
        for (const auto &[key, value] : choice.settings) {
            cJSON_AddNumberToObject(settings, key.c_str(), value);
        }
    }
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_Print(json.get()), cJSON_free);
    if (text == nullptr) {
        return false;
    }
    fs::path part = file;
    part += ".part";
    std::ofstream out(part, std::ios::binary);
    out << text.get() << '\n';
    out.close();
    std::error_code error;
    if (out) {
        fs::rename(part, file, error);
    }
    return out && !error;
}

bool is_on(const Mod &mod, const Choices &choices) {
    const auto choice = choices.find(mod.id);
    return choice != choices.end() && choice->second.on ? *choice->second.on : !mod.has_code;
}

std::vector<Mod> read_mods(const fs::path &folder, const Choices &choices) {
    std::vector<Mod> found;
    std::error_code error;
    for (const fs::path &path : entries(folder)) {
        if (!fs::is_directory(path, error)) {
            continue;
        }
        Mod mod = read_mod(path);
        if (mod.standing == Standing::off && is_on(mod, choices)) {
            mod.standing = Standing::used;
        }
        found.push_back(std::move(mod));
    }
    std::vector<Mod> mods = in_order(std::move(found));
    check_needs(mods);
    return mods;
}

bool is_path_within(std::string_view path) {
    const auto normal = fs::path(path).lexically_normal().generic_string();
    return !path.empty() && normal == path && !path.starts_with('/') && !path.starts_with("..")
           && path.find_first_of("\\:\"") == std::string_view::npos;
}

bool is_script_path(std::string_view path) { return path.ends_with(".gd") && is_path_within(path); }

std::vector<fs::path> area_folders(const Mod &mod) {
    std::vector<fs::path> out = entries(mod.folder / "areas");
    std::error_code error;
    std::erase_if(out, [&error](const fs::path &path) { return !fs::is_directory(path, error); });
    return out;
}

std::vector<MemberFile> member_files(const Mod &mod, std::vector<std::string> &problems) {
    std::vector<MemberFile> out;
    const fs::path files = mod.folder / "files";
    std::error_code error;
    for (const fs::path &group : entries(files)) {
        for (const fs::path &archive : entries(group)) {
            const std::string name = utf8(group.filename()) + "/" + utf8(archive.filename());
            for (const fs::path &file : entries(archive)) {
                const int member = number_of(utf8(file.stem()));
                const auto type = file.extension();
                if (member < 0 || (type != ".bin" && type != ".delta") || !fs::is_regular_file(file, error)) {
                    problems.push_back("files/" + name + "/" + utf8(file.filename()) + " is not named NNNN.bin or NNNN.delta");
                    continue;
                }
                out.push_back({name, member, file});
            }
        }
    }
    // (members added to an archive go in after its last, so in order: 9 before 10 however they are written)
    std::stable_sort(out.begin(), out.end(), [](const MemberFile &a, const MemberFile &b) {
        return a.archive != b.archive ? a.archive < b.archive : a.member < b.member;
    });
    return out;
}

} // namespace port::mods
