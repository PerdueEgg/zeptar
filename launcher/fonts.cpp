// The launcher's fonts (fonts.h)
#include "fonts.h"

#include <RmlUi/Core/RenderManager.h>
#include <RmlUi/Core/StringUtilities.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "FontEngineDefault/FontEngineInterfaceDefault.h"
#include "launcher_files.h"
#include "pixel_font_glyphs.h"

namespace launcher {

namespace {

constexpr int cell_px = 12;     // a line's cell: a pixel of air, the glyph's 10 rows, a pixel below
constexpr int glyph_top = 1;    // the glyph's first row in its cell
constexpr int line_px = 14;     // the cell and a pixel above and below
constexpr int space_px = 4;
constexpr int gap_px = 1;       // between glyphs
constexpr int atlas_cell = 14;  // a glyph's place in the atlas: the widest glyph (8), its shadow and air
constexpr int atlas_columns = 16, atlas_rows = 6;
constexpr int first_char = 32, char_count = atlas_columns * atlas_rows; // ASCII 32 .. 127
constexpr int max_scale = 15;
constexpr const char *atlas_prefix = "pixel-font:";

struct Glyph {
    bool ink = false;
    int w = 0;
    const char *const *rows = nullptr;
};

const std::array<Glyph, char_count> &glyphs() {
    static const std::array<Glyph, char_count> all = [] {
        std::array<Glyph, char_count> table{};
        for (const pixel_glyphs::Glyph &g : pixel_glyphs::glyphs) {
            const int at = int(static_cast<unsigned char>(g.c)) - first_char;
            if (at < 0 || at >= char_count)
                continue;
            table[std::size_t(at)] = Glyph{true, int(std::string_view(g.rows[0]).size()), g.rows};
        }
        return table;
    }();
    return all;
}

int drawn_char(Rml::Character character) {
    int c = int(character);
    if (c >= 'a' && c <= 'z')
        c -= 'a' - 'A';
    if (c == ' ' || c == 0xa0)
        return ' ';
    if (c < first_char || c >= first_char + char_count || !glyphs()[std::size_t(c - first_char)].ink)
        return '?';
    return c;
}

int advance_px(int c) {
    return c == ' ' ? space_px : glyphs()[std::size_t(c - first_char)].w + gap_px;
}

int scale_of(Rml::FontFaceHandle handle) {
    return handle >= 1 && handle <= max_scale ? int(handle) : 1;
}

bool is_truetype_family(const Rml::String &family) {
    return Rml::StringUtilities::ToLower(family) == "text";
}

} // namespace

// ---- The heading font --------------------------------------------------------------------------------------------

Rml::FontFaceHandle PixelFont::GetFontFaceHandle(const Rml::String &, Rml::Style::FontStyle, Rml::Style::FontWeight,
                                                 int size) {
    const long scale = std::lround(double(size) / cell_px);
    return Rml::FontFaceHandle(scale < 1 ? 1 : scale > max_scale ? max_scale : scale);
}

Rml::FontEffectsHandle PixelFont::PrepareFontEffects(Rml::FontFaceHandle, const Rml::FontEffectList &) {
    return 0; // (its shadow is baked in)
}

const Rml::FontMetrics &PixelFont::GetFontMetrics(Rml::FontFaceHandle handle) {
    const int k = scale_of(handle);
    Rml::FontMetrics &m = metrics_[k];
    m.size = cell_px * k;
    m.ascent = float((cell_px + 1) * k);
    m.descent = float(k);
    m.line_spacing = float(line_px * k);
    m.x_height = float(8 * k);
    m.underline_position = float(k);
    m.underline_thickness = float(k);
    m.has_ellipsis = false;
    return m;
}

int PixelFont::GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string,
                              const Rml::TextShapingContext &text_shaping_context, Rml::Character) {
    const int k = scale_of(handle);
    float width = 0.0f;
    for (Rml::StringIteratorU8 it(string); it; ++it)
        width += float(advance_px(drawn_char(*it)) * k) + text_shaping_context.letter_spacing;
    return int(std::lround(width));
}

