#include "zip_file.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace port::mods {

namespace {

using Bytes = std::span<const std::uint8_t>;

// ---- Deflate --------------------------------------------------------------------------------------------------------

// Bits from the lowest of each byte up. Past the end it gives zeros and `ended` says so.
class Bits {
public:
    explicit Bits(Bytes bytes) : bytes_(bytes) {}

    unsigned take(int count) {
        unsigned out = 0;
        for (int i = 0; i < count; i++) {
            out |= bit() << i;
        }
        return out;
    }
    unsigned bit() {
        if (at_ / 8 >= bytes_.size()) {
            ended_ = true;
            return 0;
        }
        const unsigned out = bytes_[at_ / 8] >> (at_ % 8) & 1U;
        at_++;
        return out;
    }
    void to_whole_byte() { at_ = (at_ + 7) / 8 * 8; }
    bool ended() const { return ended_; }

private:
    Bytes bytes_;
    std::size_t at_ = 0; // in bits
    bool ended_ = false;
};

constexpr int kLongestCode = 15;
constexpr int kSymbols = 288;
constexpr int kLengthCodes = 30; // of a repeat's length (29 are used) or distance

// Symbols by their codes: how many codes have each length, and the symbols in the order of their codes
class Codes {
public:
    // false: the lengths give more codes than there can be
    bool make(std::span<const std::uint8_t> lengths) {
        count_.fill(0);
        for (const std::uint8_t length : lengths) {
            count_.at(length)++;
        }
        count_[0] = 0;
        int left = 1;
        std::array<int, kLongestCode + 1> next{};
        for (std::size_t length = 1; length <= kLongestCode; length++) {
            left = left * 2 - count_.at(length);
            if (left < 0) {
                return false;
            }
            next.at(length) = next.at(length - 1) + count_.at(length - 1);
        }
        for (std::size_t symbol = 0; symbol < lengths.size(); symbol++) {
            if (lengths[symbol] != 0) {
                symbols_.at(static_cast<std::size_t>(next.at(lengths[symbol])++)) = static_cast<int>(symbol);
            }
        }
        return true;
    }

