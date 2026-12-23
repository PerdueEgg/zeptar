// A save in words (port/ui/save_text.h)
#include "save_text.h"

#include <ctime>

extern "C" {
const char *automap_area_name(int area);
const char *automap_area_world(int area);
}

namespace player_menu {

// "Today 21:14", "Yesterday 21:14", "2026-12-10 23:55"
std::string save_when(int64_t t) {
    time_t at = time_t(t), now = std::time(nullptr);
    struct tm a {}, n {};
    if (std::tm *p = std::localtime(&at)) {
        a = *p;
    }
    if (std::tm *p = std::localtime(&now)) {
        n = *p;
    }
    char text[48];
    if (a.tm_year == n.tm_year && a.tm_yday == n.tm_yday) {
        std::strftime(text, sizeof text, "Today %H:%M", &a);
    } else if ((a.tm_year == n.tm_year && a.tm_yday + 1 == n.tm_yday) ||
               (a.tm_year + 1 == n.tm_year && n.tm_yday == 0 && a.tm_mon == 11 && a.tm_mday == 31)) {
        std::strftime(text, sizeof text, "Yesterday %H:%M", &a);
    } else {
        std::strftime(text, sizeof text, "%Y-%m-%d %H:%M", &a);
    }
    return text;
}

// the game's capitals as words ("FORGOTTEN REGION" "Forgotten Region", "SHOP (HEALING POTION)" "Shop (Healing
// Potion)"): each word's first letter kept, the rest small
static std::string words(const char *name) {
    std::string out = name != nullptr ? name : "";
    bool start = true;
    for (char &c : out) {
        bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        if (letter && !start && c >= 'A' && c <= 'Z') {
            c = char(c - 'A' + 'a');
        }
        start = !letter && c != '\'';
    }
    return out;
}

// where a save was made: "Human World - Forgotten Region" (the world first; a place of no world, a shop, alone)
std::string save_place(int area) {
    if (area < 0) {
        return "An area of a mod that is not on";
    }
    std::string out;
    if (const char *world = automap_area_world(area)) {
        out = words(world) + " - ";
    }
    return out + words(automap_area_name(area));
}

} // namespace player_menu
