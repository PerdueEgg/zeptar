#include "book_pages.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#include "cJSON.h"

namespace port::mods {

namespace {

struct JsonGone {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};

// A figure of a CreatureBookEntry (game/menu/menu.h)
struct Figure {
    std::string_view name;
    std::size_t at;    // its byte
    std::size_t bytes; // 1 or 2
    double unit;       // how much of the game's number one is
    int most;
};
constexpr std::array<Figure, 8> kFigures = {{{"hp", 2, 2, 1, 9999},
                                             {"soul_points", 1, 1, 1, 99},
                                             {"height_mm", 4, 2, 1, 32767}, // (shown in feet and inches)
                                             {"weight_kg", 6, 2, 10, 32767}, // (shown in pounds)
                                             {"weapon_attack", 8, 2, 1, 999},
                                             {"magic_attack", 12, 2, 1, 999},
                                             {"weapon_defense", 16, 2, 1, 999},
                                             {"magic_defense", 20, 2, 1, 999}}};
constexpr std::size_t kTypeAt = 0, kAbilitiesAt = 24, kAttributesAt = 28;
constexpr int kAttributes = 14, kMostAttribute = 99, kAbilitiesShown = 3;
// By their numbers in the record, as the disc's messages have them
// ("" is one the disc has no word for)
constexpr std::array<std::string_view, 16> kTypes = {"demon king", "demon", "bug", "gel", "plant", "battle demon", "earth elemental", "fire elemental",
                                                     "undead", "water elemental", "unknown", "", "beast", "", "shadow", "high demon"};
struct Ability {
    std::string_view name;
    unsigned number;
};
constexpr std::array<Ability, 8> kAbilities = {{{"laugh", 1}, {"scream", 2}, {"hurl rock", 3}, {"mp drain", 4}, {"warp", 5}, {"curse", 6}, {"darkness", 9}, {"drain", 12}}};

using Bytes = std::array<std::uint8_t, sizeof(BookFigures)>;

void put(Bytes &out, std::size_t at, std::size_t bytes, unsigned value) {
    for (std::size_t i = 0; i < bytes; i++) {
        out[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
}

class Reader {
public:
    Reader(Bytes &out, std::vector<std::string> &problems) : out_(out), problems_(problems) {}

    void figure(const Figure &figure, const cJSON *value) {
        const double given = cJSON_IsNumber(value) ? value->valuedouble * figure.unit : -1;
        if (!(given >= 0 && given <= figure.most)) {
            say(std::string(figure.name) + " is a number up to " + std::to_string(static_cast<int>(figure.most / figure.unit)));
            return;
        }
        put(out_, figure.at, figure.bytes, static_cast<unsigned>(std::lround(given)));
        if (figure.at >= 8) {
            put(out_, figure.at + 2, 2, 0); // (the like's second number of the pair)
        }
    }

    void type(const cJSON *value) {
        const auto found = std::ranges::find(kTypes, text_of(value));
        if (found == kTypes.end() || found->empty()) {
            say("there is no such \"type\"");
            return;
        }
        put(out_, kTypeAt, 1, static_cast<unsigned>(found - kTypes.begin()));
    }

    void abilities(const cJSON *value) {
        unsigned all = 0;
        int count = 0;
        const cJSON *one = nullptr;
        cJSON_ArrayForEach(one, value) {
            const auto found = std::ranges::find(kAbilities, text_of(one), &Ability::name);
            if (found == kAbilities.end() || count == kAbilitiesShown) {
                say(found == kAbilities.end() ? "there is no such ability" : "a page has three abilities at most");
                return;
            }
            all |= found->number << (8 * count++);
        }
        put(out_, kAbilitiesAt, 4, all);
    }

    void attributes(const cJSON *value) {
        if (!cJSON_IsArray(value) || cJSON_GetArraySize(value) != kAttributes) {
            say("\"attributes\" are 14 numbers");
            return;
        }
        const cJSON *one = nullptr;
        std::size_t at = kAttributesAt;
        cJSON_ArrayForEach(one, value) {
            const double given = cJSON_IsNumber(one) ? one->valuedouble : -1;
            if (!(given >= 0 && given <= kMostAttribute)) {
                say("an attribute is a number up to 99");
                return;
            }
            put(out_, at++, 1, static_cast<unsigned>(given));
        }
    }

    void say(const std::string &problem) { problems_.push_back("\"book\": " + problem); }

    static std::string_view text_of(const cJSON *value) { return cJSON_IsString(value) ? value->valuestring : ""; }

private:
    Bytes &out_;
    std::vector<std::string> &problems_;
};

void put_word(std::vector<std::uint8_t> &out, std::uint32_t value) {
    for (int i = 0; i < 4; i++) {
        out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
}

std::uint32_t word_at(std::span<const std::uint8_t> in, std::size_t at) {
    return in[at] | static_cast<std::uint32_t>(in[at + 1]) << 8 | static_cast<std::uint32_t>(in[at + 2]) << 16 | static_cast<std::uint32_t>(in[at + 3]) << 24;
}

constexpr std::uint32_t kTim = 0x10;

// One picture of 16 bits a pixel, and the nothing after it that ends a file of them (the game puts it where it wants it)
void put_tim(std::vector<std::uint8_t> &out, std::span<const std::uint16_t> pixels, int width, int height) {
    constexpr std::uint32_t kSixteenBits = 2, kHeader = 12;
    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    const std::size_t bytes = (count * 2 + 3) / 4 * 4;
    put_word(out, kTim);
    put_word(out, kSixteenBits);
    put_word(out, static_cast<std::uint32_t>(kHeader + bytes));
    put_word(out, 0);
    put_word(out, static_cast<std::uint32_t>(width) | static_cast<std::uint32_t>(height) << 16);
    for (std::size_t i = 0; i < bytes / 2; i++) {
        const std::uint16_t pixel = i < count && i < pixels.size() ? pixels[i] : std::uint16_t{0};
        out.push_back(static_cast<std::uint8_t>(pixel));
        out.push_back(static_cast<std::uint8_t>(pixel >> 8));
    }
    put_word(out, 0);
}

// The picture the disc's pages have their text on: 256 * 50 of 16 colours
constexpr int kTextHalves = 64, kTextRows = 50;
constexpr std::size_t kTextColoursAt = 8 + 12, kTextColoursBytes = 32, kTextPixelsAt = 8 + 44 + 12, kTextPixelBytes = std::size_t{kTextHalves} * 2 * kTextRows;

std::vector<std::uint8_t> empty_text_picture() {
    constexpr std::uint32_t kFourBitsAndColours = 8, kColoursBytes = 12 + 32;
    std::vector<std::uint8_t> out;
    put_word(out, kTim);
    put_word(out, kFourBitsAndColours);
    put_word(out, kColoursBytes);
    put_word(out, 0);
    put_word(out, 16 | 1u << 16);
    out.resize(out.size() + 32);
    put_word(out, static_cast<std::uint32_t>(12 + kTextPixelBytes));
    put_word(out, 0);
    put_word(out, static_cast<std::uint32_t>(kTextHalves) | static_cast<std::uint32_t>(kTextRows) << 16);
    out.resize(out.size() + kTextPixelBytes + 4);
    return out;
}

} // namespace

ReadBookPage read_book_page(std::string_view record, const BookFigures &like) {
    ReadBookPage out;
    const std::unique_ptr<cJSON, JsonGone> json(cJSON_ParseWithLength(record.data(), record.size()));
    const cJSON *book = cJSON_GetObjectItemCaseSensitive(json.get(), "book");
    if (book == nullptr) {
        return out;
    }
    Bytes bytes{};
    std::memcpy(bytes.data(), like.data(), bytes.size());
    Reader reader(bytes, out.problems);
    out.page.emplace();
    if (const cJSON *hp = cJSON_GetObjectItemCaseSensitive(json.get(), "max_hp")) {
        put(bytes, kFigures[0].at, kFigures[0].bytes, static_cast<unsigned>(std::clamp(cJSON_IsNumber(hp) ? hp->valuedouble : 0.0, 0.0, 9999.0)));
    }
    const bool is_object = cJSON_IsObject(book);
    if (!is_object) {
        reader.say("it is an object: {\"text\": \"...\"}");
    }
    for (const cJSON *value = is_object ? book->child : nullptr; value != nullptr; value = value->next) {
        const std::string_view name = value->string != nullptr ? value->string : "";
        const auto figure = std::ranges::find(kFigures, name, &Figure::name);
        if (figure != kFigures.end()) {
            reader.figure(*figure, value);
        } else if (name == "text") {
            out.page->text = Reader::text_of(value);
        } else if (name == "type") {
            reader.type(value);
        } else if (name == "abilities") {
            reader.abilities(value);
        } else if (name == "attributes") {
            reader.attributes(value);
        } else {
            reader.say("it has no " + std::string(name));
        }
    }
    std::memcpy(out.page->figures.data(), bytes.data(), bytes.size());
    return out;
}

std::vector<std::uint8_t> book_cell(std::span<const std::uint16_t> pixels) {
    std::vector<std::uint8_t> out;
    put_tim(out, pixels, kBookCellWidth, kBookCellHeight);
    return out;
}

std::vector<std::uint8_t> book_pictures(std::span<const std::uint16_t> pixels) {
    std::vector<std::uint8_t> picture;
    put_tim(picture, pixels, kBookPictureWidth, kBookPictureHeight);
    std::vector<std::uint8_t> out;
    put_word(out, static_cast<std::uint32_t>(picture.size())); // (where the second begins, from here on)
    out.insert(out.end(), picture.begin(), picture.end());
    const std::vector<std::uint8_t> text = empty_text_picture();
    put_word(out, static_cast<std::uint32_t>(text.size()));
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

std::vector<std::uint8_t> without_text(std::vector<std::uint8_t> member) {
    if (member.size() < 4) {
        return member;
    }
    const std::size_t second = std::size_t{4} + word_at(member, 0) + 4; // (a length is before each)
    if (second > member.size() || member.size() - second < kTextPixelsAt + kTextPixelBytes || word_at(member, second) != kTim) {
        return member;
    }
    std::fill_n(member.begin() + static_cast<std::ptrdiff_t>(second + kTextColoursAt), kTextColoursBytes, std::uint8_t{0}); // (0 is not drawn)
    std::fill_n(member.begin() + static_cast<std::ptrdiff_t>(second + kTextPixelsAt), kTextPixelBytes, std::uint8_t{0});
    return member;
}

} // namespace port::mods
