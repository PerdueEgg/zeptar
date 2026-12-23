// An area taken from the disc for the editor (port/include/port/area_export.h)
#include <port/area_export.h>

#include <port/areas.h>
#include <port/disc_files.h>
#include <port/host.h>
extern "C" {
#include <port/names.h>
}

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <set>
#include <string>

#include "area_changes.hpp"
#include "area_file.hpp"
#include "area_images.hpp"
#include "area_models.hpp"
#include "glb_file.hpp"
#include "new_area.hpp"

namespace {

using namespace port::area;
using Bytes = std::vector<std::uint8_t>;

constexpr const char *kAreaArchive = "COM/FDAT.T";
constexpr int kCommonImages = 481;

struct Freed {
    void operator()(unsigned char *bytes) const { std::free(bytes); }
};

Bytes read_member(const std::string &archive, int member) {
    std::size_t size = 0;
    const std::unique_ptr<unsigned char, Freed> bytes(port_disc_read_member(archive.c_str(), member, &size));
    return {bytes.get(), bytes.get() + size};
}

std::string named(const char *kind, int number) { return std::string(kind) + "_" + std::to_string(number); }
std::string text_or_none(const char *text) { return text != nullptr ? text : ""; }

std::optional<Area> read_area(int number) {
    Bytes tables = read_member(kAreaArchive, member_of(File::tables, number));
    if (tables.empty()) {
        return std::nullopt;
    }
    return Area::open(read_member(kAreaArchive, member_of(File::blocks, number)), std::move(tables),
                      read_member(kAreaArchive, member_of(File::shared, number)));
}

// One the disc does not have, with nothing in it
std::optional<Area> new_area(int number) {
    constexpr std::size_t kBlocksBytes = 63488;
    return Area::open(Bytes(kBlocksBytes, 0), empty_tables(), read_member(kAreaArchive, member_of(File::shared, number)));
}

// The different values of a field in the list's records that are in use
std::set<int> used(const Area &area, const char *list_name, const char *field) {
    const List &list = *find_list(list_name);
    std::set<int> out;
    for (int i = 0; i < list.count; i++) {
        if (!area.is_free(list, i)) {
            out.insert(static_cast<int>(area.get(list, i, *find_field(list, field))));
        }
    }
    return out;
}

struct Shown {
    std::set<int> objects, items; // the kinds whose models are wanted
};

Shown shown_in(const Area &area) { return {used(area, "objects", "type"), used(area, "items", "item")}; }

// For an area a mod is to fill: every item, and the objects that do not need the pictures of an area of the disc
Shown shown_in_new_area() {
    VideoMemory memory;
    memory.load_images(read_member(kAreaArchive, kCommonImages));
    Shown out;
    for (int type = 0; type < find_list("object_types")->count; type++) {
        const Model model = standing_model(read_member("COM/MO.T", type * 3));
        if (std::ranges::all_of(model, [&memory](const Surface &surface) { return memory.has_palette(surface.clut); })) {
            out.objects.insert(type);
        }
    }
    for (int item = 0; item < find_list("item_types")->count; item++) {
        out.items.insert(item);
    }
    return out;
}

Bytes models_of(const Area &area, int number, const Shown &shown) {
    VideoMemory memory;
    for (const int member : {kCommonImages, number * 10, number * 10 + 6}) {
        memory.load_images(read_member(kAreaArchive, member));
    }
    GlbFile out;
    const Bytes drawn = read_member(kAreaArchive, number * 10 + 4), walked = read_member(kAreaArchive, number * 10 + 5);
    for (int part = 0; part < part_count(drawn); part++) {
        out.add(named("part", part), drawn_part(drawn, part), memory);
    }
    for (int part = 0; part < part_count(walked); part++) {
        out.add(named("walked", part), walked_part(walked, part), memory);
    }
    for (const int type : shown.objects) {
        out.add(named("object", type), standing_model(read_member("COM/MO.T", type * 3)), memory);
    }
    // (creatures and items bring textures of their own, into places the area leaves them)
    const std::string archive = "CHR" + std::to_string(number / 10) + "/M" + (number < 10 ? "0" : "") + std::to_string(number) + ".T";
    for (int type = 0; type < find_list("creature_types")->count; type++) {
        VideoMemory with_its_own = memory;
        with_its_own.load_tims(read_member(archive, type * 5 + 1));
        out.add(named("creature", type), standing_model(read_member(archive, type * 5)), with_its_own);
    }
    const List &item_types = *find_list("item_types");
    std::set<int> item_models;
    for (const int item : shown.items) {
        if (item < item_types.count) {
            item_models.insert(static_cast<int>(area.get(item_types, item, *find_field(item_types, "model"))));
        }
    }
    for (const int model : item_models) {
        VideoMemory with_its_own = memory;
        with_its_own.load_tims(read_member("COM/ITEM.T", model * 2 + 1));
        out.add(named("item", model), standing_model(read_member("COM/ITEM.T", model * 2)), with_its_own);
    }
    return out.finish();
}

bool write(const std::filesystem::path &path, std::span<const std::uint8_t> bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) {
        port_log("[export] %s cannot be written\n", path.string().c_str());
    }
    return static_cast<bool>(out);
}