int PixelFont::GenerateString(Rml::RenderManager &render_manager, Rml::FontFaceHandle face_handle,
                              Rml::FontEffectsHandle, Rml::StringView string, Rml::Vector2f position,
                              Rml::ColourbPremultiplied colour, float opacity,
                              const Rml::TextShapingContext &text_shaping_context, Rml::TexturedMeshList &mesh_list) {
    const int k = scale_of(face_handle);
    const std::string source = atlas_prefix + std::to_string(k);
    Rml::TexturedMesh text;
    text.texture = render_manager.LoadTexture(source);
    Rml::ColourbPremultiplied tint = colour;
    if (opacity < 1.0f) {
        auto faded = [&](Rml::byte channel) { return Rml::byte(float(channel) * opacity); };
        tint.red = faded(colour.red);
        tint.green = faded(colour.green);
        tint.blue = faded(colour.blue);
        tint.alpha = faded(colour.alpha);
    }
    const float atlas_w = float(atlas_columns * atlas_cell), atlas_h = float(atlas_rows * atlas_cell);
    float x = std::round(position.x);
    const float top = std::round(position.y) - float(cell_px * k);
    for (Rml::StringIteratorU8 it(string); it; ++it) {
        const int c = drawn_char(*it);
        if (c != ' ') {
            const int cell = c - first_char;
            const int w = glyphs()[std::size_t(cell)].w + 1, h = cell_px + 1; // (the shadow's column and row)
            const float u0 = float(cell % atlas_columns * atlas_cell) / atlas_w;
            const float v0 = float(cell / atlas_columns * atlas_cell) / atlas_h;
            const float u1 = u0 + float(w) / atlas_w, v1 = v0 + float(h) / atlas_h;
            const float x1 = x + float(w * k), y1 = top + float(h * k);
            const int base = int(text.mesh.vertices.size());
            text.mesh.vertices.push_back({{x, top}, tint, {u0, v0}});
            text.mesh.vertices.push_back({{x1, top}, tint, {u1, v0}});
            text.mesh.vertices.push_back({{x1, y1}, tint, {u1, v1}});
            text.mesh.vertices.push_back({{x, y1}, tint, {u0, v1}});
            for (int i : {0, 1, 2, 0, 2, 3})
                text.mesh.indices.push_back(base + i);
        }
        x += float(advance_px(c) * k) + text_shaping_context.letter_spacing;
    }
    const int width = int(std::lround(x - std::round(position.x)));
    if (!text.mesh.indices.empty())
        mesh_list.push_back(std::move(text));
    return width;
}

int PixelFont::GetVersion(Rml::FontFaceHandle) {
    return 0;
}

void PixelFont::ReleaseFontResources() {}

std::optional<FontImage> pixel_font_atlas(std::string_view source) {
    const std::string_view prefix = atlas_prefix;
    if (source.substr(0, prefix.size()) != prefix)
        return std::nullopt;
    const int k = std::atoi(std::string(source.substr(prefix.size())).c_str());
    if (k < 1 || k > max_scale)
        return std::nullopt;
    FontImage atlas;
    atlas.width = atlas_columns * atlas_cell * k;
    atlas.height = atlas_rows * atlas_cell * k;
    atlas.rgba.assign(std::size_t(atlas.width) * std::size_t(atlas.height) * 4, 0);
    auto put = [&](int x, int y, std::uint8_t grey, std::uint8_t alpha) {
        for (int dy = 0; dy < k; dy++) {
            for (int dx = 0; dx < k; dx++) {
                std::uint8_t *out =
                    &atlas.rgba[(std::size_t(y * k + dy) * std::size_t(atlas.width) + std::size_t(x * k + dx)) * 4];
                out[0] = out[1] = out[2] = grey;
                out[3] = alpha;
            }
        }
    };
    for (int cell = 0; cell < char_count; cell++) {
        const Glyph &g = glyphs()[std::size_t(cell)];
        if (!g.ink)
            continue;
        const int at_x = cell % atlas_columns * atlas_cell, at_y = cell / atlas_columns * atlas_cell;
        auto ink = [&](int x, int y) {
            return x >= 0 && y >= 0 && x < g.w && y < 10 && g.rows[y][x] == '#';
        };
        // the shadow first (a pixel down and right, where there is no ink), then the ink: a lighter top half
        for (int y = 0; y <= 10; y++) {
            for (int x = 0; x <= g.w; x++) {
                if (ink(x, y))
                    put(at_x + x, at_y + glyph_top + y, y < 5 ? 255 : 196, 255);
                else if (ink(x - 1, y - 1))
                    put(at_x + x, at_y + glyph_top + y, 0, 176);
            }
        }
    }
    return atlas;
}

