// Mods applied to the game at start (port/include/port/mods.h). Main thread.
#include <port/mods.h>

#include <port/areas.h>
#include <port/controls.h>
#include <port/disc_files.h>
#include <port/host.h>
#include <port/mod_settings.h>
#include <port/script_hooks.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../area_file/area_changes.hpp"
#include "../area_file/new_area.hpp"
#include "../platform/data_dir.h"
#include "../render/vram_store.h"
#include "added_textures.hpp"
#include "held_weapon.hpp"
#include "archive.hpp"
#include "delta.hpp"
#include "message_table.hpp"
#include "mod_list.hpp"
#include "mod_package.hpp"
#include "used_mods.hpp"

namespace {

namespace fs = std::filesystem;
using namespace port::mods;

// A mod's own mesh for a weapon or shield in the hand (held/0070.bin and .tim)
struct Weapon {
    std::size_t mod;
    std::vector<std::uint8_t> model, picture;
};

struct KeyInUse {
    std::string mod, key;
    int action; // port/controls.h's
};

struct Loaded {
    std::string given;  // --mods, "" none
    std::string folder; // "" no mods
    fs::path choices_file;
    Choices choices;
    std::vector<Mod> mods;
    std::vector<KeyInUse> keys;
    std::vector<std::string> problems;    // by mod, as the Mods page shows them
    std::vector<std::string> replaced_by; // by mod
    std::vector<ScriptedRecord> scripted;
    std::map<int, int> held; // item -> the number of its weapon or shield in the hand, where a mod changed the item's model
    std::map<int, Weapon> weapons; // by item
    std::uint64_t fingerprint = 0;
    std::string taken;          // what was said of the package given last
    bool package_waits = false; // one was taken: the next start installs it
};

Loaded &loaded() {
    static Loaded state;
    return state;
}

fs::path data_folder() {
    std::array<char, 1100> path{};
    port_data_folder(path.data(), path.size(), nullptr, 1);
    return fs::path(path.data());
}

struct Freed {
    void operator()(unsigned char *bytes) const { std::free(bytes); }
};

// What the file puts in the archive; empty with `problem` when it cannot be used
std::vector<std::uint8_t> contents(const MemberFile &file, std::string &problem) {
    auto bytes = read_file(file.path, kMostMemberBytes);
    if (!bytes || bytes->empty()) {
        problem = "it cannot be read";
        return {};
    }
    if (file.path.extension() != ".delta") {
        return std::move(*bytes);
    }
    std::size_t size = 0;
    const std::unique_ptr<unsigned char, Freed> now(port_disc_read_original(file.archive.c_str(), file.member, &size));
    return apply_delta({now.get(), size}, *bytes, problem).value_or(std::vector<std::uint8_t>());
}

void say(std::size_t mod, const std::string &problem) {
    port_log("[mods]   %s\n", problem.c_str());
    std::string &all = loaded().problems[mod];
    all += (all.empty() ? "" : "\n") + problem;
}

// Puts it on the disc; what is wrong, "" nothing. A member that is added has a checksum when `checksum_added`.
std::string put_on_disc(const std::string &archive, int member, std::span<const std::uint8_t> data, bool checksum_added) {
    std::array<char, 200> why{};
    port_disc_put_member(archive.c_str(), member, data.data(), data.size(), checksum_added ? 1 : 0, why.data(), why.size());
    if (why[0] == 0) {
        const std::string what = archive + " " + std::to_string(member);
        std::uint64_t &all = loaded().fingerprint;
        all = hash_of(data, hash_of({reinterpret_cast<const std::uint8_t *>(what.data()), what.size()}, all));
    }
    return why.data();
}

// Makes the archive's numbers go up to the one before `member`, with empty ones
std::string make_room(const std::string &archive, int member) {
    std::string problem;
    for (int count = port_disc_member_count(archive.c_str()); count >= 0 && count < member && problem.empty(); count++) {
        problem = put_on_disc(archive, count, {}, false);
    }
    return problem;
}

// A member of an archive that a mod's file is used for
struct Owner {
    std::string archive;
    int member;
    std::size_t mod;
};
using Owners = std::vector<Owner>;

Owners::iterator owner_of(Owners &owners, const std::string &archive, int member) {
    return std::ranges::find_if(owners, [&](const Owner &owner) { return owner.archive == archive && owner.member == member; });
}

// ---- Changes to the areas' lists (maps/017.json) and the shared ones (shared.json) ----------------------------------

constexpr const char *kAreaArchive = "COM/FDAT.T";

using ReadMember = unsigned char *(*)(const char *archive, int member, size_t *size);

// The area's files by `read`: as they are now, or as the disc has them. `number`: the area, -1 the shared lists.
std::optional<port::area::Area> open_area(ReadMember read, int number) {
    using port::area::File;
    const auto bytes_of = [read, number](File file) -> std::vector<std::uint8_t> {
        std::size_t size = 0;
        const std::unique_ptr<unsigned char, Freed> bytes(read(kAreaArchive, port::area::member_of(file, number), &size));
        return {bytes.get(), bytes.get() + size};
    };
    if (number < 0) {
        return port::area::Area::open({}, {}, bytes_of(File::shared));
    }
    auto tables = bytes_of(File::tables);
    return tables.empty() ? std::nullopt : port::area::Area::open(bytes_of(File::blocks), std::move(tables), {});
}

void keep_behaviours(std::size_t mod, int area, const std::vector<port::area::Behaviour> &behaviours) {
    auto &all = loaded().scripted;
    for (const auto &[list, number, script] : behaviours) {
        if (!is_script_path(script)) {
            say(mod, "\"" + script + "\" is not a script of the mod's");
            continue;
        }
        std::erase_if(all, [&, &list = list, number = number](const ScriptedRecord &record) {
            return record.list == list && record.area == area && record.number == number;
        });
        all.push_back({loaded().mods[mod].id, list, area, number, script});
    }
}

// Area 17 -> "CHR1/M17.T"
std::string creature_archive(int area) {
    std::array<char, 16> name{};
    std::snprintf(name.data(), name.size(), "CHR%d/M%02d.T", area / 10, area);
    return name.data();
}

// The five files of a kind of creature (model, textures, sounds, a second model) put with this area's, but where a mod
// has a file of its own
void borrow_creature(std::size_t mod, int area, const port::area::Borrowed &one, Owners &owners) {
    constexpr int kFilesEach = 5;
    const std::string from = creature_archive(one.area < 0 ? area : one.area);
    const std::string to = creature_archive(area);
    for (int file = 0; file < kFilesEach; file++) {
        std::size_t size = 0;
        const std::unique_ptr<unsigned char, Freed> bytes(port_disc_read_original(from.c_str(), one.from * kFilesEach + file, &size));
        const std::span<const std::uint8_t> data(bytes.get(), size);
        const int member = one.type * kFilesEach + file;
        if (owner_of(owners, to, member) != owners.end()) {
            continue;
        }
        std::string problem = make_room(to, member);
        if (problem.empty() && (size > 0 || member < port_disc_member_count(to.c_str()))) {
            problem = put_on_disc(to, member, data, has_valid_checksum(data));
        }
        if (!problem.empty()) {
            say(mod, "creature_types " + std::to_string(one.type) + ": its model is left out: " + problem);
            return;
        }
    }
}

void apply_names(std::size_t mod, const std::vector<port::area::Text> &texts) {
    constexpr const char *kNames = "COM/STAT.T";
    std::map<std::string, std::map<int, std::string>> kinds;
    for (const auto &[kind, number, text] : texts) {
        kinds[kind][number] = text;
    }
    for (const auto &[kind, given] : kinds) {
        const std::vector<NameTable> tables = name_tables(kind);
        if (tables.empty()) {
            say(mod, "names: there are none for " + kind);
        }
        for (const NameTable &table : tables) {
            std::size_t size = 0;
            const std::unique_ptr<unsigned char, Freed> bytes(port_disc_read_member(kNames, table.member, &size));
            std::vector<std::uint8_t> member(bytes.get(), bytes.get() + size);
            std::string problem = put_names(member, table, given);
            if (problem.empty()) {
                problem = put_on_disc(kNames, table.member, member, true);
            }
            if (!problem.empty()) {
                say(mod, "names: " + problem);
                break; // (the same for its other font)
            }
        }
    }
}

void apply_rings(std::size_t mod, const std::vector<port::area::RingSpells> &given) {
    constexpr const char *kNames = "COM/STAT.T";
    if (given.empty()) {
        return;
    }
    std::map<int, unsigned> rings;
    for (const auto &[item, spells] : given) {
        rings[item] = spells;
    }
    std::size_t size = 0;
    const std::unique_ptr<unsigned char, Freed> bytes(port_disc_read_member(kNames, kRingsMember, &size));
    std::vector<std::uint8_t> member(bytes.get(), bytes.get() + size);
    std::string problem = put_ring_spells(member, rings);
    if (problem.empty()) {
        problem = put_on_disc(kNames, kRingsMember, member, true);
    }
    if (!problem.empty()) {
        say(mod, "spells: " + problem);
    }
}

// `number`: the area, -1 the shared lists
void apply_list_changes(std::size_t mod, const fs::path &path, int number, Owners &owners) {
    using port::area::File;
    constexpr std::uintmax_t kMostBytes = 16u << 20;
    const std::string name = path.filename().string();
    const auto json = read_file(path, kMostBytes);
    auto area = open_area(port_disc_read_member, number);
    auto disc = open_area(port_disc_read_original, number);
    if (!disc) {
        disc = area; // (an area of the mods' own: as it was made)
    }
    if (!json || !area) {
        say(mod, name + " is left out: " + (json ? "there is no such area" : "it cannot be read"));
        return;
    }
    const auto before = *area;
    const auto changed = port::area::apply_changes(
        *area, {*disc, [](int other) { return open_area(port_disc_read_original, other); }}, {reinterpret_cast<const char *>(json->data()), json->size()});
    if (!changed.read) {
        say(mod, name + ": it is not a file of changes");
    }
    const std::string start = name + ": ";
    for (const std::string &problem : changed.problems) {
        say(mod, start + problem);
    }
    port_areas_switch_off(number, changed.events_off);
    if (changed.events_off != 0) { // (an exact state is of a game that ran without them)
        const std::string what = "events_off " + std::to_string(number) + " " + std::to_string(changed.events_off);
        std::uint64_t &all = loaded().fingerprint;
        all = hash_of({reinterpret_cast<const std::uint8_t *>(what.data()), what.size()}, all);
    }
    keep_behaviours(mod, number, changed.behaviours);
    for (const auto &one : changed.borrowed) {
        borrow_creature(mod, number, one, owners);
    }
    apply_names(mod, changed.texts);
    apply_rings(mod, changed.rings);
    for (const auto &[item, model] : changed.held) {
        loaded().held[item] = model;
    }
    for (const File file : {File::blocks, File::tables, File::shared}) {
        if (area->bytes(file) != before.bytes(file)) {
            const std::string problem = put_on_disc(kAreaArchive, port::area::member_of(file, number), area->bytes(file), true);
            if (!problem.empty()) {
                say(mod, std::string(start).append("it is left out: ").append(problem));
            }
        }
    }
}

// ---- Areas the disc does not have -----------------------------------------------------------------------------------

std::vector<std::uint8_t> read_bytes(ReadMember read, int member) {
    std::size_t size = 0;
    const std::unique_ptr<unsigned char, Freed> bytes(read(kAreaArchive, member, &size));
    return {bytes.get(), bytes.get() + size};
}

fs::path list_changes_of(const Mod &mod, int area) {
    std::array<char, 16> name{};
    std::snprintf(name.data(), name.size(), "%03d.json", area);
    return mod.folder / "maps" / name.data();
}

// Everything an area has besides the map the mod brings, but what the mod has files of its own for. What is wrong, "" nothing.
std::string complete_area(int area, const port::area::NewArea &wanted) {
    using namespace port::area;
    // An area whose code only moves its creatures: a new one runs it, and has scripts for what happens in it
    constexpr int kPlainArea = 5;
    constexpr int kTitle = 0, kCode = 2, kLists = 3, kSounds = 7, kMusic = 8;
    const std::pair<int, std::vector<std::uint8_t>> parts[] = {
        {kTitle, empty_title()},
        {kCode, read_bytes(port_disc_read_original, kPlainArea * 10 + kCode)},
        {kLists, empty_tables()},
        {kSounds, read_bytes(port_disc_read_original, wanted.sounds * 10 + kSounds)},
        {kMusic, read_bytes(port_disc_read_original, wanted.music * 10 + kMusic)},
    };
    for (const auto &[part, bytes] : parts) {
        const int member = area * 10 + part;
        if (part != kCode && !read_bytes(port_disc_read_member, member).empty()) {
            continue;
        }
        if (bytes.empty()) {
            return "there is no area whose sounds or music it asks for";
        }
        if (std::string problem = put_on_disc(kAreaArchive, member, bytes, part != kTitle); !problem.empty()) {
            return problem;
        }
    }
    return "";
}

void add_area(std::size_t mod, int number) {
    using namespace port::area;
    constexpr int kBlocks = 1, kDrawn = 4, kWalked = 5, kPictures = 6;
    const auto part = [number](int file) { return read_bytes(port_disc_read_member, number * 10 + file); };
    const std::vector<std::uint8_t> blocks = part(kBlocks), drawn = part(kDrawn), walked = part(kWalked);
    const std::string start = "area " + std::to_string(number) + " is left out: ";
    std::string problem = number > kMostNewArea ? "a new area's number is " + std::to_string(kMostNewArea) + " at most"
                          : part(kPictures).empty() ? "it has no pictures"
                                                    : map_problem({blocks, drawn, walked});
    if (!problem.empty()) {
        say(mod, start + problem);
        return;
    }
    const auto json = read_file(list_changes_of(loaded().mods[mod], number), kMostMemberBytes);
    std::vector<std::string> problems;
    const NewArea wanted = read_new_area(
        json ? std::string_view(reinterpret_cast<const char *>(json->data()), json->size()) : std::string_view(), problems);
    for (const std::string &one : problems) {
        say(mod, one);
    }
    problem = complete_area(number, wanted);
    if (!problem.empty()) {
        say(mod, start + problem);
        return;
    }
    PortAddedArea added{number, wanted.light, {}, wanted.sight_percent, wanted.start ? 1 : 0, {}, wanted.start ? wanted.start->heading : 0};
    std::ranges::copy(wanted.light_percent, std::begin(added.light_percent));
    if (wanted.start) {
        std::ranges::copy(wanted.start->feet, std::begin(added.start));
    }
    port_areas_add(&added);
    port_log("[mods]   area %d is new\n", number);
}

// Those with a map of a mod's where the disc has none
void add_areas(const Owners &owners) {
    constexpr int kDrawn = 4, kFilesEach = 10;
    for (const auto &[archive, member, mod] : owners) {
        if (archive == kAreaArchive && member % kFilesEach == kDrawn && member / kFilesEach < port::area::kAreas &&
            read_bytes(port_disc_read_original, member).empty()) {
            add_area(mod, member / kFilesEach);
        }
    }
}

// Several mods' changes to one area are all made: the later mod's where they are of the same field
void apply_lists(std::size_t mod, Owners &owners) {
    const fs::path &folder = loaded().mods[mod].folder;
    std::error_code error;
    if (fs::exists(folder / "shared.json", error)) {
        apply_list_changes(mod, folder / "shared.json", -1, owners);
    }
    for (int number = 0; number < port::area::kAreas; number++) {
        if (const fs::path path = list_changes_of(loaded().mods[mod], number); fs::exists(path, error)) {
            apply_list_changes(mod, path, number, owners);
        }
    }
}

void apply_file(std::size_t mod, const MemberFile &file, Owners &owners) {
    const std::string what = file.archive + " " + std::to_string(file.member);
    std::string problem;
    const std::vector<std::uint8_t> data = contents(file, problem);
    if (problem.empty()) {
        problem = make_room(file.archive, file.member);
    }
    if (problem.empty()) {
        problem = put_on_disc(file.archive, file.member, data, true);
    }
    if (!problem.empty()) {
        say(mod, what + " is left out: " + problem);
        return;
    }
    const auto before = owner_of(owners, file.archive, file.member);
    if (before == owners.end()) {
        owners.push_back({file.archive, file.member, mod});
        return;
    }
    port_log("[mods]   %s is used, not the one from %s\n", what.c_str(), loaded().mods[before->mod].id.c_str());
    loaded().replaced_by[before->mod] = loaded().mods[mod].name;
    before->mod = mod;
}

// The files of a mod, over those of the mods before it
void apply_files(std::size_t mod, Owners &owners) {
    std::vector<std::string> problems;
    const std::vector<MemberFile> files = member_files(loaded().mods[mod], problems);
    for (const std::string &problem : problems) {
        say(mod, problem);
    }
    for (const MemberFile &file : files) {
        apply_file(mod, file, owners);
    }
}

void keep_weapons(std::size_t mod) {
    std::error_code error;
    for (const auto &entry : fs::directory_iterator(loaded().mods[mod].folder / "held", error)) {
        const fs::path &path = entry.path();
        const std::string item = path.stem().string();
        int number = 0;
        const auto [end, wrong] = std::from_chars(item.data(), item.data() + item.size(), number);
        if (path.extension() != ".bin" || wrong != std::errc() || end != item.data() + item.size()) {
            continue;
        }
        auto model = read_file(path, kMostMemberBytes);
        auto picture = read_file(fs::path(path).replace_extension(".tim"), kMostMemberBytes);
        if (!model || !picture) {
            say(mod, "held/" + item + " is left out: its .bin or .tim cannot be read");
            continue;
        }
        loaded().weapons.insert_or_assign(number, Weapon{mod, std::move(*model), std::move(*picture)});
    }
}

// Those whose picture cannot be placed are left out
void place_weapons(AddedTextures &textures) {
    auto &weapons = loaded().weapons;
    for (auto one = weapons.begin(); one != weapons.end();) {
        auto &[item, weapon] = *one;
        const std::string problem = textures.add(weapon.model, weapon.picture);
        if (!problem.empty()) {
            say(weapon.mod, "held/" + std::to_string(item) + " is left out: " + problem);
            one = weapons.erase(one);
            continue;
        }
        std::uint64_t &all = loaded().fingerprint;
        all = hash_of(weapon.model, hash_of(weapon.picture, all + static_cast<std::uint64_t>(item)));
        ++one;
    }
}

// Which member after a model its picture is in, by how many files its archive has for each model
struct ModelFiles {
    std::string_view archive; // how its name begins
    int each, picture;
};
// (an object has no picture of its own on the disc; the game does not read its third file)
constexpr std::array<ModelFiles, 3> kModelFiles = {{{"COM/ITEM.T", 2, 1}, {"COM/MO.T", 3, 2}, {"CHR", 5, 1}}};

// Pictures of the mods' own models that ask for it are put in memory of the port's, with their models pointed at them
void place_pictures(const Owners &owners) {
    AddedTextures textures;
    for (const auto &[archive, member, mod] : owners) {
        const auto files = std::ranges::find_if(kModelFiles, [&archive = archive](const ModelFiles &one) { return archive.starts_with(one.archive); });
        if (files == kModelFiles.end() || member % files->each != files->picture) {
            continue;
        }
        const auto read = [&archive = archive](int number) {
            std::size_t size = 0;
            const std::unique_ptr<unsigned char, Freed> bytes(port_disc_read_member(archive.c_str(), number, &size));
            return std::vector<std::uint8_t>(bytes.get(), bytes.get() + size);
        };
        const std::vector<std::uint8_t> picture = read(member);
        if (!AddedTextures::asks(picture)) {
            continue;
        }
        std::vector<std::uint8_t> model = read(member - files->picture);
        std::string problem = textures.add(model, picture);
        if (problem.empty()) {
            problem = put_on_disc(archive, member - files->picture, model, true);
        }
        if (problem.empty()) {
            const std::array<std::uint8_t, 4> none{}; // (a picture file of no pictures: the game reads one for every item)
            problem = put_on_disc(archive, member, none, true);
        }
        if (!problem.empty()) {
            say(mod, std::string(archive).append(" ").append(std::to_string(member - files->picture)).append(": ").append(problem));
        }
    }
    place_weapons(textures);
    std::ranges::copy(textures.memory(), std::begin(vram_added));
}

std::string why_not_used(const Mod &mod) {
    switch (mod.standing) {
    case Standing::other_game:
        return "This mod is for another game.";
    case Standing::unreadable:
        return "Its mod.json is missing or cannot be read.";
    case Standing::needs_other:
        return "It needs " + mod.missing + ", which is not on.";
    case Standing::used:
    case Standing::off:
        break;
    }
    return "";
}

void install_packages(const fs::path &folder) {
    for (const Installed &one : install_waiting(folder)) {
        port_log("[mods] %s: %s%s\n", one.file.c_str(), one.id.empty() ? "not installed. " : ("installed as " + one.id + ". ").c_str(),
                 one.problem.c_str());
    }
}

bool chosen_on(const Mod &mod) {
    return is_on(mod, loaded().choices);
}

// ---- What the player sets (port/include/port/mod_settings.h) ----

const Mod *used_mod(const char *id) {
    const auto &mods = loaded().mods;
    const auto found = std::ranges::find_if(mods, [id](const Mod &mod) { return mod.id == id && mod.standing == Standing::used; });
    return found != mods.end() ? &*found : nullptr;
}

const Setting *setting_named(const Mod *mod, const char *key) {
    if (mod == nullptr) {
        return nullptr;
    }
    const auto found = std::ranges::find(mod->settings, key, &Setting::key);
    return found != mod->settings.end() ? &*found : nullptr;
}

int value_of(const Mod &mod, const Setting &setting) {
    const auto choice = loaded().choices.find(mod.id);
    if (choice == loaded().choices.end()) {
        return setting.otherwise;
    }
    const auto value = choice->second.settings.find(setting.key);
    return value != choice->second.settings.end() ? allowed(setting, value->second) : setting.otherwise;
}

// The mod's keys as actions of the controls, which are read from settings.ini after this
void add_keys(const Mod &mod) {
    for (const Key &key : mod.keys) {
        const int action = port_controls_add_action(("mod." + mod.id + "." + key.key).c_str(), key.label.c_str(), key.bound.c_str());
        if (action < 0) {
            port_log("[mods] %s: the key \"%s\" is left out: all mods together have %d at most, and a mod's folder no = or #\n",
                     mod.id.c_str(), key.key.c_str(), PORT_CONTROLS_MOST_ADDED);
            continue;
        }
        loaded().keys.push_back({mod.id, key.key, action});
    }
}

bool can_use(const Mod &mod) { return mod.standing != Standing::other_game && mod.standing != Standing::unreadable; }

} // namespace

