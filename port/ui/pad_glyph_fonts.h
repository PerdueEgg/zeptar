// The controller's pictures in a Kenney look (pad_glyphs.h) for what Dear ImGui draws itself (the automap's keys):
// Kenney's fonts (carried in ui_files) in ImGui's atlas, each glyph's ink centred on the middle of the text's
// capitals and no larger than a face button's. The game's own art is not in ImGui's atlas: its look draws there as
// Kenney's PlayStation pictures. (The player menu's pages draw them as pictures: pad_glyph_art.h.)
#ifndef PORT_UI_PAD_GLYPH_FONTS_H
#define PORT_UI_PAD_GLYPH_FONTS_H

#include <initializer_list>

#include "imgui.h"
#include "pad_glyphs.h"

namespace player_menu {

// into the current ImGui context's atlas (menu.cpp load_font, after the menu's own font); logs a font that fails
void load_pad_glyph_fonts();

// The controller's buttons (binding names, "Pad b", or the names after "Pad ": pad_glyphs.h), then the words, in a
// line at `at`: the pictures about `size` tall, in the look given, with a shadow as the automap's text. Returns the
// line's width
float draw_pad_prompt(ImDrawList *dl, ImVec2 at, float size, ImU32 colour, PadLook look,
                      std::initializer_list<const char *> buttons, const char *words);

} // namespace player_menu

#endif
