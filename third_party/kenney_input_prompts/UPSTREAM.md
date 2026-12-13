# Kenney's Input Prompts

Input Prompts 1.5 by Kenney (https://www.kenney.nl/assets/input-prompts), the three controller fonts, unchanged:
`kenney_input_playstation_series.ttf`, `kenney_input_xbox_series.ttf`, `kenney_input_nintendo_switch.ttf`. They are
the same files (same git blobs) as Holyland's `port/ui/res/fonts/` and Citadel's, which carry them for the same job.
Each font keeps its pictures in the private use area from U+E000, so each is its own font family.

Creative Commons Zero, CC0: see `CC0-Kenney-Input-Prompts.txt` (Kenney's own licence file, as shipped).

The controller's prompts are drawn in them when a Kenney look is in use (`port/ui/pad_glyphs.h`: Xbox, Switch,
PlayStation; the game's own PlayStation pictures are the other look). `cmake/rmlui.cmake` carries them inside the
program; the player menu draws each glyph as a picture through FreeType (`port/ui/pad_glyph_art.cpp`: its ink centred
in a key's 16 dp box), the automap as Dear ImGui fonts (`port/ui/pad_glyph_fonts.cpp`).