std::vector<Mod> port::mods::used_mods() {
    std::vector<Mod> out;
    std::ranges::copy_if(loaded().mods, std::back_inserter(out), [](const Mod &mod) { return mod.standing == Standing::used; });
    return out;
}

const std::vector<ScriptedRecord> &port::mods::scripted_records() { return loaded().scripted; }

extern "C" int port_mods_parse_option(int argc, char **argv, int *i) {
    if (std::strcmp(argv[*i], "--mods") != 0 || *i + 1 >= argc) {
        return 0;
    }
    loaded().given = argv[++*i];
    return 1;
}

extern "C" const char *port_mods_usage(void) {
    return "mods (docs/MODS.md):\n"
           "  --mods DIR|none   the mods folder (default with a window: mods in the data folder; headless: none)\n"
           "  --watch-scripts   load a mod's scripts again when they change on disk\n"
           "  --mod-changes ARCHIVE:MEMBER:FILE:OUT  write FILE as its differences from the disc's, then exit\n";
}

extern "C" void port_mods_open(int headless) {
    Loaded &state = loaded();
    if (state.given == "none" || (state.given.empty() && headless)) {
        return;
    }
    state.choices_file = data_folder() / "mods.json";
    state.choices = read_choices(state.choices_file);
    state.folder = state.given.empty() ? (data_folder() / "mods").string() : state.given;
    if (state.given.empty()) {
        std::error_code error; // (one that cannot be made has no mods)
        fs::create_directories(state.folder, error);
    }
    install_packages(state.folder);
    state.mods = read_mods(state.folder, state.choices);
    state.problems.resize(state.mods.size());
    state.replaced_by.resize(state.mods.size());
    Owners owners;
    for (std::size_t i = 0; i < state.mods.size(); i++) {
        const Mod &mod = state.mods[i];
        if (mod.standing != Standing::used) {
            state.problems[i] = why_not_used(mod);
            port_log("[mods] %s: %s\n", mod.id.c_str(), mod.standing == Standing::off ? "off" : state.problems[i].c_str());
            continue;
        }
        port_log("[mods] %s %s\n", mod.id.c_str(), mod.version.c_str());
        for (const std::string &problem : mod.problems) {
            port_log("[mods]   %s\n", problem.c_str());
        }
        add_keys(mod);
        apply_files(i, owners);
    }
    add_areas(owners);
    for (std::size_t i = 0; i < state.mods.size(); i++) { // (over the files, whichever mod has those)
        if (state.mods[i].standing == Standing::used) {
            apply_lists(i, owners);
            keep_weapons(i);
        }
    }
    place_pictures(owners);
    // A plugin is somewhere else in memory at each start, and an exact state has what it hooked: only this start's own load
    if (std::ranges::any_of(state.mods, [](const Mod &mod) { return mod.standing == Standing::used && !mod.plugins.empty(); })) {
        std::random_device random;
        const std::array<std::uint8_t, 4> this_start = {static_cast<std::uint8_t>(random()), static_cast<std::uint8_t>(random()),
                                                        static_cast<std::uint8_t>(random()), static_cast<std::uint8_t>(random())};
        state.fingerprint = hash_of(this_start, state.fingerprint);
    }
}

