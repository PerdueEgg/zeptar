// port/include/port/disc_files.h: members replaced and added on a disc, read back the way the game reads them.
// Without arguments, on a made-up .iso with two archives. With a disc's path (st_mods_disc): the game's own, where every
// member of every archive that was not changed must read as before.
#include <port/disc.h>
#include <port/disc_files.h>
#include <port/host.h>

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

extern "C" void port_log(const char *format, ...) {
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);
}

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
constexpr std::size_t kSector = 2048;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

// ---- A made-up disc ----

void put32(Bytes &to, std::size_t at, std::size_t value) {
    for (std::size_t i = 0; i < 4; i++) {
        to[at + i] = static_cast<unsigned char>(value >> (8 * i));
    }
}

// One ISO 9660 directory record; the length of it
std::size_t record(Bytes &disc, std::size_t at, const std::string &name, std::size_t lba, std::size_t size, bool folder) {
    const std::size_t length = (33 + name.size() + 1) / 2 * 2;
    disc[at] = static_cast<unsigned char>(length);
    put32(disc, at + 2, lba);
    put32(disc, at + 10, size);
    disc[at + 25] = folder ? 2 : 0;
    disc[at + 32] = static_cast<unsigned char>(name.size());
    std::copy(name.begin(), name.end(), disc.begin() + static_cast<std::ptrdiff_t>(at + 33));
    return length;
}

// An archive of one-sector members, each filled with `first`, `first` + 1, ...
void archive(Bytes &disc, std::size_t lba, int members, unsigned char first) {
    unsigned char *table = &disc[lba * kSector];
    table[0] = static_cast<unsigned char>(members + 1);
    for (int n = 0; n <= members; n++) {
        table[2 + n * 2] = static_cast<unsigned char>(1 + n);
    }
    for (int n = 0; n < members; n++) {
        std::memset(table + (static_cast<std::size_t>(n) + 1) * kSector, first + n, kSector);
    }
}

// \ST\COM\A.T (3 members) and \ST\COM\B.T (2)
void write_disc(const fs::path &path) {
    Bytes disc(32 * kSector);
    unsigned char *volume = &disc[16 * kSector];
    volume[0] = 1;
    std::memcpy(volume + 1, "CD001", 5);
    record(disc, 16 * kSector + 156, std::string(1, '\0'), 17, kSector, true);
    record(disc, 17 * kSector, "ST", 18, kSector, true);
    record(disc, 18 * kSector, "COM", 19, kSector, true);
    const std::size_t next = record(disc, 19 * kSector, "A.T;1", 20, 4 * kSector, false);
    record(disc, 19 * kSector + next, "B.T;1", 24, 3 * kSector, false);
    archive(disc, 20, 3, 10);
    archive(disc, 24, 2, 20);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char *>(disc.data()), static_cast<std::streamsize>(disc.size()));
}

// ---- As the game reads ----

Bytes member(const std::string &name, int number) {
    std::size_t size = 0;
    unsigned char *data = port_disc_read_member(name.c_str(), number, &size);
    Bytes out(data, data + size);
    std::free(data);
    return out;
}

int put(const std::string &name, int number, const Bytes &data, int checksum = 0) {
    std::array<char, 200> why{};
    const int result = port_disc_put_member(name.c_str(), number, data.data(), data.size(), checksum, why.data(), why.size());
    CHECK((result == 0) == (why[0] == 0));
    return result;
}

// The last word is the sum of the others (cd_checksum_mismatch)
bool checksum_right(const Bytes &data) {
    std::uint32_t sum = 0x12345678;
    const auto word = [&data](std::size_t at) {
        std::uint32_t value = 0;
        std::memcpy(&value, &data[at], 4);
        return value;
    };
    for (std::size_t at = 0; at + 4 < data.size(); at += 4) {
        sum += word(at);
    }
    return !data.empty() && word(data.size() - 4) == sum;
}

