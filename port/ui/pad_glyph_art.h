// The controller's pictures in a Kenney look (pad_glyphs.h) for the player menu's pages (rml_imgui.cpp draws a
// "game-art:pad-glyph:CLASS:HEX" image with it): each drawn from Kenney's font (carried in ui_files) by FreeType as a
// key's 16 x 16 dp box with the glyph's ink measured and centred in it, its larger side 14 dp (a face button's ring;
// the shoulders' pills no taller), so every button sits on the key bar's centre line whatever the font puts under or
// above it (an Xbox's LB is a low pill on the font's baseline, a Switch's stick stands taller).
#ifndef PORT_UI_PAD_GLYPH_ART_H
#define PORT_UI_PAD_GLYPH_ART_H

#include <string_view>

#include "pad_glyphs.h"

namespace player_menu {

struct ArtImage; // (game_art.h)

constexpr int pad_glyph_box_dp = 16;     // a key's box
constexpr float pad_glyph_ink_dp = 14.0f; // the ink's larger side

// The picture that name (pad_glyph_picture) names, at `texels` texels a dp: light grey ink on clear, centred, into
// *out; false for a name that is none or a font that does not load
bool pad_glyph_image(std::string_view picture, int texels, ArtImage *out);

} // namespace player_menu

#endif