// ---- Both, by family ---------------------------------------------------------------------------------------------

LauncherFonts::LauncherFonts() : truetype_(std::make_unique<Rml::FontEngineInterfaceDefault>()) {}

LauncherFonts::~LauncherFonts() = default;

void LauncherFonts::Initialize() {
    pixel_.Initialize();
    truetype_->Initialize();
    const LauncherFile *cabin = launcher_file("Cabin-Regular.ttf");
    if (cabin == nullptr ||
        !truetype_->LoadFontFace(Rml::Span<const Rml::byte>(cabin->data, cabin->size), 0, "text",
                                 Rml::Style::FontStyle::Normal, Rml::Style::FontWeight::Normal, false))
        std::fprintf(stderr, "[launcher] Cabin did not load: the text is in the heading font\n");
}

void LauncherFonts::Shutdown() {
    truetype_handles_.clear();
    truetype_->Shutdown();
    pixel_.Shutdown();
}

Rml::FontEngineInterface &LauncherFonts::engine(Rml::FontFaceHandle handle) {
    return truetype_handles_.count(handle) != 0 ? *truetype_ : static_cast<Rml::FontEngineInterface &>(pixel_);
}

Rml::FontFaceHandle LauncherFonts::GetFontFaceHandle(const Rml::String &family, Rml::Style::FontStyle style,
                                                     Rml::Style::FontWeight weight, int size) {
    if (is_truetype_family(family)) {
        if (Rml::FontFaceHandle handle = truetype_->GetFontFaceHandle(family, style, weight, size)) {
            truetype_handles_.insert(handle);
            return handle;
        }
    }
    return pixel_.GetFontFaceHandle(family, style, weight, size);
}

Rml::FontEffectsHandle LauncherFonts::PrepareFontEffects(Rml::FontFaceHandle handle,
                                                         const Rml::FontEffectList &font_effects) {
    return engine(handle).PrepareFontEffects(handle, font_effects);
}

const Rml::FontMetrics &LauncherFonts::GetFontMetrics(Rml::FontFaceHandle handle) {
    return engine(handle).GetFontMetrics(handle);
}

int LauncherFonts::GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string,
                                  const Rml::TextShapingContext &text_shaping_context, Rml::Character prior_character) {
    return engine(handle).GetStringWidth(handle, string, text_shaping_context, prior_character);
}

int LauncherFonts::GenerateString(Rml::RenderManager &render_manager, Rml::FontFaceHandle face_handle,
                                  Rml::FontEffectsHandle font_effects_handle, Rml::StringView string,
                                  Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity,
                                  const Rml::TextShapingContext &text_shaping_context,
                                  Rml::TexturedMeshList &mesh_list) {
    return engine(face_handle)
        .GenerateString(render_manager, face_handle, font_effects_handle, string, position, colour, opacity,
                        text_shaping_context, mesh_list);
}

int LauncherFonts::GetVersion(Rml::FontFaceHandle handle) {
    return engine(handle).GetVersion(handle);
}

void LauncherFonts::ReleaseFontResources() {
    truetype_->ReleaseFontResources();
    pixel_.ReleaseFontResources();
}

} // namespace launcher
