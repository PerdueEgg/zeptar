// One of the disc's archives (\ST\COM\FDAT.T, \ST\CHR1\M17.T, ...) with members replaced or added by mods.
//
// An archive's first sector is its table: a 16-bit count of entries, then for each entry the sector a member starts at,
// counted from the archive's start. A member ends where the next starts, so the last entry is the archive's end and there
// is one member less than entries. The game reads one sector of table: 1023 entries at most. An archive that mods made longer
// has the first 1023 there, and the port gives the game the whole table (port_disc_long_table).
//
// A rebuilt archive is a new table and the members one after another; those no mod changed are still read off the disc.
// No game, no disc and no files here: tested by itself (port/mods/tests/test_archive.cpp).
#ifndef PORT_MODS_ARCHIVE_HPP
#define PORT_MODS_ARCHIVE_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace port::mods {

inline constexpr std::size_t kSectorBytes = 2048;
inline constexpr std::size_t kMostEntries = kSectorBytes / 2 - 1; // in the sector
inline constexpr std::size_t kMostLongEntries = 17000;             // with the port's table

// The checksum most members carry in their last word (cd_checksum_mismatch): the game reads one again, for ever, while
// it is wrong. `member`: whole sectors.
bool has_valid_checksum(std::span<const std::uint8_t> member);
void write_checksum(std::span<std::uint8_t> member);

class Archive {
public:
    // From its first sector; `sectors`: the file's length on the disc. nullopt when it is not an archive's table.
    static std::optional<Archive> read(std::span<const std::uint8_t> first_sector, std::uint32_t sectors);

    int members() const { return static_cast<int>(starts_.size()) - 1; }
    // A member's place on the disc's archive and its length, in sectors; {0, 0} for one that a mod added
    struct Extent {
        std::uint32_t first, count;
    };
    Extent on_disc(int member) const;

    // Puts `data` in place of a member, or after the last (member == members()): "" when done, else what is wrong. An
    // empty one keeps its number and has no sectors.
    // `data` is made whole sectors; `checked`: with a checksum in the last word, for which a sector is added when the
    // data leaves no room and is not whole sectors already (then its last word is the checksum's).
    std::string put(int member, std::vector<std::uint8_t> data, bool checked);

    // Where each member starts, in sectors, and the end
    std::span<const std::uint32_t> starts() const { return starts_; }
    // The archive as it is now
    std::uint32_t sectors() const;
    // Where a sector of it is: in `bytes`, or (bytes empty) sector `disc_sector` of the disc's archive
    struct Place {
        std::span<const std::uint8_t> bytes;
        std::uint32_t disc_sector;
    };
    // sector < sectors(); good until the next put()
    Place place(std::uint32_t sector) const;

private:
    Archive() = default;
    std::uint32_t length_of(int member) const; // in sectors
    void lay_out();

    std::vector<std::uint32_t> disc_starts_; // the disc's table
    std::vector<std::uint32_t> starts_;      // the table now
    std::map<int, std::vector<std::uint8_t>> put_;
    std::vector<std::uint8_t> table_; // the first sector now
};

} // namespace port::mods

#endif
