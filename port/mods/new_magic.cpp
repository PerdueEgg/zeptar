#include "new_magic.hpp"

#include <algorithm>
#include <charconv>
#include <utility>

#include "keys.hpp"
#include "message_table.hpp"
#include "new_items.hpp"

namespace port::mods {

namespace {

bool is_players(int number) {
    constexpr int kNameless = 2; // (every third of the disc's is empty)
    return number >= 0 && number < PORT_MAGIC_DISC && number % 3 != kNameless;
}

// A magic's models: how many, then the length and bytes of each. The game has eight places for them, and one buffer.
std::string wrong_with_model(std::span<const std::uint8_t> file) {
    constexpr std::size_t kMostBytes = 0x4000, kMostParts = 8, kHeader = 4;
    const auto word = [&file](std::size_t at) {
        return static_cast<std::size_t>(file[at]) | static_cast<std::size_t>(file[at + 1]) << 8 | static_cast<std::size_t>(file[at + 2]) << 16 |
               static_cast<std::size_t>(file[at + 3]) << 24;
    };
    if (file.size() > kMostBytes) {
        return "model.bin is over 16384 bytes";
    }
    const std::size_t parts = file.size() < kHeader ? 0 : word(0) & 0xFFFF;
    std::size_t at = kHeader;
    for (std::size_t part = 0; part < parts && parts <= kMostParts; part++) {
        const std::size_t bytes = at + 4 <= file.size() ? word(at) : 0;
        if (bytes < 4 || bytes % 4 != 0 || bytes > file.size() - at) {
            return "model.bin is not a magic's models";
        }
        at += bytes;
    }
    return parts >= 1 && parts <= kMostParts ? "" : "model.bin is not a magic's models";
}

std::string wrong_with(PortMagicFile file, std::span<const std::uint8_t> bytes) {
    constexpr PictureRoom kCast{768, 256, 64, 256, 256, 502, 256, 4}; // (where a hand's are put; the left's are beside them)
    constexpr PictureRoom kIcon{0, 0, 1024, 512, 0, 0, 1024, 512};
    constexpr std::size_t kMostSounds = 4096;
    constexpr std::string_view kBank = "pBAV";
    switch (file) {
    case PORT_MAGIC_MODEL:
        return wrong_with_model(bytes);
    case PORT_MAGIC_PICTURES:
        return are_pictures_within(bytes, kCast) ? "" : "model.tim is not pictures at the places the disc's magic has them";
    case PORT_MAGIC_SOUNDS:
        return bytes.size() <= kMostSounds && bytes.size() > kBank.size() && std::equal(kBank.begin(), kBank.end(), bytes.begin())
                   ? ""
                   : "sounds.bin is not a sound bank of at most 4096 bytes";
    default:
        return are_pictures_within(bytes, kIcon) ? "" : "it is not a picture";
    }
}

} // namespace

std::string NewMagics::add(std::string_view mod, std::string_view key, std::string_view copy_of) {
    if (!is_key(key)) {
        return kKeyRule;
    }
    const std::string name = full_key(mod, key);
    if (number_of(mod, name) >= 0) {
        return "there is one of that name";
    }
    const int from = number_of(mod, copy_of);
    const NewMagic *source = find(from);
    if (source == nullptr && !is_players(from)) {
        return "\"copy_of\" is one of the player's magics on the disc, or a new one named before it";
    }
    if (limit() >= PORT_MAGIC_ROOM) {
        return "there is no room for another magic";
    }
    NewMagic made;
    made.key = name;
    made.like = source != nullptr ? source->like : from;
    magics_.push_back(std::move(made));
    return "";
}

int NewMagics::number_of(std::string_view mod, std::string_view name) const {
    int number = 0;
    const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), number);
    if (error == std::errc() && end == name.data() + name.size()) {
        return (number >= 0 && number < PORT_MAGIC_DISC) || find(number) != nullptr ? number : -1;
    }
    const auto found = std::ranges::find(magics_, full_key(mod, name), &NewMagic::key);
    return found != magics_.end() ? PORT_MAGIC_FIRST + static_cast<int>(found - magics_.begin()) : -1;
}

const NewMagic *NewMagics::find(int number) const {
    return number >= PORT_MAGIC_FIRST && number - PORT_MAGIC_FIRST < static_cast<int>(magics_.size())
               ? &magics_[static_cast<std::size_t>(number - PORT_MAGIC_FIRST)]
               : nullptr;
}

NewMagic *NewMagics::find(int number) { return const_cast<NewMagic *>(std::as_const(*this).find(number)); }

int NewMagics::limit() const { return magics_.empty() ? PORT_MAGIC_DISC : PORT_MAGIC_FIRST + static_cast<int>(magics_.size()); }

