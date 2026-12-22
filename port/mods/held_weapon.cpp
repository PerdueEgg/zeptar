#include "held_weapon.hpp"

#include "model_parts.hpp"

namespace port::mods {

namespace {

using File = std::vector<std::uint8_t>;

struct Point {
    int x, y, z;
};

// How a hand holds: where the middle of the disc's own grips is, and `side`, -1 for the left hand, which the game draws
// mirrored. There are three sets of moves, told apart by their joints.
struct Grip {
    Point at;
    int side;
};
Grip grip_of(Bytes hand) {
    constexpr std::uint32_t kShieldJoints = 12, kThrustJoints = 20;
    switch (half_at(hand, 6)) {
    case kShieldJoints:
        return {{60, 677, 0}, -1};
    case kThrustJoints:
        return {{-270, 709, 0}, 1};
    default:
        return {{0, 717, 0}, 1};
    }
}

void put(File &to, std::size_t at, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; i++) {
        to[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(value >> (i * 8));
    }
}

void align(File &to) { to.resize((to.size() + 3) / 4 * 4); }

std::size_t append(File &to, Bytes from) {
    align(to);
    const std::size_t at = to.size();
    to.insert(to.end(), from.begin(), from.end());
    return at;
}

// Points or normals turned from standing up to lying in the hand, and moved
void turn(File &file, std::size_t at, std::size_t count, const Point &by, int side) {
    const auto read = [&file](std::size_t from) { return static_cast<int>(static_cast<std::int16_t>(half_at(file, from))); };
    for (std::size_t i = 0; i < count; i++, at += kPointBytes) {
        const Point from{read(at), read(at + 2), read(at + 4)};
        put(file, at, static_cast<std::uint32_t>(from.z + by.x), 2);
        put(file, at + 2, static_cast<std::uint32_t>(from.x * side + by.y), 2);
        put(file, at + 4, static_cast<std::uint32_t>(from.y + by.z), 2);
    }
}

} // namespace

std::vector<std::uint8_t> with_weapon(Bytes hand, Bytes weapon) {
    constexpr std::size_t kLeastParts = 2, kSkeletonHeader = 24;
    const auto arm = read_model(hand), mesh = read_model(weapon);
    if (!arm || !mesh || arm->parts.size() < kLeastParts || mesh->parts.size() != 1 || arm->start < kSkeletonHeader) {
        return {};
    }
    const std::size_t body = arm->start + kModelHeader;
    File out(hand.begin(), hand.begin() + static_cast<std::ptrdiff_t>(body + arm->parts.size() * kPartHeader));
    for (std::size_t number = 0; number < arm->parts.size(); number++) {
        const Bytes from = number == 0 ? weapon : hand;
        const Part &part = number == 0 ? mesh->parts[0] : arm->parts[number];
        const std::size_t header = body + number * kPartHeader;
        for (std::size_t i = 0; i < kPartHeader; i++) {
            out[header + i] = from[part.header + i];
        }
        const std::size_t faces = append(out, from.subspan(part.faces, part.faces_bytes));
        const std::size_t points = append(out, from.subspan(part.points, part.point_count * kPointBytes));
        const std::size_t normals = append(out, from.subspan(part.normals, part.normal_count * kPointBytes));
        put(out, header, static_cast<std::uint32_t>(points - body), 4);
        put(out, header + 0x08, static_cast<std::uint32_t>(normals - body), 4);
        put(out, header + 0x10, static_cast<std::uint32_t>(faces - body), 4);
        if (number == 0) {
            const Grip grip = grip_of(hand);
            turn(out, points, part.point_count, grip.at, grip.side);
            turn(out, normals, part.normal_count, {0, 0, 0}, grip.side);
        }
    }
    align(out);
    put(out, 0, static_cast<std::uint32_t>(out.size()), 4);
    return out;
}

} // namespace port::mods
