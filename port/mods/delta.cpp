#include "delta.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <unordered_map>

namespace port::mods {

namespace {

constexpr std::string_view kMagic = "STDELTA1";
constexpr std::size_t kHeaderBytes = 8 + 8 + 4 + 8 + 4;
constexpr std::size_t kStepBytes = 12;
constexpr std::size_t kBlock = 16;      // the shortest run worth copying: longer than a step's own bytes
constexpr std::size_t kMostPlaces = 32; // of one block's places in the original looked at (a file has many alike)

using Bytes = std::span<const std::uint8_t>;

void put(std::vector<std::uint8_t> &out, std::uint64_t value, int bytes) {
    for (int i = 0; i < bytes; i++) {
        out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
}

// at + bytes <= from.size()
std::uint64_t get(Bytes from, std::size_t at, int bytes) {
    std::uint64_t value = 0;
    for (int i = 0; i < bytes; i++) {
        value |= std::uint64_t{from[at + static_cast<std::size_t>(i)]} << (8 * i);
    }
    return value;
}

struct Run {
    std::size_t place = 0, length = 0;
};

// Every block of the original by its hash, at each 4th byte (the game's data is in words)
class Blocks {
public:
    explicit Blocks(Bytes original) : original_(original) {
        for (std::size_t at = 0; at + kBlock <= original.size(); at += 4) {
            auto &places = places_[hash_of(original.subspan(at, kBlock))];
            if (places.size() < kMostPlaces) {
                places.push_back(at);
            }
        }
    }

    // The longest run of the original that `rest` starts with, length 0: none of a block
    Run longest(Bytes rest, std::size_t same_place) const {
        Run best = run_at(same_place, rest); // (most of a changed file is where it was)
        if (rest.size() >= kBlock) {
            const auto found = places_.find(hash_of(rest.first(kBlock)));
            if (found != places_.end()) {
                for (const std::size_t place : found->second) {
                    const Run run = run_at(place, rest);
                    best = run.length > best.length ? run : best;
                }
            }
        }
        return best.length >= kBlock ? best : Run{};
    }

private:
    Run run_at(std::size_t place, Bytes rest) const {
        if (place >= original_.size()) {
            return {};
        }
        const Bytes from = original_.subspan(place);
        const auto length = static_cast<std::ptrdiff_t>(std::min(from.size(), rest.size()));
        const auto end = std::mismatch(from.begin(), from.begin() + length, rest.begin()).first;
        return {place, static_cast<std::size_t>(end - from.begin())};
    }

    Bytes original_;
    std::unordered_map<std::uint64_t, std::vector<std::size_t>> places_;
};

void put_step(std::vector<std::uint8_t> &out, Run copy, Bytes added) {
    put(out, copy.place, 4);
    put(out, copy.length, 4);
    put(out, added.size(), 4);
    out.insert(out.end(), added.begin(), added.end());
}

} // namespace

std::uint64_t hash_of(Bytes bytes, std::uint64_t from) {
    for (const std::uint8_t byte : bytes) {
        from = (from ^ byte) * 0x100000001B3ull;
    }
    return from;
}

std::vector<std::uint8_t> make_delta(Bytes original, Bytes result) {
    std::vector<std::uint8_t> out(kMagic.begin(), kMagic.end());
    put(out, hash_of(original), 8);
    put(out, original.size(), 4);
    put(out, hash_of(result), 8);
    put(out, result.size(), 4);
    const Blocks blocks(original);
    Run copy;                  // the step being made: this copied, then
    std::size_t added_from = 0; // the result's bytes from here
    std::size_t at = 0;
    while (at < result.size()) {
        const Run run = blocks.longest(result.subspan(at), at);
        if (run.length == 0) {
            at++;
            continue;
        }
        if (copy.length > 0 || at > added_from) {
            put_step(out, copy, result.subspan(added_from, at - added_from));
        }
        copy = run;
        at += run.length;
        added_from = at;
    }
    put_step(out, copy, result.subspan(added_from));
    return out;
}

std::optional<std::vector<std::uint8_t>> apply_delta(Bytes original, Bytes delta, std::string &problem) {
    if (delta.size() < kHeaderBytes || !std::equal(kMagic.begin(), kMagic.end(), delta.begin())) {
        problem = "it is not a file of changes";
        return std::nullopt;
    }
    if (get(delta, 16, 4) != original.size() || get(delta, 8, 8) != hash_of(original)) {
        problem = "it was made from another disc's file";
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(get(delta, 28, 4));
    problem = "it is damaged";
    if (size > kMostMemberBytes) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> out;
    out.reserve(size);
    std::size_t at = kHeaderBytes;
    while (at < delta.size()) {
        if (delta.size() - at < kStepBytes) {
            return std::nullopt;
        }
        const auto place = static_cast<std::size_t>(get(delta, at, 4));
        const auto copied = static_cast<std::size_t>(get(delta, at + 4, 4));
        const auto added = static_cast<std::size_t>(get(delta, at + 8, 4));
        at += kStepBytes;
        if (place > original.size() || copied > original.size() - place || added > delta.size() - at ||
            copied > size - out.size() || added > size - out.size() - copied) {
            return std::nullopt;
        }
        const Bytes from = original.subspan(place, copied);
        out.insert(out.end(), from.begin(), from.end());
        const Bytes own = delta.subspan(at, added);
        out.insert(out.end(), own.begin(), own.end());
        at += added;
    }
    if (out.size() != size || hash_of(out) != get(delta, 20, 8)) {
        return std::nullopt;
    }
    problem.clear();
    return out;
}

} // namespace port::mods
