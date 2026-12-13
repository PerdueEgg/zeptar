// A controller's buttons as pictures in each family's look (port/ui/pad_glyphs.h)
#include "pad_glyphs.h"

#include <SDL3/SDL_gamepad.h> // (the types' numbers only: nothing of SDL is called)

#include <cctype>
#include <cstdio>

namespace player_menu {

namespace {

PadLook look_now = PadLook::game;

bool same(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); i++) {
        if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) {
            return false;
        }
    }
    return true;
}

// The buttons a picture is drawn for, by SDL's name (after "Pad "), in the families' tables' order
const char *const button_names[] = {
    "a",         "b",          "x",           "y",           "back",         "start",
    "leftstick", "rightstick", "leftshoulder", "rightshoulder", "lefttrigger", "righttrigger",
    "dpup",      "dpdown",     "dpleft",      "dpright",     "dpupdown",     "dpleftright",
};
constexpr int button_count = int(sizeof button_names / sizeof button_names[0]);

// Each family's pictures, as Kenney's fonts name them (the outlined ones, as Holyland's and Citadel's menus)
struct Family {
    const char *css_class;
    unsigned glyph[button_count];
};

const Family playstation = {"playstation",
                            {
                                0xE04C, // a (south): playstation_button_cross_outline
                                0xE042, // b (east): playstation_button_circle_outline
                                0xE052, // x (west): playstation_button_square_outline
                                0xE054, // y (north): playstation_button_triangle_outline
                                0xE006, // back: playstation3_button_select_outline (the PS1's SELECT)
                                0xE008, // start: playstation3_button_start_outline (the PS1's START)
                                0xE04E, // leftstick: playstation_button_l3_outline
                                0xE050, // rightstick: playstation_button_r3_outline
                                0xE07B, // leftshoulder: playstation_trigger_l1_outline
                                0xE083, // rightshoulder: playstation_trigger_r1_outline
                                0xE07F, // lefttrigger: playstation_trigger_l2_outline
                                0xE087, // righttrigger: playstation_trigger_r2_outline
                                0xE061, // dpup: playstation_dpad_up_outline
                                0xE058, // dpdown: playstation_dpad_down_outline
                                0xE05C, // dpleft: playstation_dpad_left_outline
                                0xE05F, // dpright: playstation_dpad_right_outline
                                0xE063, // dpupdown: playstation_dpad_vertical_outline
                                0xE05A, // dpleftright: playstation_dpad_horizontal_outline
                            }};

const Family xbox = {"xbox",
                     {
                         0xE005, // a: xbox_button_a_outline
                         0xE007, // b: xbox_button_b_outline
                         0xE01F, // x: xbox_button_x_outline
                         0xE021, // y: xbox_button_y_outline
                         0xE01D, // back: xbox_button_view_outline
                         0xE015, // start: xbox_button_menu_outline
                         0xE046, // leftstick: xbox_ls_outline
                         0xE04C, // rightstick: xbox_rs_outline
                         0xE044, // leftshoulder: xbox_lb_outline
                         0xE04A, // rightshoulder: xbox_rb_outline
                         0xE048, // lefttrigger: xbox_lt_outline
                         0xE04E, // righttrigger: xbox_rt_outline
                         0xE036, // dpup: xbox_dpad_up_outline
                         0xE025, // dpdown: xbox_dpad_down_outline
                         0xE029, // dpleft: xbox_dpad_left_outline
                         0xE02C, // dpright: xbox_dpad_right_outline
                         0xE038, // dpupdown: xbox_dpad_vertical_outline
                         0xE027, // dpleftright: xbox_dpad_horizontal_outline
                     }};

// a Switch's: B where SDL's south (an Xbox's A) sits, A at east, Y at west, X at north
const Family nintendo = {"nintendo",
                         {
                             0xE007, // a (south): switch_button_b_outline
                             0xE005, // b (east): switch_button_a_outline
                             0xE01B, // x (west): switch_button_y_outline
                             0xE019, // y (north): switch_button_x_outline
                             0xE00D, // back: switch_button_minus_outline
                             0xE00F, // start: switch_button_plus_outline
                             0xE05E, // leftstick: switch_stick_l_press
                             0xE066, // rightstick: switch_stick_r_press
                             0xE00B, // leftshoulder: switch_button_l_outline
                             0xE011, // rightshoulder: switch_button_r_outline
                             0xE01D, // lefttrigger: switch_button_zl_outline
                             0xE01F, // righttrigger: switch_button_zr_outline
                             0xE03D, // dpup: switch_dpad_up_outline
                             0xE034, // dpdown: switch_dpad_down_outline
                             0xE038, // dpleft: switch_dpad_left_outline
                             0xE03B, // dpright: switch_dpad_right_outline
                             0xE03F, // dpupdown: switch_dpad_vertical_outline
                             0xE036, // dpleftright: switch_dpad_horizontal_outline
                         }};