void NewMagics::copy(int from, int to) {
    const NewMagic *source = find(from);
    NewMagic *made = find(to);
    if (source == nullptr || made == nullptr || source == made) {
        return;
    }
    for (std::size_t file = 0; file < PORT_MAGIC_FILES; file++) {
        if (made->files[file].empty()) {
            made->files[file] = source->files[file];
        }
    }
    if (made->shot.model.empty()) {
        made->shot = source->shot;
    }
    if (!made->glows) {
        made->glows = source->glows;
    }
    if (!made->tint) {
        made->tint = source->tint;
    }
    for (std::size_t text = 0; text < PORT_ITEM_TEXTS; text++) {
        if (made->texts[text].empty()) {
            made->texts[text] = source->texts[text];
            made->codes[text] = source->codes[text];
        }
    }
}

std::string NewMagics::set_text(int number, PortItemText text, const std::string &given) {
    NewMagic *magic = find(number);
    if (magic == nullptr) {
        return "there is no such magic";
    }
    constexpr int kWideFont = 4; // (STAT.T's member)
    std::array<std::vector<std::uint16_t>, PORT_ITEM_FONTS> codes;
    for (const NameTable &table : name_tables(text == PORT_ITEM_NAME ? "magic" : "descriptions")) {
        const PortItemFont font = table.member == kWideFont ? PORT_ITEM_FONT_WIDE : PORT_ITEM_FONT_SMALL;
        if (text == PORT_ITEM_DESCRIPTION && font == PORT_ITEM_FONT_SMALL) {
            continue; // (only the status screen says what a magic is)
        }
        std::string problem;
        codes[font] = text_codes(table, text == PORT_ITEM_DESCRIPTION ? for_info_page(given) : given, problem);
        if (!problem.empty()) {
            return problem;
        }
    }
    magic->texts[text] = given;
    magic->codes[text] = std::move(codes);
    return "";
}

std::string NewMagics::set_file(int number, PortMagicFile file, std::vector<std::uint8_t> bytes) {
    NewMagic *magic = find(number);
    std::string problem = magic == nullptr ? "there is no such magic" : wrong_with(file, bytes);
    if (problem.empty()) {
        magic->files[file] = std::move(bytes);
    }
    return problem;
}

const std::vector<int> *NewMagics::given_by(int ring) const {
    const auto found = rings_.find(ring);
    return found != rings_.end() ? &found->second : nullptr;
}

NewMagics &new_magic() {
    static NewMagics magics;
    return magics;
}

} // namespace port::mods

using port::mods::new_magic;

extern "C" int port_magic_limit(void) { return new_magic().limit(); }

extern "C" int port_magic_is_new(int magic) { return new_magic().find(magic) != nullptr ? 1 : 0; }

extern "C" int port_magic_like(int magic) {
    const auto *found = new_magic().find(magic);
    return found != nullptr ? found->like : magic;
}

extern "C" int port_magic_has_own_shot(int magic) {
    const auto *found = new_magic().find(magic);
    return found != nullptr && !found->shot.model.empty() ? 1 : 0;
}

extern "C" const char *port_magic_key(int magic) {
    const auto *found = new_magic().find(magic);
    return found != nullptr ? found->key.c_str() : nullptr;
}

extern "C" int port_magic_number(const char *key) { return new_magic().number_of("", key); }

extern "C" int port_magic_file(int magic, PortMagicFile file) {
    // (as the game reckons them: player_load_magic, menu_equip_info_run, equip_load_slot_picture)
    constexpr int kCast = 740, kFilesEach = 4, kWords = 995, kIcons = 977;
    if (const auto *found = new_magic().find(magic); found != nullptr && found->members[file] > 0) {
        return found->members[file];
    }
    const int like = port_magic_like(magic);
    return file == PORT_MAGIC_WORDS ? kWords + like : file == PORT_MAGIC_ICON ? kIcons + like : kCast + like * kFilesEach + file;
}

extern "C" const unsigned short *port_magic_text(int magic, PortItemText text, PortItemFont font) {
    const auto *found = new_magic().find(magic);
    return found != nullptr && !found->codes[text][font].empty() ? found->codes[text][font].data() : nullptr;
}

extern "C" int port_magic_of_ring(int ring, unsigned short *out) {
    const auto *magics = new_magic().given_by(ring);
    if (magics == nullptr && port_item_spells(ring) == nullptr) { // (it gives what its like does)
        magics = new_magic().given_by(port_item_like(ring));
    }
    if (magics == nullptr) {
        return 0;
    }
    const std::size_t count = std::min<std::size_t>(magics->size(), PORT_MAGIC_OF_RING);
    std::transform(magics->begin(), magics->begin() + static_cast<std::ptrdiff_t>(count), out,
                   [](int magic) { return static_cast<unsigned short>(magic); });
    return static_cast<int>(count);
}
