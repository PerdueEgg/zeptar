// The controller's pictures for the player menu's pages, drawn from Kenney's fonts (pad_glyph_art.h)
#include "pad_glyph_art.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>

#include "game_art.h"
#include "ui_files.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

namespace player_menu {

namespace {

const UiFile *ui_file(const char *name) {
    for (int i = 0; i < ui_file_count; i++) {
        if (std::strcmp(ui_files[i].name, name) == 0) {
            return &ui_files[i];
        }
    }
    return nullptr;
}

constexpr int box_dp = pad_glyph_box_dp;
constexpr float ink_dp = pad_glyph_ink_dp;

} // namespace

bool pad_glyph_image(std::string_view picture, int texels, ArtImage *result) {
    std::optional<PadGlyph> glyph = pad_glyph_of_picture(picture);
    if (!glyph || texels <= 0) {
        return false;
    }
    const char *file_name = nullptr;
    for (const PadFont &f : pad_fonts) {
        if (std::string(f.family) == std::string("pad-") + glyph->css_class) {
            file_name = f.file;
        }
    }
    const UiFile *file = file_name != nullptr ? ui_file(file_name) : nullptr;
    if (file == nullptr) {
        return false;
    }
    static FT_Library library = nullptr;
    if (library == nullptr && FT_Init_FreeType(&library) != 0) {
        library = nullptr;
        return false;
    }
    FT_Face face = nullptr;
    if (FT_New_Memory_Face(library, file->data, FT_Long(file->size), 0, &face) != 0) {
        return false;
    }
    bool made = false;
    // the ink's box in font units, then the size that makes its larger side ink_dp
    if (FT_Load_Char(face, glyph->codepoint, FT_LOAD_NO_SCALE) == 0 && face->glyph->format == FT_GLYPH_FORMAT_OUTLINE) {
        FT_BBox box;
        FT_Outline_Get_CBox(&face->glyph->outline, &box);
        long side = std::max(box.xMax - box.xMin, box.yMax - box.yMin);
        if (side > 0) {
            float px_per_unit = ink_dp * float(texels) / float(side);
            FT_UInt ppem = FT_UInt(px_per_unit * float(face->units_per_EM) + 0.5f);
            if (FT_Set_Pixel_Sizes(face, 0, ppem) == 0 &&
                FT_Load_Char(face, glyph->codepoint, FT_LOAD_RENDER | FT_LOAD_NO_HINTING) == 0) {
                const FT_Bitmap &bm = face->glyph->bitmap;
                ArtImage image;
                image.width = image.height = box_dp * texels;
                image.rgba.assign(size_t(image.width) * size_t(image.height) * 4, 0);
                // the bitmap is the ink's box: centred both ways
                int x0 = (image.width - int(bm.width)) / 2, y0 = (image.height - int(bm.rows)) / 2;
                for (int y = 0; y < int(bm.rows); y++) {
                    for (int x = 0; x < int(bm.width); x++) {
                        int tx = x0 + x, ty = y0 + y;
                        if (tx < 0 || ty < 0 || tx >= image.width || ty >= image.height) {
                            continue;
                        }
                        uint8_t a = bm.buffer[y * bm.pitch + x];
                        uint8_t *px = &image.rgba[(size_t(ty) * size_t(image.width) + size_t(tx)) * 4];
                        px[0] = px[1] = px[2] = 0xe0; // (the keys' label colour, menu.rcss kc)
                        px[3] = a;
                    }
                }
                *result = std::move(image);
                made = true;
            }
        }
    }
    FT_Done_Face(face);
    return made;
}

} // namespace player_menu
