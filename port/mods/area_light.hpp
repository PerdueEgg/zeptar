// The "lighting" of an area in a mod's file for it (port/include/port/area_light.h, docs/MODS.md "Light"). Pure logic; any thread.
#ifndef PORT_MODS_AREA_LIGHT_HPP
#define PORT_MODS_AREA_LIGHT_HPP

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <port/area_light.h>

namespace port::mods {

inline constexpr PortLit kAsItIs = {{100, 100, 100}, 100};
inline constexpr std::size_t kMostLightPlaces = 256; // in an area: all are looked at every frame

// What a file says of the light; what it does not say stays as it is there
struct SaidLight {
    std::optional<std::array<int, 3>> percent;
    std::optional<int> sight_percent;
};

struct LightPlace {
    std::array<int, 3> position; // the game's units
    int reach, fade;             // all of it is there within `reach`, and none `fade` further out
    SaidLight said;
};

struct AreaLight {
    PortLit all = kAsItIs;
    std::vector<LightPlace> places; // a later one over those before it
};

struct ReadAreaLight {
    std::optional<AreaLight> light; // none: the file says nothing of it
    std::vector<std::string> problems;
};
ReadAreaLight read_area_light(std::string_view json);

PortLit lit_at(const AreaLight &light, const std::array<int, 3> &position);

} // namespace port::mods

#endif
