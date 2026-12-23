// An area's lists as the disc has them (FDAT.T members area*10+1 and +3) and the lists every area shares (member 480):
// what each is called, where it lies and what its records' fields are. The editor's export and the mods' changes both
// go by these tables, so a field added to one is known to both. docs/AREA_FILES.md. Bytes in, bytes out; any thread.
#ifndef PORT_AREA_FILE_HPP
#define PORT_AREA_FILE_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace port::area {

inline constexpr int kAreas = 48; // on the disc, with the numbers it has none for
// The record of a block that is not there
inline constexpr std::array<std::uint8_t, 12> kNoBlock = {0, 0xFF, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0, 0, 0};
inline constexpr int kUnitsPerCell = 4096; // the player's eyes are 1600 over the floor; y grows downward

enum class File : std::uint8_t { blocks, tables, shared }; // members area*10+1, area*10+3 and 480 of COM\FDAT.T
inline constexpr int kFiles = 3;
int member_of(File file, int area);

enum class Type : std::uint8_t { u8, s8, u16, s16, u32, low4, high4 }; // (low4, high4: half a byte)

struct Field {
    const char *name;
    int offset;
    Type type;
    int count = 1;
    const char *of = nullptr; // the list whose record its number is of, where mods may give a name
};

// How a list's records say where they stand
enum class Placing : std::uint8_t {
    none,
    block, // a map block: its own cell
    home,  // a creature: from its home block's cell
    cell,  // an object or item: a cell and a way from it, and the block it is seen with
};

struct List {
    const char *name;
    File file;
    int section; // the file's part it is in
    int record_size;
    int count;   // as the disc has it: Area::count
    int room;    // new records take free places before this one; 0: none can be added
    Placing placing;
    std::span<const Field> fields;
    int disc_bytes = 0; // of a list that a mods' file may have more in: how long the disc's is, unused records with it
    int added_from = count; // the first place of those a longer list has: the ones before it are not the disc's to give
};
std::span<const List> lists();
const List *find_list(std::string_view name);
const Field *find_field(const List &list, std::string_view name);

using Position = std::array<int, 3>;

// The three files together, or the shared one alone. Every index is checked by the caller against count().
class Area {
public:
    // nullopt: not such files (too short for their lists). `blocks` and `tables` may both be empty.
    static std::optional<Area> open(std::vector<std::uint8_t> blocks, std::vector<std::uint8_t> tables,
                                    std::vector<std::uint8_t> shared);

    bool has(const List &list) const { return !files_[static_cast<std::size_t>(list.file)].empty(); }
    const std::vector<std::uint8_t> &bytes(File file) const { return files_[static_cast<std::size_t>(file)]; }
    // The blocks as others, as many bytes
    void put_blocks(std::span<const std::uint8_t> blocks);

    // How many records there are
    int count(const List &list) const;
    // Adds empty ones up to `count`, to a list that grows
    void grow(const List &list, int count);

    long long get(const List &list, int index, const Field &field, int element = 0) const;
    // false: the value does not fit the field
    bool set(const List &list, int index, const Field &field, int element, long long value);

    bool is_free(const List &list, int index) const;
    void remove(const List &list, int index);
    // A free record of a placed list, made a plain one: what it is and where are still to be set
    void begin(const List &list, int index);
    // Record `from` of another state of the same area
    void copy(const List &list, const Area &source, int from, int to);
    // A kind of creature of another area, with its scripts (what it can do and when), which lie beside the records.
    // false: there is no room for them, and nothing is changed
    bool copy_creature_type(const Area &source, int from, int to);
    // A new kind, a copy as above; its number, -1 when there is no room
    int add_creature_type(const Area &source, int from);

    // Where a record of a placed list stands, in the game's units; nullopt: a creature whose home block is none
    std::optional<Position> position(const List &list, int index) const;
    // Moves it, its block and cell with it. false: outside the world, or too far from every block for a creature.
    bool move(const List &list, int index, const Position &to);
    // The block a thing at `at` belongs to: `now` while it is still in it, else the nearest below; -1 none there
    int block_at(const Position &at, int now) const;

private:
    std::span<std::uint8_t> record(const List &list, int index);
    std::span<const std::uint8_t> record(const List &list, int index) const;
    int record_start(const List &list, int index) const;
    std::vector<std::uint8_t> &file_of(const List &list) { return files_[static_cast<std::size_t>(list.file)]; }

    std::array<std::vector<std::uint8_t>, kFiles> files_;
};

} // namespace port::area

#endif
