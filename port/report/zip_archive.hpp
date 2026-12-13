// A zip archive made in memory (port/report/; Holyland's, by way of Citadel's): the problem report's one file to
// attach. Each entry stored as it is (Zeptar has no deflate: a report is a few MB at most, well within GitHub's 25 MB
// for an attachment). No ZIP64: an entry or the archive past 4 GB is refused.
#pragma once

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

namespace report {

struct ZipEntry {
    std::string name; // its path in the archive, '/' between folders
    std::vector<std::uint8_t> data;
};

// The archive's bytes, every entry dated `made` (local time); nullopt past the format's 4 GB or 65535 entries
std::optional<std::vector<std::uint8_t>> zip_archive(const std::vector<ZipEntry> &entries, std::time_t made);

// An archive's entries read back (the tests'): nullopt when it is not one zip_archive could have made
std::optional<std::vector<ZipEntry>> zip_entries(const std::vector<std::uint8_t> &archive);

} // namespace report
