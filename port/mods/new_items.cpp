#include "new_items.hpp"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <utility>

#include <port/host.h>

#include "message_table.hpp"

namespace port::mods {

namespace {

constexpr std::size_t kLongestKey = 48;

std::optional<int> whole_number(std::string_view text) {
    int number = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    return error == std::errc() && end == text.data() + text.size() ? std::optional(number) : std::nullopt;
}

// Small letters, digits and _ after a letter: it is a folder's name and a part of a script's text
bool is_key(std::string_view key) {
    const auto letter = [](char c) { return c >= 'a' && c <= 'z'; };
    return !key.empty() && key.size() <= kLongestKey && letter(key.front()) &&
           std::ranges::all_of(key, [&](char c) { return letter(c) || (c >= '0' && c <= '9') || c == '_'; });
}

// Lines as wide as the equip info page's half, without the signs its font does not have
std::string for_info_page(std::string_view text) {
    constexpr std::size_t kLetters = 30;
    constexpr std::string_view kMissing = ",;:!?*=#&|<>\"[]";
    std::string out;
    std::size_t line = 0;
    while (!text.empty()) {
        const std::size_t end = text.find_first_of(" \n");
        std::string word(text.substr(0, end));
        std::erase_if(word, [&](char c) { return kMissing.find(c) != std::string_view::npos; });
        if (line > 0 && line + 1 + word.size() > kLetters) {
            out += '\n';
            line = 0;
        }
        out += (line > 0 && !word.empty() ? " " : "") + word;
        line += (line > 0 ? 1 : 0) + word.size();
        const bool ends_line = end != std::string_view::npos && text[end] == '\n';
        if (ends_line) {
            out += '\n';
            line = 0;
        }
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    }
    return out;
}

std::string full_name(std::string_view mod, std::string_view name) {
    return name.find('/') != std::string_view::npos ? std::string(name) : std::string(mod).append("/").append(name);
}

} // namespace

std::string NewItems::add(std::string_view mod, std::string_view key, std::string_view copy_of) {
    if (!is_key(key)) {
        return "a name is small letters, digits and _, and begins with a letter";
    }
    const std::string name = full_name(mod, key);
    if (number_of(mod, name) >= 0) {
        return "there is one of that name";
    }
    const int from = number_of(mod, copy_of);
    if (from < 0) {
        return "\"copy_of\" is an item of the disc, or a new one named before it";
    }
    if (limit() >= PORT_ITEMS_ROOM) {
        return "there is no room for another item";
    }
    const NewItem *source = find(from);
    NewItem made;
    made.key = name;
    made.like = source != nullptr ? source->like : from;
    items_.push_back(std::move(made));
    return "";
}

int NewItems::number_of(std::string_view mod, std::string_view name) const {
    if (const auto number = whole_number(name)) {
        return *number >= 0 && (*number < PORT_ITEMS_DISC || find(*number) != nullptr) ? *number : -1;
    }
    const auto found = std::ranges::find(items_, full_name(mod, name), &NewItem::key);
    return found != items_.end() ? PORT_ITEMS_FIRST + static_cast<int>(found - items_.begin()) : -1;
}

const NewItem *NewItems::find(int number) const {
    const int at = number - PORT_ITEMS_FIRST;
    return at >= 0 && at < static_cast<int>(items_.size()) ? &items_[static_cast<std::size_t>(at)] : nullptr;
}

NewItem *NewItems::find(int number) { return const_cast<NewItem *>(std::as_const(*this).find(number)); }

int NewItems::limit() const { return items_.empty() ? PORT_ITEMS_DISC : PORT_ITEMS_FIRST + static_cast<int>(items_.size()); }

void NewItems::copy(int from, int to) {
    const NewItem *source = find(from);
    NewItem *made = find(to);
    if (source == nullptr || made == nullptr || source == made) {
        return;
    }
    if (!made->model) {
        made->model = source->model;
    }
    if (!made->icon) {
        made->icon = source->icon;
        made->use_picture = source->use_picture;
    }
    if (!made->spells) {
        made->spells = source->spells;
    }
    for (std::size_t text = 0; text < PORT_ITEM_TEXTS; text++) {
        if (made->texts[text].empty()) {
            made->texts[text] = source->texts[text];
            made->codes[text] = source->codes[text];
        }
    }
}

std::string NewItems::set_text(int number, PortItemText text, const std::string &given) {
    NewItem *item = find(number);
    if (item == nullptr) {
        return "there is no such item";
    }
    std::array<std::vector<std::uint16_t>, PORT_ITEM_FONTS> codes;
    for (const NameTable &table : name_tables(text == PORT_ITEM_NAME ? "items" : "descriptions")) {
        constexpr int kSmallFont = 3; // (STAT.T's member)
        const PortItemFont font = table.member == kSmallFont ? PORT_ITEM_FONT_SMALL : PORT_ITEM_FONT_WIDE;
        const bool on_info_page = text == PORT_ITEM_DESCRIPTION && font == PORT_ITEM_FONT_WIDE;
        std::string problem;
        codes[font] = text_codes(table, on_info_page ? for_info_page(given) : given, problem);
        if (!problem.empty()) {
            return problem;
        }
    }
    item->texts[text] = given;
    item->codes[text] = std::move(codes);
    return "";
}

void NewItems::set_use_picture(int number, std::span<const std::uint8_t> picture) {
    if (NewItem *item = find(number)) {
        const std::size_t words = (picture.size() + 3) / 4;
        item->use_picture.assign(1 + words, 0);
        item->use_picture[0] = static_cast<std::uint32_t>(words * 4);
        std::memcpy(item->use_picture.data() + 1, picture.data(), picture.size());
    }
}

NewItems &new_items() {
    static NewItems items;
    return items;
}

} // namespace port::mods

