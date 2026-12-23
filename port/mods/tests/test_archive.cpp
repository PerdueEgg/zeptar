// port/mods/archive.hpp, on made-up archives: read, members replaced by larger and smaller ones and added, every sector
// where the table says, checksums, and what is refused.
#include "../archive.hpp"

#include <cstdio>
#include <utility>

namespace {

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

// Members of these lengths in sectors, each sector filled with its member's number + 1
Bytes made_up(const std::vector<int> &lengths) {
    Bytes out(kSectorBytes);
    unsigned at = 1;
    const auto entry = [&out](std::size_t n, unsigned value) {
        out[n * 2] = static_cast<std::uint8_t>(value);
        out[n * 2 + 1] = static_cast<std::uint8_t>(value >> 8);
    };
    entry(0, static_cast<unsigned>(lengths.size()) + 1);
    for (std::size_t member = 0; member < lengths.size(); member++) {
        entry(member + 1, at);
        at += static_cast<unsigned>(lengths[member]);
        out.insert(out.end(), static_cast<std::size_t>(lengths[member]) * kSectorBytes, static_cast<std::uint8_t>(member + 1));
    }
    entry(lengths.size() + 1, at);
    return out;
}

Archive opened(const Bytes &disc) {
    return *Archive::read(std::span(disc).first(kSectorBytes), static_cast<std::uint32_t>(disc.size() / kSectorBytes));
}

// The archive as the game would read it, sector by sector
Bytes whole(const Archive &archive, const Bytes &disc) {
    Bytes out;
    for (std::uint32_t sector = 0; sector < archive.sectors(); sector++) {
        const Archive::Place place = archive.place(sector);
        const auto from = place.bytes.empty() ? std::span(disc).subspan(place.disc_sector * kSectorBytes, kSectorBytes) : place.bytes;
        out.insert(out.end(), from.begin(), from.end());
    }
    return out;
}

// A member found through the table in the bytes, as the game finds it
Bytes member_of(const Bytes &archive, std::size_t member) {
    const auto start = [&archive](std::size_t n) { return (std::size_t{archive[2 + n * 2]} | std::size_t{archive[3 + n * 2]} << 8) * kSectorBytes; };
    return Bytes(archive.begin() + static_cast<std::ptrdiff_t>(start(member)), archive.begin() + static_cast<std::ptrdiff_t>(start(member + 1)));
}

void unchanged() {
    const Bytes disc = made_up({2, 0, 3, 1});
    const Archive archive = opened(disc);
    CHECK(archive.members() == 4);
    CHECK(archive.on_disc(2).first == 3 && archive.on_disc(2).count == 3);
    CHECK(whole(archive, disc) == disc);
}

void replaced() {
    const Bytes disc = made_up({2, 0, 3, 1});
    Archive archive = opened(disc);
    CHECK(archive.put(0, Bytes(5 * kSectorBytes, 0xAA), false).empty()); // larger
    CHECK(archive.put(2, Bytes(10, 0xBB), false).empty());               // smaller, not whole sectors
    CHECK(archive.put(1, Bytes(kSectorBytes, 0xCC), false).empty());     // one that was empty
    const Bytes now = whole(archive, disc);
    CHECK(now.size() == (1 + 5 + 1 + 1 + 1) * kSectorBytes);
    CHECK(member_of(now, 0) == Bytes(5 * kSectorBytes, 0xAA));
    CHECK(member_of(now, 1) == Bytes(kSectorBytes, 0xCC));
    Bytes padded(kSectorBytes, 0);
    std::fill_n(padded.begin(), 10, std::uint8_t{0xBB});
    CHECK(member_of(now, 2) == padded);
    CHECK(member_of(now, 3) == Bytes(kSectorBytes, 4)); // (the disc's, further on than it was)
    CHECK(archive.put(0, Bytes(1, 0xDD), false).empty()); // a later mod's, over the first
    CHECK(member_of(whole(archive, disc), 0)[0] == 0xDD && archive.sectors() == 5);
}

void added() {
    const Bytes disc = made_up({1, 1});
    Archive archive = opened(disc);
    CHECK(!archive.put(3, Bytes(1), false).empty());
    CHECK(archive.put(2, Bytes(kSectorBytes + 1, 0xEE), false).empty());
    CHECK(archive.members() == 3 && archive.on_disc(2).count == 0);
    CHECK(member_of(whole(archive, disc), 2).size() == 2 * kSectorBytes);
    CHECK(member_of(whole(archive, disc), 1) == Bytes(kSectorBytes, 2));
}

void checksums() {
    const Bytes disc = made_up({1});
    Archive archive = opened(disc);
    CHECK(!has_valid_checksum(member_of(disc, 0)));
    for (const std::size_t size : {std::size_t{1}, kSectorBytes - 4, kSectorBytes - 3, kSectorBytes, kSectorBytes + 1}) {
        CHECK(archive.put(0, Bytes(size, 0x5A), true).empty());
        const Bytes member = member_of(whole(archive, disc), 0);
        CHECK(has_valid_checksum(member));
        CHECK(member.size() == (size == kSectorBytes || size <= kSectorBytes - 4 ? 1 : 2) * kSectorBytes);
    }
    CHECK(!has_valid_checksum({}) && !has_valid_checksum(Bytes(5)));
}

// An area without creatures: its archive is there, with nothing in it
void begun() {
    const Bytes disc(kSectorBytes, 0);
    Archive archive = opened(disc);
    CHECK(archive.members() == 0 && archive.sectors() == 1);
    CHECK(archive.put(0, Bytes(kSectorBytes, 0xAB), false).empty());
    CHECK(archive.put(1, {}, false).empty());
    CHECK(archive.members() == 2 && archive.sectors() == 2);
    CHECK(archive.place(1).bytes[0] == 0xAB);
}

void refused() {
    const Bytes disc = made_up({1, 2});
    const auto read = [](const Bytes &from, std::uint32_t sectors) { return Archive::read(from, sectors).has_value(); };
    const Bytes table(disc.begin(), disc.begin() + kSectorBytes);
    CHECK(read(table, 4));
    CHECK(!read(table, 3));                        // past the file's end
    CHECK(!read(Bytes(kSectorBytes, 0xFF), 9999)); // more entries than a sector holds
    CHECK(!read(Bytes(10), 1));
    Bytes backwards = table;
    std::swap(backwards[2], backwards[4]);
    CHECK(!read(backwards, 4));
    Archive archive = opened(disc);
    CHECK(!archive.put(-1, Bytes(1), false).empty());
    CHECK(!archive.put(0, Bytes(65535 * kSectorBytes), false).empty()); // more than 16 bits of sectors
    CHECK(whole(archive, disc) == disc);                                // (and nothing was changed)
    const Bytes full = made_up(std::vector<int>(kMostEntries - 1, 1));
    Archive most = opened(full);
    CHECK(most.put(0, Bytes(1), false).empty());
    while (most.starts().size() < kMostLongEntries) {
        if (!most.put(most.members(), {}, false).empty()) {
            break;
        }
    }
    CHECK(most.starts().size() == kMostLongEntries && !most.put(most.members(), {}, false).empty());
}

// More members than the first sector can name: it has the first 1023 entries, starts() has them all
void longer_than_its_sector() {
    const Bytes disc = made_up(std::vector<int>(kMostEntries - 1, 1));
    Archive archive = opened(disc);
    for (const std::uint8_t value : {7, 8, 9}) {
        CHECK(archive.put(archive.members(), Bytes(kSectorBytes, value), false).empty());
    }
    const Bytes now = whole(archive, disc);
    CHECK(now[0] == (kMostEntries & 0xFF) && now[1] == kMostEntries >> 8);
    CHECK(archive.starts().size() == kMostEntries + 3);
    CHECK(member_of(now, kMostEntries - 2) == Bytes(kSectorBytes, static_cast<std::uint8_t>(kMostEntries - 1)));
    const std::uint32_t last = archive.starts()[kMostEntries + 1];
    CHECK(archive.place(last).bytes[0] == 9 && archive.sectors() == last + 1);
}

} // namespace

int main() {
    unchanged();
    begun();
    replaced();
    added();
    checksums();
    refused();
    longer_than_its_sector();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