extern "C" int port_mods_make_changes(const char *what) {
    const std::string text = what;
    const std::size_t archive_end = text.find(':');
    const std::size_t member_end = archive_end == std::string::npos ? archive_end : text.find(':', archive_end + 1);
    const std::size_t file_end = text.rfind(':'); // (a Windows path of FILE has a ":" of its own; OUT may not)
    if (member_end == std::string::npos || file_end <= member_end) {
        port_log("[mods] --mod-changes ARCHIVE:MEMBER:FILE:OUT\n");
        return -1;
    }
    const std::string archive = text.substr(0, archive_end);
    const std::string number = text.substr(archive_end + 1, member_end - archive_end - 1);
    const auto made = read_file(text.substr(member_end + 1, file_end - member_end - 1), kMostMemberBytes);
    std::size_t size = 0;
    const std::unique_ptr<unsigned char, Freed> original(
        port_disc_read_original(archive.c_str(), static_cast<int>(std::strtol(number.c_str(), nullptr, 10)), &size));
    if (!made || original == nullptr) {
        port_log("[mods] %s\n", made ? "the disc has no such member" : "the file cannot be read");
        return -1;
    }
    const std::vector<std::uint8_t> changes = make_delta({original.get(), size}, *made);
    std::ofstream out(text.substr(file_end + 1), std::ios::binary);
    out.write(reinterpret_cast<const char *>(changes.data()), static_cast<std::streamsize>(changes.size()));
    out.close();
    port_log("[mods] %s %s: %zu bytes, %zu of them changes\n", archive.c_str(), number.c_str(), made->size(), changes.size());
    return out ? 0 : -1;
}

