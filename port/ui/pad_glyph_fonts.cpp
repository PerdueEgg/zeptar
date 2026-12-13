// The controller's pictures for Dear ImGui (pad_glyph_fonts.h)
#include "pad_glyph_fonts.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <string>
#include <cstring>
#include <optional>

#include "game_art.h"
#include "ui_files.h"

extern "C" void port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));

namespace player_menu {

namespace {

ImFont *fonts[3]; // pad_fonts' order; for the current context

const UiFile *ui_file(const char *name) {
    for (int i = 0; i < ui_file_count; i++) {
        if (std::strcmp(ui_files[i].name, name) == 0) {
            return &ui_files[i];
        }
    }
    return nullptr;
}

ImFont *font_of(PadLook look) {
    PadLook want = look == PadLook::game ? PadLook::playstation : look;
    for (int i = 0; i < 3; i++) {
        if (pad_fonts[i].look == want) {
            return fonts[i];
        }
    }
    return nullptr;
}

// a code point as UTF-8 (Kenney's are all in U+E000..U+EFFF: three bytes)
void utf8(unsigned cp, char out[5]) {
    if (cp < 0x80) {
        out[0] = char(cp);
        out[1] = 0;
    } else if (cp < 0x800) {
        out[0] = char(0xC0 | (cp >> 6));
        out[1] = char(0x80 | (cp & 0x3F));
        out[2] = 0;
    } else {
        out[0] = char(0xE0 | (cp >> 12));
        out[1] = char(0x80 | ((cp >> 6) & 0x3F));
        out[2] = char(0x80 | (cp & 0x3F));
        out[3] = 0;
    }
}

} // namespace

void load_pad_glyph_fonts() {
    ImGuiIO &io = ImGui::GetIO();
    for (int i = 0; i < 3; i++) {
        fonts[i] = nullptr;
        const UiFile *file = ui_file(pad_fonts[i].file);
        if (file == nullptr) {
            port_log("[menu] the font %s is not in the program: the automap names the buttons\n", pad_fonts[i].file);
            continue;
        }
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false; // (the program's own bytes)
        std::strncpy(config.Name, pad_fonts[i].family, sizeof config.Name - 1);
        fonts[i] = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char *>(file->data), int(file->size), 32.0f,
                                                  &config);
        if (fonts[i] == nullptr) {
            port_log("[menu] the font %s did not load: the automap names the buttons\n", pad_fonts[i].file);
        }
    }
}

float draw_pad_prompt(ImDrawList *dl, ImVec2 at, float size, ImU32 colour, PadLook look,
                      std::initializer_list<const char *> buttons, const char *words) {
    ImFont *text_font = ImGui::GetFont();
    ImFont *glyph_font = font_of(look);
    PadLook drawn = look == PadLook::game ? PadLook::playstation : look;
    // the shared centre line: the middle of the words' capitals (an H's ink), from the line's top
    ImFontGlyph *cap = text_font->GetFontBaked(size)->FindGlyph('H');
    float centre = cap != nullptr ? (cap->Y0 + cap->Y1) * 0.5f : size * 0.5f;
    float ink_side = size * 1.2f; // (the largest side of a picture's ink: a face button's ring; pills no taller)
    float x = at.x;
    for (const char *button : buttons) {
        std::optional<PadGlyph> glyph =
            pad_glyph(drawn, std::strncmp(button, "Pad ", 4) == 0 ? button + 4 : button); // ("Pad b" or "b")
        if (glyph_font == nullptr || !glyph) {
            continue;
        }
        // the glyph's ink measured at a reference size, then drawn at the size that makes its larger side
        // ink_side, its ink's middle on the centre line, whatever the font puts under or over it
        const float reference = 64.0f;
        ImFontGlyph *g = glyph_font->GetFontBaked(reference)->FindGlyph(ImWchar(glyph->codepoint));
        if (g == nullptr) {
            continue;
        }
        float side = std::max(g->X1 - g->X0, g->Y1 - g->Y0);
        if (side <= 0.0f) {
            continue;
        }
        float glyph_size = reference * ink_side / side;
        // (then measured again at that size: ImGui bakes each size on its own, its corners on whole pixels)
        if (ImFontGlyph *at_size = glyph_font->GetFontBaked(glyph_size)->FindGlyph(ImWchar(glyph->codepoint))) {
            g = at_size;
        }
        float ink_mid_y = (g->Y0 + g->Y1) * 0.5f, ink_left = g->X0, ink_w = g->X1 - g->X0;
        char text[5];
        utf8(glyph->codepoint, text);
        ImVec2 p(x - ink_left, at.y + centre - ink_mid_y);
        dl->AddText(glyph_font, glyph_size, ImVec2(p.x + 1, p.y + 1), IM_COL32(0, 0, 0, 230), text);
        dl->AddText(glyph_font, glyph_size, p, colour, text);
        x += ink_w + size * 0.15f;
    }
    if (words != nullptr && words[0] != 0) {
        x += size * 0.2f;
        dl->AddText(text_font, size, ImVec2(x + 1, at.y + 1), IM_COL32(0, 0, 0, 230), words);
        dl->AddText(text_font, size, ImVec2(x, at.y), colour, words);
        x += text_font->CalcTextSizeA(size, FLT_MAX, 0.0f, words).x;
    }
    return x - at.x;
}

} // namespace player_menu