using port::mods::new_items;

extern "C" int port_items_limit(void) { return new_items().limit(); }

extern "C" int port_item_is_new(int item) { return new_items().find(item) != nullptr ? 1 : 0; }

extern "C" int port_item_like(int item) {
    const auto *found = new_items().find(item);
    return found != nullptr ? found->like : item;
}

extern "C" int port_item_is_gear(int item) {
    constexpr int kMoney = 266; // (the disc's gear is before it)
    return port_item_like(item) < kMoney ? 1 : 0;
}

extern "C" const char *port_item_key(int item) {
    const auto *found = new_items().find(item);
    return found != nullptr ? found->key.c_str() : nullptr;
}

extern "C" int port_item_number(const char *key) { return new_items().number_of("", key); }

extern "C" int port_item_durability(int item) {
    const auto *found = new_items().find(item);
    return found != nullptr ? found->durability : 0;
}

extern "C" int port_item_model(int item, int own) {
    const auto *found = new_items().find(item);
    return found != nullptr ? found->model.value_or(own) : own;
}

extern "C" int port_item_picture_slot(int model, int *next) {
    constexpr int kSlots = 16;
    if (new_items().is_picture_kept(model)) {
        return 0;
    }
    if (*next == kSlots) {
        port_log("[mods] this area has over %d kinds of item on the ground with pictures in the game's own memory: some look wrong\n", kSlots);
    }
    return (*next)++ % kSlots;
}

extern "C" int port_item_icon(int item, int own) {
    const auto *found = new_items().find(item);
    return found != nullptr ? found->icon.value_or(own) : own;
}

extern "C" int port_item_equip_picture(int item, int first) {
    const auto *found = new_items().find(item);
    return found != nullptr && found->equip_picture ? *found->equip_picture : port_item_like(item) + first;
}

extern "C" const unsigned int *port_item_use_picture(int item) {
    const auto *found = new_items().find(item);
    return found != nullptr && !found->use_picture.empty() ? found->use_picture.data() : nullptr;
}

extern "C" const unsigned short *port_item_text(int item, PortItemText text, PortItemFont font) {
    const auto *found = new_items().find(item);
    return found != nullptr && !found->codes[text][font].empty() ? found->codes[text][font].data() : nullptr;
}

extern "C" const unsigned int *port_item_spells(int item) {
    const auto *found = new_items().find(item);
    return found != nullptr && found->spells ? &*found->spells : nullptr;
}