extern "C" int port_mods_held_model(int item, int model) {
    const auto found = loaded().held.find(item);
    return found != loaded().held.end() ? found->second : model;
}

extern "C" void port_mods_hold(int item, unsigned char *hand, int room) {
    const auto found = loaded().weapons.find(item);
    if (found == loaded().weapons.end()) {
        return;
    }
    const auto made = with_weapon({hand, static_cast<std::size_t>(room)}, found->second.model);
    if (made.empty() || made.size() > static_cast<std::size_t>(room)) {
        port_log("[mods] the weapon of item %d is not used: %s\n", item, made.empty() ? "no hand can hold it" : "it is too large");
        return;
    }
    std::ranges::copy(made, hand);
}

extern "C" unsigned long long port_mods_fingerprint(void) { return loaded().fingerprint; }

extern "C" const char *port_mods_folder(void) { return loaded().folder.c_str(); }

extern "C" int port_mods_count(void) { return static_cast<int>(loaded().mods.size()); }

extern "C" PortMod port_mods_get(int index) {
    const auto at = static_cast<std::size_t>(index);
    const Mod &mod = loaded().mods.at(at);
    return {mod.id.c_str(), mod.name.c_str(), mod.version.c_str(), mod.author.c_str(), mod.description.c_str(),
            can_use(mod) && chosen_on(mod) ? 1 : 0, mod.standing == Standing::used ? 1 : 0, can_use(mod) ? 1 : 0,
            loaded().problems[at].c_str(), loaded().replaced_by[at].c_str()};
}

