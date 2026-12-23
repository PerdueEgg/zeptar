// port/mods/mod_list.hpp and delta.hpp: made-up mods folders, their order, needs and choices, the files named for the
// disc, and files of changes made and applied, damaged ones too.
#include "../delta.hpp"
#include "../mod_list.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>

namespace {

namespace fs = std::filesystem;
using namespace port::mods;
using Bytes = std::vector<std::uint8_t>;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void write(const fs::path &file, const std::string &text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

const Mod *find(const std::vector<Mod> &mods, const std::string &id) {
    const auto found = std::find_if(mods.begin(), mods.end(), [&id](const Mod &mod) { return mod.id == id; });
    return found != mods.end() ? &*found : nullptr;
}

Standing standing(const std::vector<Mod> &mods, const std::string &id) {
    const Mod *mod = find(mods, id);
    CHECK(mod != nullptr);
    return mod != nullptr ? mod->standing : Standing::unreadable;
}

void list(const fs::path &root) {
    const fs::path mods = root / "mods";
    write(mods / "b-plain/mod.json", R"({"game": "zeptar", "name": "Plain", "version": "1.2", "author": "A"})");
    write(mods / "a-late/mod.json", R"({"game": "zeptar", "after": ["b-plain", "nowhere"]})");
    write(mods / "c-needs/mod.json", R"({"game": "zeptar", "needs": ["d-off"]})");
    write(mods / "d-off/mod.json", R"({"game": "zeptar"})");
    write(mods / "e-code/mod.json", R"({"game": "zeptar"})");
    write(mods / "e-code/scripts/main.gd", "");
    write(mods / "f-holyland/mod.json", R"({"game": "holyland"})");
    write(mods / "g-older/mod.json", R"({"name": "No game"})");
    write(mods / "h-broken/mod.json", "{");
    write(mods / "i-circle/mod.json", R"({"game": "zeptar", "after": ["j-circle"]})");
    write(mods / "j-circle/mod.json", R"({"game": "zeptar", "after": ["i-circle"]})");
    write(mods / "_hidden/mod.json", R"({"game": "zeptar"})");
    write(mods / "a file", "");

    const std::vector<Mod> all = read_mods(mods, {{"d-off", {false, {}}}});
    CHECK(all.size() == 10);
    CHECK(standing(all, "b-plain") == Standing::used && standing(all, "a-late") == Standing::used);
    CHECK(find(all, "b-plain") < find(all, "a-late"));
    CHECK(find(all, "b-plain")->name == "Plain" && find(all, "b-plain")->version == "1.2");
    CHECK(standing(all, "d-off") == Standing::off && standing(all, "e-code") == Standing::off);
    CHECK(standing(all, "c-needs") == Standing::needs_other && find(all, "c-needs")->missing == "d-off");
    CHECK(standing(all, "f-holyland") == Standing::other_game && standing(all, "g-older") == Standing::other_game);
    CHECK(standing(all, "h-broken") == Standing::unreadable);
    CHECK(standing(all, "i-circle") == Standing::used && standing(all, "j-circle") == Standing::used);

    const fs::path file = root / "mods.json";
    CHECK(read_choices(file).empty());
    CHECK(write_choices(file, {{"d-off", {true, {{"size", 2}}}}, {"e-code", {true, {}}}, {"b \"quoted\"", {false, {}}}, {"k", {{}, {{"x", -4}}}}}));
    const Choices choices = read_choices(file);
    CHECK(choices.size() == 4 && choices.at("b \"quoted\"").on == false && choices.at("d-off").settings.at("size") == 2);
    CHECK(!choices.at("k").on && choices.at("k").settings.at("x") == -4);
    const std::vector<Mod> now = read_mods(mods, choices);
    CHECK(standing(now, "c-needs") == Standing::used && standing(now, "e-code") == Standing::used);
    CHECK(find(now, "d-off") < find(now, "c-needs"));
    CHECK(read_mods(root / "nowhere", {}).empty());
}

void settings(const fs::path &root) {
    write(root / "set/mod.json", R"({"game": "zeptar", "settings": [
        {"key": "show", "label": "Show Everything", "help": "All of it.", "type": "toggle", "default": true},
        {"key": "size", "type": "choice", "choices": ["Small", "Large"], "default": 7},
        {"key": "speed", "type": "number", "min": -2, "max": 8, "step": 0, "default": 1e99},
        {"key": "show", "type": "toggle"}, {"key": "a=b", "type": "toggle"}, {"key": "none", "type": "choice"},
        {"key": "flat", "type": "number", "min": 3, "max": 3}, {"key": "what", "type": "colour"}, 5],
        "keys": [{"key": "open", "label": "Journal", "default": "B, Pad y"}, {"key": "open"}, {"label": "x"}]})");
    write(root / "none/mod.json", R"({"game": "zeptar", "settings": 3, "keys": "open"})");
    const std::vector<Mod> mods = read_mods(root, {});
    CHECK(mods.size() == 2 && find(mods, "none")->settings.empty() && find(mods, "none")->keys.empty());
    const Mod &mod = *find(mods, "set");
    CHECK(mod.settings.size() == 3 && mod.keys.size() == 1 && mod.problems.size() == 8);
    if (mod.settings.size() != 3 || mod.keys.size() != 1) {
        return;
    }
    CHECK(mod.settings[0].label == "Show Everything" && mod.settings[0].otherwise == 1);
    CHECK(mod.settings[1].kind == SettingKind::choice && mod.settings[1].label == "size" && mod.settings[1].otherwise == 1);
    CHECK(mod.settings[2].otherwise == 8 && mod.settings[2].step == 1 && allowed(mod.settings[2], -100) == -2);
    CHECK(mod.keys[0].label == "Journal" && mod.keys[0].bound == "B, Pad y");
}