void made_up() {
    const fs::path path = fs::temp_directory_path() / "st_mods_disc_test.iso";
    write_disc(path);
    CHECK(port_disc_open(path.string().c_str()) == 0);
    CHECK(port_disc_member_count("COM/A.T") == 3 && port_disc_member_count("com\\b.t") == 2);
    CHECK(port_disc_member_count("COM/C.T") == -1);
    CHECK(member("COM/A.T", 1) == Bytes(kSector, 11));

    unsigned lba = 0, size = 0;
    CHECK(put("COM/A.T", 1, Bytes(3 * kSector, 0xAA)) == 0);
    CHECK(put("com\\b.t", 2, Bytes(5, 0xBB), 1) == 0);
    CHECK(port_disc_find("\\ST\\COM\\A.T;1", &lba, &size) == 0 && lba == 32 && size == 6 * kSector);
    CHECK(member("COM/A.T", 0) == Bytes(kSector, 10) && member("COM/A.T", 2) == Bytes(kSector, 12));
    CHECK(member("COM/A.T", 1) == Bytes(3 * kSector, 0xAA));
    CHECK(member("COM/B.T", 1) == Bytes(kSector, 21));
    CHECK(port_disc_member_count("COM/B.T") == 3 && checksum_right(member("COM/B.T", 2)));
    CHECK(put("COM/A.T", 0, Bytes(kSector * 2, 0xCC)) == 0); // (B.T moves on)
    std::size_t length = 0;
    unsigned char *original = port_disc_read_original("COM/A.T", 1, &length);
    CHECK(Bytes(original, original + length) == Bytes(kSector, 11));
    std::free(original);
    CHECK(port_disc_read_original("COM/B.T", 2, &length) == nullptr && length == 0);
    CHECK(member("COM/A.T", 1) == Bytes(3 * kSector, 0xAA) && member("COM/B.T", 0) == Bytes(kSector, 20));

    CHECK(put("COM/C.T", 0, Bytes(1)) != 0 && put("COM/A.T", 9, Bytes(1)) != 0);
    std::array<unsigned char, 2340> raw;
    CHECK(port_disc_read_raw(32 + 7 + 4, raw.data()) != 0); // past the last archive
    port_disc_files_forget();
    CHECK(port_disc_find("\\ST\\COM\\A.T;1", &lba, &size) == 0 && lba == 20);
    CHECK(member("COM/A.T", 1) == Bytes(kSector, 11));
    std::error_code still_open; // (the disc stays open, and Windows keeps such a file: the next run writes it anew)
    fs::remove(path, still_open);
}

void the_games(const char *disc) {
    CHECK(port_disc_open(disc) == 0);
    std::vector<std::string> archives = {"COM/FDAT.T", "COM/MO.T", "COM/STAT.T", "COM/ITEM.T", "CHR1/M17.T"};
    std::map<std::string, std::vector<Bytes>> before;
    for (const std::string &name : archives) {
        const int count = port_disc_member_count(name.c_str());
        CHECK(count > 0);
        for (int n = 0; n < count; n++) {
            before[name].push_back(member(name, n));
        }
    }
    // the maid's place: a creature's model, larger than the disc's, and it has a checksum
    CHECK(checksum_right(before["CHR1/M17.T"][5]));
    for (const std::string &name : archives) {
        Bytes larger = before[name][5];
        larger.resize(larger.size() + 3 * kSector, 0x77);
        CHECK(put(name, 5, larger) == 0);
        CHECK(put(name, port_disc_member_count(name.c_str()), Bytes(100, 0x55), 1) == 0);
    }
    for (const std::string &name : archives) {
        const std::vector<Bytes> &was = before[name];
        for (std::size_t n = 0; n < was.size(); n++) {
            CHECK(n == 5 || member(name, static_cast<int>(n)) == was[n]);
        }
        const Bytes now = member(name, 5);
        CHECK(now.size() == was[5].size() + 3 * kSector);
        CHECK(!checksum_right(was[5]) || checksum_right(now));
        CHECK(checksum_right(member(name, static_cast<int>(was.size()))));
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc > 1) {
        the_games(argv[1]);
    } else {
        made_up();
    }
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
