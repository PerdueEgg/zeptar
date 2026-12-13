// The controller's pictures for Dear ImGui (pad_glyph_fonts.h)
#include "pad_glyph_fonts.h"

#include <cfloat>
#include <cstring>
#include <optional>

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
    float x = at.x;
    float glyph_size = size * 2.2f; // (Kenney's pictures fill about half the letter's height)
    for (const char *button : buttons) {
        std::optional<PadGlyph> glyph =
            pad_glyph(drawn, std::strncmp(button, "Pad ", 4) == 0 ? button + 4 : button); // ("Pad b" or "b")
        if (glyph_font == nullptr || !glyph) {
            continue;
        }
        char text[5];
        utf8(glyph->codepoint, text);
        ImVec2 ext = glyph_font->CalcTextSizeA(glyph_size, FLT_MAX, 0.0f, text);
        ImVec2 p(x, at.y + size * 0.5f - ext.y * 0.5f - size * 0.4f); // (the pictures sit a little low in their line)
        dl->AddText(glyph_font, glyph_size, ImVec2(p.x + 1, p.y + 1), IM_COL32(0, 0, 0, 230), text);
        dl->AddText(glyph_font, glyph_size, p, colour, text);
        x += ext.x;
    }
    if (words != nullptr && words[0] != 0) {
        x += size * 0.3f;
        dl->AddText(text_font, size, ImVec2(x + 1, at.y + 1), IM_COL32(0, 0, 0, 230), words);
        dl->AddText(text_font, size, ImVec2(x, at.y), colour, words);
        x += text_font->CalcTextSizeA(size, FLT_MAX, 0.0f, words).x;
    }
    return x - at.x;
}

} // namespace player_menu
