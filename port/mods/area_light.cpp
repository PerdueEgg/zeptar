#include "area_light.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include "cJSON.h"

namespace port::mods {
namespace {

constexpr int kMostLight = 400, kLeastSight = 25, kMostSight = 400;
constexpr int kWorldUnits = 128 * 4096;

std::optional<int> whole(const cJSON *value, int least, int most) {
    if (!cJSON_IsNumber(value) || std::trunc(value->valuedouble) != value->valuedouble || value->valuedouble < least || value->valuedouble > most) {
        return std::nullopt;
    }
    return static_cast<int>(value->valuedouble);
}

std::optional<std::array<int, 3>> three(const cJSON *value, int least, int most) {
    std::array<int, 3> out{};
    if (!cJSON_IsArray(value) || cJSON_GetArraySize(value) != static_cast<int>(out.size())) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < out.size(); i++) {
        const auto one = whole(cJSON_GetArrayItem(value, static_cast<int>(i)), least, most);
        if (!one) {
            return std::nullopt;
        }
        out[i] = *one;
    }
    return out;
}

SaidLight read_said(const cJSON *given, const std::string &where, std::vector<std::string> &problems) {
    SaidLight out;
    if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, "light_percent"); value != nullptr) {
        out.percent = three(value, 0, kMostLight);
        if (!out.percent) {
            problems.push_back(where + ": \"light_percent\" is the red, green and blue, each 0 to 400");
        }
    }
    if (const cJSON *value = cJSON_GetObjectItemCaseSensitive(given, "sight_percent"); value != nullptr) {
        out.sight_percent = whole(value, kLeastSight, kMostSight);
        if (!out.sight_percent) {
            problems.push_back(where + ": \"sight_percent\" is 25 to 400");
        }
    }
    return out;
}

int between(int from, int to, double share) { return static_cast<int>(std::lround(from + (to - from) * share)); }

// `share` of the way from `lit` to what is said
void lay_over(PortLit &lit, const SaidLight &said, double share) {
    for (std::size_t colour = 0; said.percent && colour < said.percent->size(); colour++) {
        lit.percent[colour] = between(lit.percent[colour], (*said.percent)[colour], share);
    }
    if (said.sight_percent) {
        lit.sight_percent = between(lit.sight_percent, *said.sight_percent, share);
    }
}

// 1 within its reach, 0 from `fade` further out
double share_of(const LightPlace &place, const std::array<int, 3> &position) {
    const double away = std::hypot(static_cast<double>(position[0]) - place.position[0], static_cast<double>(position[1]) - place.position[1],
                                   static_cast<double>(position[2]) - place.position[2]) - place.reach;
    if (away <= 0) {
        return 1;
    }
    return away >= place.fade ? 0 : 1 - away / place.fade;
}

} // namespace

ReadAreaLight read_area_light(std::string_view json) {
    ReadAreaLight out;
    const std::unique_ptr<cJSON, void (*)(cJSON *)> root(cJSON_ParseWithLength(json.data(), json.size()), cJSON_Delete);
    const cJSON *of_new = cJSON_GetObjectItemCaseSensitive(root.get(), "new_area");
    const cJSON *given = cJSON_GetObjectItemCaseSensitive(root.get(), "lighting");
    AreaLight light;
    lay_over(light.all, read_said(of_new, "new_area", out.problems), 1); // (where an area of the mod's own had it first)
    lay_over(light.all, read_said(given, "lighting", out.problems), 1);
    const cJSON *places = cJSON_GetObjectItemCaseSensitive(given, "places");
    if (places != nullptr && !cJSON_IsArray(places)) {
        out.problems.emplace_back("lighting: \"places\" is a list");
        places = nullptr;
    }
    int number = 0;
    const cJSON *one = nullptr;
    cJSON_ArrayForEach(one, places) {
        const std::string where = "lighting: places[" + std::to_string(number++) + "]";
        const auto position = three(cJSON_GetObjectItemCaseSensitive(one, "position"), 0, kWorldUnits);
        const cJSON *fade_given = cJSON_GetObjectItemCaseSensitive(one, "fade");
        const auto reach = whole(cJSON_GetObjectItemCaseSensitive(one, "reach"), 0, kWorldUnits);
        const auto fade = fade_given != nullptr ? whole(fade_given, 0, kWorldUnits) : reach;
        if (!position || !reach || !fade) {
            out.problems.push_back(where + " needs a \"position\" of three numbers in the world and a \"reach\"; a \"fade\" is a distance too");
            continue;
        }
        if (light.places.size() == kMostLightPlaces) {
            out.problems.emplace_back("lighting: an area has room for 256 places");
            break;
        }
        light.places.push_back({*position, *reach, *fade, read_said(one, where, out.problems)});
    }
    if (given != nullptr || cJSON_HasObjectItem(of_new, "light_percent") || cJSON_HasObjectItem(of_new, "sight_percent")) {
        out.light = std::move(light);
    }
    return out;
}

PortLit lit_at(const AreaLight &light, const std::array<int, 3> &position) {
    PortLit out = light.all;
    for (const LightPlace &place : light.places) {
        lay_over(out, place.said, share_of(place, position));
    }
    return out;
}

} // namespace port::mods
