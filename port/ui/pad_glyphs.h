// A controller's buttons as pictures in each family's look, for every prompt the port draws (the F1 menu's prompt
// bar and Key Bindings, the save screens, the setup, the hint, the automap): the game's own BUTTON-config pictures
// (game_art.h's pad-*), or Kenney's Input Prompts (CC0, third_party/kenney_input_prompts) for a PlayStation's
// (Cross, Circle, L1), an Xbox's (A, B, LB; also Steam Deck and other controllers) or a Switch's (B, A, L where
// SDL's south, east and left shoulder sit). The other ports' tables (Holyland's and Citadel's
// port/ui/pad_glyphs.hpp), but for SELECT and START, which a PlayStation shows as the PS1's own words.
//
// Which look: the setting pad_glyphs (auto, game, playstation, xbox, switch); auto follows SDL's type of the
// controller used last (SDL_GetGamepadTypeForID): a PlayStation's draws the game's own art (the cross-port
// standard: Kenney for Xbox and Switch, the game's art allowed for PlayStation), a Switch's the Switch look, every
// other the Xbox look. Buttons are named as the settings file names them, by SDL's place names (a is the bottom
// face button: Cross, A, or a Switch's B), so the meaning stays where the game puts it (the game's CROSS is the
// bottom button on every controller) and only the picture changes.
// Pure: no SDL calls, RmlUi or ImGui here (port/ui/tests/test_player_menu.cpp checks it).
#ifndef PORT_UI_PAD_GLYPHS_H
#define PORT_UI_PAD_GLYPHS_H

#include <optional>
#include <string>
#include <string_view>

namespace player_menu {

// What the controller's prompts are drawn as
enum class PadLook {
    game,        // the game's own pictures (game_art.h pad-*, START / SELECT as keys)
    playstation, // Kenney's PlayStation pictures
    xbox,        // Kenney's Xbox pictures
    nintendo,    // Kenney's Switch pictures
};

// The setting (pad_glyphs in the settings file)
enum class PadSetting { automatic, game, playstation, xbox, nintendo };

// "auto", "game", "playstation", "xbox", "switch"; nullopt for anything else
std::optional<PadSetting> pad_setting_of(std::string_view value);
const char *pad_setting_value(PadSetting setting);
const char *pad_look_name(PadLook look); // "game", "playstation", "xbox", "switch" (for logs)

// The look for that setting with a controller of that SDL_GamepadType (SDL_GAMEPAD_TYPE_PS5, ...; 0 when none is
// known)
PadLook pad_look(PadSetting setting, int sdl_gamepad_type);

// The look every prompt uses now (the player menu sets it each picture; the game's own at the start)
void set_pad_look(PadLook look);
PadLook current_pad_look();

// A Kenney picture: its font family's class (menu.rcss: pad.playstation, ...) and its code point there
struct PadGlyph {
    const char *css_class;
    unsigned codepoint;
};

// The picture of a controller button, by its name after "Pad " ("a", "leftshoulder", "dpup"; also "dpupdown" and
// "dpleftright", the d-pad's two axes as one picture, and "lefttrigger", "righttrigger"), in a Kenney look; nullopt
// for the game's look and for a button without one (the guide button, paddles)
std::optional<PadGlyph> pad_glyph(PadLook look, std::string_view button);

// The picture's name for the menu's images (rml_imgui.cpp draws it from the font: pad_glyph_fonts.h), drawn as a
// key is, a 16 x 16 box: "pad-glyph:xbox:E005"
std::string pad_glyph_picture(const PadGlyph &glyph);
// That name's glyph back; nullopt for a name that is none
std::optional<PadGlyph> pad_glyph_of_picture(std::string_view picture);

// The fonts the pictures need (ui_files, from third_party/kenney_input_prompts), each a family named after its
// class: "pad-playstation", "pad-xbox", "pad-nintendo"
struct PadFont {
    const char *file;
    const char *family;
    PadLook look;
};
extern const PadFont pad_fonts[3];

} // namespace player_menu

#endif