extern "C" int port_mods_set_on(int index, int on) {
    Loaded &state = loaded();
    state.choices[state.mods.at(static_cast<std::size_t>(index)).id].on = on != 0;
    return write_choices(state.choices_file, state.choices) ? 0 : -1;
}

extern "C" int port_mods_is_package(const char *path) {
    std::string end = fs::path(path).extension().string();
    std::ranges::transform(end, end.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return end == kPackageExtension ? 1 : 0;
}

extern "C" const char *port_mods_take_package(const char *path) {
    Loaded &state = loaded();
    const std::string_view text = path;
    const fs::path file(std::u8string(text.begin(), text.end()));
    if (state.folder.empty()) {
        return "Not installed: mods are off (--mods none).";
    }
    std::string problem;
    const auto package = read_package(file, problem);
    if (!package) {
        state.taken = "Not installed. " + problem;
        return state.taken.c_str();
    }
    std::error_code error;
    const fs::path to = fs::path(state.folder) / file.filename();
    if (!fs::equivalent(file, to, error)) { // (one that lies there already is as good as taken)
        fs::copy_file(file, to, fs::copy_options::overwrite_existing, error);
        if (error) {
            return "Not installed: the mods folder cannot be written.";
        }
    }
    state.package_waits = true;
    state.taken = package->name + " will be installed when Zeptar starts again.";
    return state.taken.c_str();
}

extern "C" int port_mods_restart_needed(void) {
    if (loaded().package_waits) {
        return 1;
    }
    const auto &mods = loaded().mods;
    return std::any_of(mods.begin(), mods.end(), [](const Mod &mod) {
        return can_use(mod) && chosen_on(mod) == (mod.standing == Standing::off);
    }) ? 1 : 0;
}

extern "C" int port_mods_setting(const char *mod, const char *key, int *value) {
    const Mod *found = used_mod(mod);
    const Setting *setting = setting_named(found, key);
    if (setting == nullptr) {
        return 0;
    }
    *value = value_of(*found, *setting);
    return 1;
}

extern "C" int port_mods_set_setting(const char *mod, const char *key, int value) {
    Loaded &state = loaded();
    const Mod *found = used_mod(mod);
    const Setting *setting = setting_named(found, key);
    if (setting == nullptr) {
        return 0;
    }
    value = allowed(*setting, value);
    if (value == value_of(*found, *setting)) {
        return 1; // (nothing to write)
    }
    state.choices[found->id].settings[setting->key] = value;
    if (!write_choices(state.choices_file, state.choices)) {
        port_log("[mods] %s: mods.json could not be written\n", found->id.c_str());
    }
    return 1;
}

extern "C" int port_mods_key_count(void) { return static_cast<int>(loaded().keys.size()); }

extern "C" PortModKey port_mods_key(int number) {
    const KeyInUse &key = loaded().keys.at(static_cast<std::size_t>(number));
    return {key.mod.c_str(), key.key.c_str(), key.action};
}

extern "C" int port_mods_key_action(const char *mod, const char *key) {
    const auto &keys = loaded().keys;
    const auto found = std::ranges::find_if(keys, [mod, key](const KeyInUse &one) { return one.mod == mod && one.key == key; });
    return found != keys.end() ? found->action : -1;
}

extern "C" int port_mods_setting_count(int mod) {
    const Mod &one = loaded().mods.at(static_cast<std::size_t>(mod));
    return one.standing == Standing::used ? static_cast<int>(one.settings.size()) : 0;
}

extern "C" PortModSetting port_mods_setting_get(int mod, int setting) {
    const Mod &one = loaded().mods.at(static_cast<std::size_t>(mod));
    const Setting &its = one.settings.at(static_cast<std::size_t>(setting));
    return {its.key.c_str(), its.label.c_str(), its.help.c_str(), static_cast<PortModSettingKind>(its.kind),
            its.least, its.most, its.step, value_of(one, its)};
}

extern "C" const char *port_mods_setting_choice(int mod, int setting, int choice) {
    const Setting &its = loaded().mods.at(static_cast<std::size_t>(mod)).settings.at(static_cast<std::size_t>(setting));
    return its.choices.at(static_cast<std::size_t>(choice)).c_str();
}

static_assert(static_cast<int>(SettingKind::toggle) == PORT_MOD_TOGGLE && static_cast<int>(SettingKind::choice) == PORT_MOD_CHOICE &&
              static_cast<int>(SettingKind::number) == PORT_MOD_NUMBER);