bool write(const std::filesystem::path &path, const std::string &text) {
    return write(path, {reinterpret_cast<const std::uint8_t *>(text.data()), text.size()});
}

int export_list(const std::filesystem::path &folder) {
    const std::unique_ptr<cJSON, void (*)(cJSON *)> list(cJSON_CreateArray(), cJSON_Delete);
    for (int number = 0; number < kAreas; number++) {
        if (read_area(number)) {
            cJSON *entry = cJSON_CreateObject();
            cJSON_AddItemToArray(list.get(), entry);
            cJSON_AddNumberToObject(entry, "area", number);
            cJSON_AddStringToObject(entry, "title", text_or_none(st_names_area(number)).c_str());
        }
    }
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_Print(list.get()), cJSON_free);
    return text && write(folder / "areas.json", std::string(text.get())) ? 0 : -1;
}

int export_area(int number, const std::filesystem::path &folder) {
    const bool is_new = number == PORT_AREAS_FIRST || (number <= kMostNewArea && read_member(kAreaArchive, member_of(File::tables, number)).empty());
    const auto area = is_new ? new_area(number) : read_area(number);
    if (!area) {
        port_log("[export] there is no area %d\n", number);
        return -1;
    }
    const Names names{text_or_none(st_names_area(number)), [](int kind) { return text_or_none(st_names_creature(kind)); },
                      [](int item) { return text_or_none(st_names_item(item)); },
                      [](int magic) { return text_or_none(st_names_spell(magic)); }, st_names_ring_spells};
    return write(folder / "area.json", export_json(*area, number, names)) && write(folder / "area.glb", models_of(*area, number, is_new ? shown_in_new_area() : shown_in(*area))) ? 0 : -1;
}

} // namespace

extern "C" int port_area_export(const char *what) {
    const std::string text = what;
    const std::size_t end = text.find(':');
    const std::string which = text.substr(0, end);
    int number = -1;
    const auto [stopped, error] = std::from_chars(which.data(), which.data() + which.size(), number);
    const bool is_number = error == std::errc() && stopped == which.data() + which.size() && number >= 0 && (number < kAreas || number == PORT_AREAS_FIRST);
    if (end == std::string::npos || !(is_number || which == "list")) {
        port_log("[export] --area-export AREA|list:DIR, AREA from 0 to %d, or %d: what a mod's area with a name starts from\n", kAreas - 1, PORT_AREAS_FIRST);
        return -1;
    }
    const std::filesystem::path folder = text.substr(end + 1);
    return is_number ? export_area(number, folder) : export_list(folder);
}