const struct {
    PadSetting setting;
    const char *value;
} setting_values[] = {{PadSetting::automatic, "auto"},
                      {PadSetting::game, "game"},
                      {PadSetting::playstation, "playstation"},
                      {PadSetting::xbox, "xbox"},
                      {PadSetting::nintendo, "switch"}};

} // namespace

const PadFont pad_fonts[3] = {
    {"kenney_input_playstation_series.ttf", "pad-playstation", PadLook::playstation},
    {"kenney_input_xbox_series.ttf", "pad-xbox", PadLook::xbox},
    {"kenney_input_nintendo_switch.ttf", "pad-nintendo", PadLook::nintendo},
};

std::optional<PadSetting> pad_setting_of(std::string_view value) {
    for (const auto &s : setting_values) {
        if (same(value, s.value)) {
            return s.setting;
        }
    }
    return std::nullopt;
}

const char *pad_setting_value(PadSetting setting) {
    for (const auto &s : setting_values) {
        if (s.setting == setting) {
            return s.value;
        }
    }
    return "auto";
}

const char *pad_look_name(PadLook look) {
    switch (look) {
    case PadLook::game:
        return "game";
    case PadLook::playstation:
        return "playstation";
    case PadLook::xbox:
        return "xbox";
    case PadLook::nintendo:
        return "switch";
    }
    return "game";
}

PadLook pad_look(PadSetting setting, int sdl_gamepad_type) {
    switch (setting) {
    case PadSetting::game:
        return PadLook::game;
    case PadSetting::playstation:
        return PadLook::playstation;
    case PadSetting::xbox:
        return PadLook::xbox;
    case PadSetting::nintendo:
        return PadLook::nintendo;
    case PadSetting::automatic:
        break;
    }
    switch (sdl_gamepad_type) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        return PadLook::game; // (the game's own pictures are a PlayStation's)
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return PadLook::nintendo;
    default:
        return PadLook::xbox; // (Xbox's, Steam Deck's, generic controllers' and none known: as the other ports)
    }
}

void set_pad_look(PadLook look) {
    look_now = look;
}

PadLook current_pad_look() {
    return look_now;
}

std::optional<PadGlyph> pad_glyph(PadLook look, std::string_view button) {
    const Family *family = look == PadLook::playstation ? &playstation
                           : look == PadLook::xbox      ? &xbox
                           : look == PadLook::nintendo  ? &nintendo
                                                        : nullptr;
    if (family == nullptr) {
        return std::nullopt;
    }
    for (int i = 0; i < button_count; i++) {
        if (same(button, button_names[i])) {
            return PadGlyph{family->css_class, family->glyph[i]};
        }
    }
    return std::nullopt;
}

std::string pad_glyph_picture(const PadGlyph &glyph) {
    char text[64];
    std::snprintf(text, sizeof text, "pad-glyph:%s:%X", glyph.css_class, glyph.codepoint);
    return text;
}

std::optional<PadGlyph> pad_glyph_of_picture(std::string_view picture) {
    constexpr std::string_view prefix = "pad-glyph:";
    if (picture.substr(0, prefix.size()) != prefix) {
        return std::nullopt;
    }
    std::string_view rest = picture.substr(prefix.size());
    size_t colon = rest.find(':');
    if (colon == std::string_view::npos) {
        return std::nullopt;
    }
    std::string_view css_class = rest.substr(0, colon), hex = rest.substr(colon + 1);
    unsigned cp = 0;
    for (char c : hex) {
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0) {
            return std::nullopt;
        }
        cp = cp * 16 + unsigned(v);
    }
    for (const Family *f : {&playstation, &xbox, &nintendo}) {
        if (css_class == f->css_class && !hex.empty()) {
            return PadGlyph{f->css_class, cp};
        }
    }
    return std::nullopt;
}

} // namespace player_menu
