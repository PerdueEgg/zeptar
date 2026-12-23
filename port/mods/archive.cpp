#include "archive.hpp"

#include <algorithm>
#include <utility>

namespace port::mods {

namespace {

constexpr std::uint32_t kChecksumStart = 0x12345678;
constexpr std::uint32_t kMostSectors = 0xFFFF; // (the table's entries are 16-bit)

std::uint32_t word_at(std::span<const std::uint8_t> bytes, std::size_t at) {
    return static_cast<std::uint32_t>(bytes[at]) | static_cast<std::uint32_t>(bytes[at + 1]) << 8 |
           static_cast<std::uint32_t>(bytes[at + 2]) << 16 | static_cast<std::uint32_t>(bytes[at + 3]) << 24;
}

std::uint32_t half_at(std::span<const std::uint8_t> bytes, std::size_t at) {
    return static_cast<std::uint32_t>(bytes[at]) | static_cast<std::uint32_t>(bytes[at + 1]) << 8;
}

void put_half(std::span<std::uint8_t> bytes, std::size_t at, std::uint32_t value) {
    bytes[at] = static_cast<std::uint8_t>(value);
    bytes[at + 1] = static_cast<std::uint8_t>(value >> 8);
}

// Of every word but the last
std::uint32_t checksum_of(std::span<const std::uint8_t> member) {
    std::uint32_t sum = kChecksumStart;
    for (std::size_t at = 0; at + 4 < member.size(); at += 4) {
        sum += word_at(member, at);
    }
    return sum;
}

bool whole_sectors(std::size_t size) { return size != 0 && size % kSectorBytes == 0; }

std::size_t rounded_up(std::size_t size) { return (size + kSectorBytes - 1) / kSectorBytes * kSectorBytes; }

} // namespace

bool has_valid_checksum(std::span<const std::uint8_t> member) {
    return whole_sectors(member.size()) && word_at(member, member.size() - 4) == checksum_of(member);
}

void write_checksum(std::span<std::uint8_t> member) {
    if (!whole_sectors(member.size())) {
        return;
    }
    const std::uint32_t sum = checksum_of(member);
    put_half(member, member.size() - 4, sum & 0xFFFF);
    put_half(member, member.size() - 2, sum >> 16);
}

std::optional<Archive> Archive::read(std::span<const std::uint8_t> first_sector, std::uint32_t sectors) {
    if (first_sector.size() != kSectorBytes) {
        return std::nullopt;
    }
    const std::uint32_t entries = half_at(first_sector, 0);
    if (entries == 1 || entries > kMostEntries) {
        return std::nullopt;
    }
    Archive archive;
    if (entries == 0) { // an area without creatures: one more start than members, as in the others
        archive.disc_starts_.push_back(1);
    }
    for (std::uint32_t entry = 0; entry < entries; entry++) {
        const std::uint32_t start = half_at(first_sector, 2 + entry * 2);
        const std::uint32_t least = archive.disc_starts_.empty() ? 1 : archive.disc_starts_.back();
        if (start < least || start > sectors) {
            return std::nullopt;
        }
        archive.disc_starts_.push_back(start);
    }
    archive.starts_ = archive.disc_starts_;
    archive.lay_out();
    return archive;
}

Archive::Extent Archive::on_disc(int member) const {
    if (member < 0 || static_cast<std::size_t>(member) + 1 >= disc_starts_.size()) {
        return {0, 0};
    }
    const auto at = static_cast<std::size_t>(member);
    return {disc_starts_[at], disc_starts_[at + 1] - disc_starts_[at]};
}

std::string Archive::put(int member, std::vector<std::uint8_t> data, bool checked) {
    const bool added = member == members();
    if (member < 0 || member > members()) {
        return "the archive has " + std::to_string(members()) + " members, and there is no member " + std::to_string(member);
    }
    if (added && starts_.size() == kMostLongEntries) {
        return "the archive's table is full";
    }
    if (data.size() > kMostSectors * kSectorBytes) {
        return "it is larger than an archive can be";
    }
    // (whole sectors have the checksum's word already, as a member taken from the disc has)
    const std::size_t room = checked && !whole_sectors(data.size()) ? 4 : 0;
    data.resize(data.empty() ? 0 : rounded_up(data.size() + room)); // (an empty one keeps its number)
    if (checked) {
        write_checksum(data);
    }
    const auto now = static_cast<std::uint32_t>(data.size() / kSectorBytes);
    const std::uint32_t before = added ? 0 : length_of(member);
    if (sectors() - before + now > kMostSectors) {
        return "the archive would be larger than its table can say";
    }
    put_.insert_or_assign(member, std::move(data));
    if (added) {
        starts_.push_back(starts_.back());
    }
    lay_out();
    return "";
}

std::uint32_t Archive::length_of(int member) const {
    const auto found = put_.find(member);
    return found != put_.end() ? static_cast<std::uint32_t>(found->second.size() / kSectorBytes) : on_disc(member).count;
}

void Archive::lay_out() {
    std::uint32_t at = 1; // (after the table)
    for (int member = 0; member < members(); member++) {
        starts_[static_cast<std::size_t>(member)] = at;
        at += length_of(member);
    }
    starts_.back() = at;
    table_.assign(kSectorBytes, 0);
    const std::size_t entries = std::min(starts_.size(), kMostEntries);
    put_half(table_, 0, static_cast<std::uint32_t>(entries));
    for (std::size_t entry = 0; entry < entries; entry++) {
        put_half(table_, 2 + entry * 2, starts_[entry]);
    }
}

std::uint32_t Archive::sectors() const { return starts_.back(); }

Archive::Place Archive::place(std::uint32_t sector) const {
    if (sector == 0) {
        return {table_, 0};
    }
    // the last member that starts at or before it (an empty one starts where the next does)
    const auto next = std::upper_bound(starts_.begin(), starts_.end(), sector);
    const int member = static_cast<int>(next - starts_.begin()) - 1;
    const std::uint32_t inside = sector - starts_[static_cast<std::size_t>(member)];
    const auto found = put_.find(member);
    if (found == put_.end()) {
        return {{}, on_disc(member).first + inside};
    }
    return {std::span(found->second).subspan(inside * kSectorBytes, kSectorBytes), 0};
}

} // namespace port::mods
