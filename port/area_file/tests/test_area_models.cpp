// port/area_file's pictures, models and glTF: made-up ones, and damaged ones, which give nothing or less but never read
// past their end (this runs under the sanitizers).
#include "../area_images.hpp"
#include "../area_models.hpp"
#include "../glb_file.hpp"

#include <cstdio>
#include <string>

using namespace port::area;
using Bytes = std::vector<std::uint8_t>;

namespace {

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void put16(Bytes &out, int value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
}
void put32(Bytes &out, int value) {
    put16(out, value);
    put16(out, value >> 16);
}
void put_all(Bytes &out, std::initializer_list<int> values) {
    for (const int value : values) {
        put16(out, value);
    }
}

// A part with one GT4 face and one quad that is walked on, 4 points
Bytes made_model() {
    Bytes out;
    put32(out, 0), put32(out, 0), put32(out, 1); // one part
    put32(out, 40 + 32 + 16), put32(out, 4), put32(out, 40 + 32 + 16 + 32), put32(out, 1), put32(out, 40), put32(out, 0);
    put_all(out, {0, 0, 0, 1, 0, 0, 1, 0});
    put_all(out, {0x0000, 64 * 2, 0x0003, 0x0020, 0x0300, 0x0200, 0x0303, 0}); // uvs, palette (0, 2), page 0, see-through
    put_all(out, {0, 0, 0, 8, 0, 16, 0, 24});
    put_all(out, {0, 1, 0, 0, 8, 16, 24, 0}); // walked on: a floor
    put_all(out, {0, 0, 0, 0, 1000, 0, 0, 0, 0, 0, 1000, 0, 1000, 0, 1000, 0});
    put_all(out, {0, -4096, 0, 0});
    return out;
}

// The model as a file with one clip whose first shape is 10 further along x
Bytes made_file() {
    const Bytes model = made_model();
    Bytes out;
    constexpr int kModel = 24, kShapes = 4;
    const int shapes_at = kModel + static_cast<int>(model.size()), clip = shapes_at + kShapes + 32;
    put32(out, 0), put16(out, 1), put16(out, 0), put32(out, kModel), put32(out, shapes_at), put32(out, clip), put32(out, 0);
    out.insert(out.end(), model.begin(), model.end());
    put32(out, shapes_at + kShapes);
    for (int i = 0; i < 4; i++) {
        put_all(out, {10, 0, 0, 0});
    }
    put32(out, clip + 4), put32(out, 1), put32(out, clip + 12); // the clips' list, a clip of one key, its key
    put_all(out, {30, 0});
    return out;
}

// An image longer than a run of the game's reading: the row cut off at its end is there again after it
void images_in_runs() {
    constexpr int kWide = 128, kHigh = 200;
    constexpr std::size_t kRun = 0x8000;
    Bytes images;
    const auto put_row = [&images](int row) {
        for (int x = 0; x < kWide; x++) {
            put_all(images, {row << 8 | x});
        }
    };
    put_all(images, {0, 0, kWide, kHigh, 0, 0, kWide, kHigh});
    for (int row = 0; row < kHigh; row++) {
        if (images.size() < kRun && images.size() + kWide * 2 > kRun) {
            images.resize(kRun, 0xEE);
        }
        put_row(row);
    }
    VideoMemory memory;
    memory.load_images(images);
    const int page = 1 << 7;
    CHECK(memory.picture(page, 0, {0, kHigh - 1, 6, kHigh}).pixels == Bytes({0, kHigh - 1, 1, kHigh - 1, 2, kHigh - 1}));
    CHECK(memory.picture(page, 0, {0, 127, 4, 128}).pixels == Bytes({0, 127, 1, 127}));
}

void pictures() {
    Bytes images;
    put_all(images, {0, 0, 1, 4, 0, 0, 1, 4, 0x3210, 0x3210, 0x3210, 0x3210}); // 4 x 4 pixels: 0 1 2 3 in each row
    put_all(images, {0, 2, 16, 1, 0, 2, 16, 1, 0, 31, 31 << 5, 0x7FFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    put_all(images, {0xFFFF});
    VideoMemory memory;
    memory.load_images(images);
    const Picture picture = memory.picture(0, 64 * 2, {1, 0, 4, 2});
    CHECK(picture.width == 3 && picture.height == 2 && picture.pixels == Bytes({1, 2, 3, 1, 2, 3}));
    CHECK(picture.palette.size() == 16 && picture.palette[0][3] == 0 && picture.palette[1] == (std::array<std::uint8_t, 4>{255, 0, 0, 255}));
    CHECK(memory.has_palette(64 * 2) && !memory.has_palette(64 * 5));
    CHECK(memory.picture(2 << 7, 0, {0, 0, 8, 8}).pixels.empty());
    const Bytes png = png_of(picture);
    CHECK(png.size() > 60 && png[1] == 'P');
    for (std::size_t size = 0; size < images.size(); size++) {
        VideoMemory other;
        other.load_images(std::span(images).first(size));
        other.load_tims(std::span(images).first(size));
    }
    Bytes outside;
    put_all(outside, {1000, 500, 100, 100, 1000, 500, 100, 100});
    outside.resize(30000);
    memory.load_images(outside);
    images_in_runs();

    GlbFile glb;
    glb.add("part_0", drawn_part(made_model(), 0), memory);
    glb.add("walked_0", walked_part(made_model(), 0), memory);
    glb.add("empty", {}, memory);
    const Bytes file = glb.finish();
    const std::string text(file.begin(), file.end());
    CHECK(text.starts_with("glTF") && text.find("\"name\":\"part_0\"") != std::string::npos && text.find("\"mixed\"") == std::string::npos);
    CHECK(text.find("\"added\"") != std::string::npos && text.find("\"walked_floor\"") != std::string::npos);
    CHECK(text.find("empty") == std::string::npos);
}

void models() {
    const Bytes model = made_model(), file = made_file();
    CHECK(part_count(model) == 1);
    const Model drawn = drawn_part(model, 0), walked = walked_part(model, 0), standing = standing_model(file);
    CHECK(drawn.size() == 1 && drawn[0].triangles.size() == 6 && drawn[0].vertices.size() == 4 && drawn[0].see_through);
    CHECK(drawn.size() == 1 && drawn[0].vertices[3].position == (std::array<float, 3>{1000, 0, 1000}));
    CHECK(drawn.size() == 1 && drawn[0].vertices[3].uv == (std::array<std::uint8_t, 2>{3, 3}));
    CHECK(drawn.size() == 1 && drawn[0].triangles == (std::vector<std::uint32_t>{0, 2, 1, 1, 2, 3})); // (glTF's faces go around the other way)
    CHECK(walked.size() == 1 && walked[0].kind == "floor" && walked[0].triangles.size() == 6);
    CHECK(standing.size() == 1 && standing[0].vertices[0].position == (std::array<float, 3>{10, 0, 0}));
    for (std::size_t size = 0; size < file.size(); size++) { // cut short anywhere
        standing_model(std::span(file).first(size));
        drawn_part(std::span(model).first(std::min(size, model.size())), 0);
        walked_part(std::span(model).first(std::min(size, model.size())), 0);
    }
    for (std::size_t at = 0; at < file.size(); at++) { // any byte wrong, and said to be a skeleton too
        for (const bool skeleton : {false, true}) {
            Bytes wrong = file;
            wrong[6] = skeleton ? 4 : 0;
            wrong[at] = 0xFF;
            standing_model(wrong);
        }
    }
}

} // namespace

int main() {
    pictures();
    models();
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
