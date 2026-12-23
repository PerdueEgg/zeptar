// The mods' pictures on the screen (port/include/port/screen_pictures.h): Verdot's ScreenPictures, with the files of this game's mods.
#include <span>
#include <string>

#include <screen_pictures.hpp>

#include <port/screen_pictures.h>

#include "mod_files.hpp"

static_assert(PORT_SCREEN_PICTURE_WHOLE == verdot::kWholeScreen);

namespace {

struct Screen {
    verdot::ScreenPictures pictures{[](std::string_view file) { return port::scripts::bytes_of_mod_file(file, verdot::kMostPictureBytes); }};
    bool hud_hidden = false;
    std::string problem; // what a function says stays good until the next call
};

Screen &screen() {
    static Screen kept;
    return kept;
}

} // namespace

extern "C" const char *port_screen_picture_set(const char *mod, const char *key, const char *file, const PortPicturePlace *place) {
    screen().problem = screen().pictures.show(mod, key, file, {place->across, place->down, place->height, place->part});
    return screen().problem.empty() ? nullptr : screen().problem.c_str();
}

extern "C" void port_screen_picture_remove(const char *mod, const char *key) {
    screen().pictures.hide(mod, key);
}

extern "C" void port_screen_pictures_clear(void) {
    screen().pictures.clear();
    screen().hud_hidden = false;
}

extern "C" int port_screen_pictures_count(void) {
    return static_cast<int>(screen().pictures.size());
}

extern "C" unsigned int port_screen_pictures_change(void) {
    return screen().pictures.change();
}

extern "C" void port_screen_pictures_draw(unsigned char *rgba, int w, int h) {
    if (w > 0 && h > 0) {
        screen().pictures.draw(std::span(rgba, static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4), w, h);
    }
}

extern "C" void port_hud_show(int shown) {
    screen().hud_hidden = shown == 0;
}

extern "C" int port_skip_hud_records(void) {
    return screen().hud_hidden ? 1 : 0;
}
