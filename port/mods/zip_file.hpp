// A zip file read whole, stored and deflated entries, as Godot's ZIPPacker and the usual programs write them. Bytes from
// anywhere: every size and place in it is checked. Any thread.
#ifndef PORT_MODS_ZIP_FILE_HPP
#define PORT_MODS_ZIP_FILE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace port::mods {

struct ZipEntry {
    std::string path; // as written in the zip: not checked for where it leads
    std::vector<std::uint8_t> data;
};

// Its files, folders left out. nullopt: not a zip, damaged, encrypted, packed in another way, or over `most_bytes`
// unpacked.
std::optional<std::vector<ZipEntry>> read_zip(std::span<const std::uint8_t> zip, std::size_t most_bytes);

// Raw deflate data (RFC 1951) that unpacks to exactly `size` bytes; nullopt when it does not
std::optional<std::vector<std::uint8_t>> inflate(std::span<const std::uint8_t> packed, std::size_t size);

} // namespace port::mods

#endif