    // -1: no such code
    int read(Bits &bits) const {
        int code = 0;
        int first = 0;
        int index = 0;
        for (std::size_t length = 1; length <= kLongestCode; length++) {
            code |= static_cast<int>(bits.bit());
            const int count = count_.at(length);
            if (code - first < count) {
                return symbols_.at(static_cast<std::size_t>(index + code - first));
            }
            index += count;
            first = (first + count) * 2;
            code *= 2;
        }
        return -1;
    }

private:
    std::array<int, kLongestCode + 1> count_{};
    std::array<int, kSymbols> symbols_{};
};

struct BlockCodes {
    Codes literals, distances;
};

bool fixed_codes(BlockCodes &codes) {
    std::array<std::uint8_t, kSymbols> lengths{};
    for (std::size_t i = 0; i < lengths.size(); i++) {
        lengths.at(i) = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    }
    std::array<std::uint8_t, kLengthCodes> distances{};
    distances.fill(5);
    return codes.literals.make(lengths) && codes.distances.make(distances);
}

bool read_codes(Bits &bits, BlockCodes &codes) {
    constexpr std::array<std::uint8_t, 19> kOrder{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    const std::size_t literals = bits.take(5) + 257;
    const std::size_t distances = bits.take(5) + 1;
    const std::size_t given = bits.take(4) + 4;
    if (literals > 286 || distances > kLengthCodes) {
        return false;
    }
    std::array<std::uint8_t, kOrder.size()> of_lengths{};
    for (std::size_t i = 0; i < given; i++) {
        of_lengths.at(kOrder.at(i)) = static_cast<std::uint8_t>(bits.take(3));
    }
    Codes code_lengths;
    if (!code_lengths.make(of_lengths)) {
        return false;
    }
    std::array<std::uint8_t, 286 + kLengthCodes> lengths{};
    const std::size_t all = literals + distances;
    for (std::size_t i = 0; i < all;) {
        const int symbol = code_lengths.read(bits);
        if (symbol < 0 || bits.ended()) {
            return false;
        }
        if (symbol < 16) {
            lengths.at(i++) = static_cast<std::uint8_t>(symbol);
            continue;
        }
        if (symbol == 16 && i == 0) {
            return false;
        }
        const std::uint8_t length = symbol == 16 ? lengths.at(i - 1) : 0;
        const std::size_t times = symbol == 16 ? 3 + bits.take(2) : symbol == 17 ? 3 + bits.take(3) : 11 + bits.take(7);
        if (times > all - i) {
            return false;
        }
        std::fill_n(lengths.begin() + static_cast<std::ptrdiff_t>(i), times, length);
        i += times;
    }
    const std::span<const std::uint8_t> read(lengths);
    return lengths[256] != 0 && codes.literals.make(read.first(literals)) && codes.distances.make(read.subspan(literals, distances));
}

bool stored_block(Bits &bits, std::vector<std::uint8_t> &out, std::size_t size) {
    bits.to_whole_byte();
    const std::size_t length = bits.take(16);
    const std::size_t check = bits.take(16);
    if (length != (check ^ 0xFFFFU) || length > size - out.size()) {
        return false;
    }
    for (std::size_t i = 0; i < length; i++) {
        out.push_back(static_cast<std::uint8_t>(bits.take(8)));
    }
    return !bits.ended();
}

bool packed_block(Bits &bits, const BlockCodes &codes, std::vector<std::uint8_t> &out, std::size_t size) {
    constexpr std::array<std::uint16_t, 29> kLength{3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                                    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    constexpr std::array<std::uint8_t, 29> kLengthBits{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                                       2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    constexpr std::array<std::uint16_t, kLengthCodes> kDistance{1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                                                33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                                                1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    while (!bits.ended()) {
        const int symbol = codes.literals.read(bits);
        if (symbol == 256) {
            return !bits.ended();
        }
        if (symbol < 0 || symbol > 285) {
            return false;
        }
        if (symbol < 256) {
            if (out.size() == size) {
                return false;
            }
            out.push_back(static_cast<std::uint8_t>(symbol));
            continue;
        }
        const auto kind = static_cast<std::size_t>(symbol - 257);
        const std::size_t length = kLength.at(kind) + bits.take(kLengthBits.at(kind));
        const int far = codes.distances.read(bits);
        if (far < 0 || far >= kLengthCodes) {
            return false;
        }
        const std::size_t distance = kDistance.at(static_cast<std::size_t>(far)) + bits.take(far < 2 ? 0 : far / 2 - 1);
        if (distance > out.size() || length > size - out.size()) {
            return false;
        }
        for (std::size_t i = 0; i < length; i++) { // (it may repeat what it has just written)
            const std::uint8_t byte = out[out.size() - distance];
            out.push_back(byte);
        }
    }
    return false;
}

// ---- The zip --------------------------------------------------------------------------------------------------------

constexpr std::uint32_t kLocalHeader = 0x04034B50, kCentralHeader = 0x02014B50, kDirectoryEnd = 0x06054B50;
constexpr std::size_t kLocalBytes = 30, kCentralBytes = 46, kEndBytes = 22, kLongestComment = 0xFFFF;
constexpr unsigned kStored = 0, kDeflated = 8, kEncrypted = 1;

// The caller has checked that they are there
unsigned get16(Bytes in, std::size_t at) { return in[at] | static_cast<unsigned>(in[at + 1]) << 8; }
std::uint32_t get32(Bytes in, std::size_t at) { return get16(in, at) | static_cast<std::uint32_t>(get16(in, at + 2)) << 16; }

std::uint32_t crc32_of(Bytes bytes) {
    std::uint32_t crc = 0xFFFFFFFF;
    for (const std::uint8_t byte : bytes) {
        crc ^= byte;
        for (int i = 0; i < 8; i++) {
            crc = crc >> 1 ^ ((crc & 1U) != 0 ? 0xEDB88320 : 0);
        }
    }
    return ~crc;
}

// Where the list of its files ends; nullopt: it is not a zip
std::optional<std::size_t> find_end(Bytes zip) {
    for (std::size_t back = kEndBytes; back <= zip.size() && back <= kEndBytes + kLongestComment; back++) {
        if (get32(zip, zip.size() - back) == kDirectoryEnd) {
            return zip.size() - back;
        }
    }
    return std::nullopt;
}

// The entry whose header in the list is at `at`, which goes on to the next; `room`: the most bytes it may have
std::optional<ZipEntry> read_entry(Bytes zip, std::size_t &at, std::size_t room) {
    if (at > zip.size() || zip.size() - at < kCentralBytes || get32(zip, at) != kCentralHeader) {
        return std::nullopt;
    }
    const unsigned flags = get16(zip, at + 8);
    const unsigned method = get16(zip, at + 10);
    const std::uint32_t crc = get32(zip, at + 16);
    const std::size_t packed_size = get32(zip, at + 20);
    const std::size_t size = get32(zip, at + 24);
    const std::size_t name_size = get16(zip, at + 28);
    const std::size_t rest = std::size_t{get16(zip, at + 30)} + get16(zip, at + 32);
    const std::size_t local = get32(zip, at + 42);
    if (zip.size() - at - kCentralBytes < name_size + rest || (flags & kEncrypted) != 0 || size > room) {
        return std::nullopt;
    }
    const Bytes name = zip.subspan(at + kCentralBytes, name_size);
    at += kCentralBytes + name_size + rest;
    if (local > zip.size() || zip.size() - local < kLocalBytes || get32(zip, local) != kLocalHeader) {
        return std::nullopt;
    }
    const std::size_t data_at = local + kLocalBytes + get16(zip, local + 26) + get16(zip, local + 28);
    if (data_at > zip.size() || zip.size() - data_at < packed_size) {
        return std::nullopt;
    }
    const Bytes packed = zip.subspan(data_at, packed_size);
    ZipEntry entry{{name.begin(), name.end()}, {}};
    if (method == kStored && packed_size == size) {
        entry.data.assign(packed.begin(), packed.end());
    } else if (auto data = method == kDeflated ? inflate(packed, size) : std::nullopt) {
        entry.data = std::move(*data);
    } else {
        return std::nullopt;
    }
    return crc32_of(entry.data) == crc ? std::optional(std::move(entry)) : std::nullopt;
}

} // namespace

std::optional<std::vector<std::uint8_t>> inflate(std::span<const std::uint8_t> packed, std::size_t size) {
    Bits bits(packed);
    std::vector<std::uint8_t> out;
    out.reserve(std::min(size, packed.size() * 4)); // (`size` is only what the zip says)
    bool last = false;
    while (!last) {
        last = bits.bit() != 0;
        const unsigned kind = bits.take(2);
        BlockCodes codes;
        const bool good = kind == 0   ? stored_block(bits, out, size)
                          : kind == 1 ? fixed_codes(codes) && packed_block(bits, codes, out, size)
                          : kind == 2 ? read_codes(bits, codes) && packed_block(bits, codes, out, size)
                                      : false;
        if (!good || bits.ended()) {
            return std::nullopt;
        }
    }
    return out.size() == size ? std::optional(std::move(out)) : std::nullopt;
}

std::optional<std::vector<ZipEntry>> read_zip(std::span<const std::uint8_t> zip, std::size_t most_bytes) {
    const auto end = find_end(zip);
    if (!end) {
        return std::nullopt;
    }
    const std::size_t count = get16(zip, *end + 10);
    std::size_t at = get32(zip, *end + 16);
    std::vector<ZipEntry> out;
    for (std::size_t i = 0; i < count; i++) {
        auto entry = read_entry(zip, at, most_bytes);
        if (!entry) {
            return std::nullopt;
        }
        most_bytes -= entry->data.size();
        if (!entry->path.ends_with('/')) {
            out.push_back(std::move(*entry));
        }
    }
    return out;
}

} // namespace port::mods