void files(const fs::path &root) {
    Mod mod;
    mod.folder = root / "maid";
    write(mod.folder / "files/CHR1/M17.T/10.bin", "x");
    write(mod.folder / "files/CHR1/M17.T/0005.delta", "x");
    write(mod.folder / "files/COM/FDAT.T/0001.bin", "x");
    write(mod.folder / "files/CHR1/M17.T/model.bin", "x");
    write(mod.folder / "files/CHR1/M17.T/-1.bin", "x");
    write(mod.folder / "files/CHR1/M17.T/3.txt", "x");
    std::vector<std::string> problems;
    const std::vector<MemberFile> found = member_files(mod, problems);
    CHECK(found.size() == 3 && problems.size() == 3);
    CHECK(found.size() == 3 && found[0].archive == "CHR1/M17.T" && found[0].member == 5 && found[1].member == 10 &&
          found[2].archive == "COM/FDAT.T");
    CHECK(!read_file(root, 10) && !read_file(mod.folder / "files/CHR1/M17.T/10.bin", 0));
}

// Bytes that do not repeat
Bytes noise(std::size_t size, std::uint32_t seed) {
    Bytes out(size);
    for (std::uint8_t &byte : out) {
        seed = seed * 1103515245 + 12345;
        byte = static_cast<std::uint8_t>(seed >> 16);
    }
    return out;
}

void round_trip(const Bytes &original, const Bytes &result, std::size_t most) {
    const Bytes delta = make_delta(original, result);
    std::string problem;
    const auto back = apply_delta(original, delta, problem);
    CHECK(back && *back == result && problem.empty());
    CHECK(delta.size() <= most);
}

void changes() {
    const Bytes original = noise(20000, 1);
    round_trip(original, original, 60);
    Bytes changed = original;
    std::fill_n(changed.begin() + 5000, 100, std::uint8_t{9});
    round_trip(original, changed, 200); // (a hundred new bytes, and little else)
    Bytes moved(original.begin() + 8000, original.end());
    moved.insert(moved.end(), original.begin(), original.begin() + 8000);
    round_trip(original, moved, 100);
    round_trip(original, noise(3000, 2), 3100);
    round_trip({}, noise(50, 3), 200);
    round_trip(original, {}, 60);

    std::string problem;
    const Bytes delta = make_delta(original, changed);
    CHECK(!apply_delta(noise(20000, 5), delta, problem) && problem.find("another disc") != std::string::npos);
    CHECK(!apply_delta(original, noise(100, 4), problem) && !problem.empty());
    for (std::size_t length = 0; length < delta.size(); length++) { // cut short anywhere
        CHECK(!apply_delta(original, std::span(delta).first(length), problem));
    }
    for (std::size_t at = 0; at < delta.size(); at++) { // any byte of it wrong
        Bytes wrong = delta;
        wrong[at] ^= 0xFF;
        CHECK(!apply_delta(original, wrong, problem));
    }
}

void script_paths() {
    CHECK(is_path_within("bin/linux-x64/hello.so") && !is_path_within("") && !is_path_within("/lib/a.so") && !is_path_within("../a.so") &&
          !is_path_within("bin/../../a.so") && !is_path_within("C:/a.dll") && !is_path_within("bin\\a.dll"));
    CHECK(is_script_path("main.gd") && is_script_path("scripts/deep/maid.gd"));
    for (const char *wrong : {"", "main.txt", "/main.gd", "../other/main.gd", "a/../../b.gd", "./main.gd", "a//b.gd", "C:/a.gd", "a\\b.gd",
                              "res://a.gd", "a\"b.gd"}) {
        CHECK(!is_script_path(wrong));
    }
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "st_mods_list_test";
    fs::remove_all(root);
    list(root);
    settings(root / "with settings");
    files(root);
    changes();
    script_paths();
    fs::remove_all(root);
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
