#include "shot_model.hpp"

#include "model_parts.hpp"

#include <algorithm>
#include <optional>

namespace port::mods {
namespace {

constexpr std::size_t kHeader = 4; // how many models; then the length of each and what it is
constexpr int kExplosive = 0, kCorrosiveElements = 10;

// Which of a magic's models is what (decomp/src/game/effect/effect_spawn.c)
struct Places {
    std::size_t shot, glow;
};

constexpr Places places_of(int like) {
    return like == kExplosive || like == kCorrosiveElements ? Places{4, 3} : Places{0, 1};
}

struct Stretch {
    std::size_t at, bytes;
};

// Each of the file's; none when it is damaged
std::vector<Stretch> models_in(Bytes file) {
    std::vector<Stretch> out;
    std::size_t at = kHeader;
    for (std::size_t left = file.size() < kHeader ? 0 : half_at(file, 0); left > 0; left--) {
        const std::size_t bytes = at + 4 <= file.size() ? word_at(file, at) : 0;
        if (bytes < 4 || bytes > file.size() - at) {
            return {};
        }
        out.push_back({at, bytes});
        at += bytes;
    }
    return out;
}

void put_word(std::vector<std::uint8_t> &out, std::size_t at, std::size_t value) {
    for (std::size_t byte = 0; byte < 4; byte++) {
        out[at + byte] = static_cast<std::uint8_t>(value >> byte * 8);
    }
}

} // namespace

std::vector<std::uint8_t> with_shot(std::span<const std::uint8_t> models, int like, std::span<const std::uint8_t> shot) {
    const std::vector<Stretch> all = models_in(models);
    const std::size_t place = places_of(like).shot;
    const std::optional<Model> given = read_model(shot);
    if (place >= all.size() || !given || given->parts.empty()) {
        return {};
    }
    std::vector<std::uint8_t> its(shot.begin(), shot.end());
    its.resize((its.size() + 3) / 4 * 4); // (the next begins at a word)
    put_word(its, 0, its.size());         // (its length is what the game goes on by)

    std::vector<std::uint8_t> out(models.begin(), models.begin() + static_cast<std::ptrdiff_t>(all[place].at));
    out.insert(out.end(), its.begin(), its.end());
    const std::size_t end = all.back().at + all.back().bytes; // (a file of the disc's fills its last sector)
    out.insert(out.end(), models.begin() + static_cast<std::ptrdiff_t>(all[place].at + all[place].bytes),
               models.begin() + static_cast<std::ptrdiff_t>(end));
    return out;
}

std::vector<std::uint8_t> without_glow(std::span<const std::uint8_t> models, int like) {
    std::vector<std::uint8_t> out(models.begin(), models.end());
    const std::vector<Stretch> all = models_in(models);
    const std::size_t place = places_of(like).glow;
    if (place >= all.size()) {
        return out;
    }
    const Stretch glow = all[place];
    const std::optional<Model> model = read_model(models.subspan(glow.at, glow.bytes));
    if (!model) {
        return out;
    }
    for (const Part &part : model->parts) { // (all its points in one: nothing is drawn of it)
        const auto points = out.begin() + static_cast<std::ptrdiff_t>(glow.at + part.points);
        std::fill_n(points, part.point_count * kPointBytes, std::uint8_t{0});
    }
    return out;
}

} // namespace port::mods
