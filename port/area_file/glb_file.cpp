#include "glb_file.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace port::area {

namespace {

constexpr int kFloat = 5126, kUint = 5125; // glTF's component types

cJSON *add_entry(cJSON *list) {
    cJSON *entry = cJSON_CreateObject();
    cJSON_AddItemToArray(list, entry);
    return entry;
}

int last(const cJSON *list) { return cJSON_GetArraySize(list) - 1; }

Box box_of(const Surface &surface) {
    Box box{255, 255, 0, 0};
    for (const Vertex &vertex : surface.vertices) {
        const int x = vertex.uv[0], y = vertex.uv[1];
        box = {std::min(box.left, x), std::min(box.top, y), std::max(box.right, x), std::max(box.bottom, y)};
    }
    box.right++; // (the last pixel too)
    box.bottom++;
    return box;
}

void put_word(std::vector<std::uint8_t> &out, std::size_t word) {
    for (int shift = 0; shift < 32; shift += 8) {
        out.push_back(static_cast<std::uint8_t>(word >> shift));
    }
}

template <typename T> std::span<const std::uint8_t> bytes_of(const std::vector<T> &values) {
    return {reinterpret_cast<const std::uint8_t *>(values.data()), values.size() * sizeof(T)};
}

} // namespace

GlbFile::GlbFile() : root_(cJSON_CreateObject()) {
    cJSON *asset = cJSON_AddObjectToObject(root_.get(), "asset");
    cJSON_AddStringToObject(asset, "version", "2.0");
    cJSON_AddStringToObject(asset, "copyright", "Game data from the player's own disc: not to be shared");
    cJSON_AddItemToArray(cJSON_AddArrayToObject(root_.get(), "extensionsUsed"), cJSON_CreateString("KHR_materials_unlit"));
    cJSON_AddNumberToObject(root_.get(), "scene", 0);
    scene_ = cJSON_AddArrayToObject(add_entry(cJSON_AddArrayToObject(root_.get(), "scenes")), "nodes");
    nodes_ = cJSON_AddArrayToObject(root_.get(), "nodes");
    meshes_ = cJSON_AddArrayToObject(root_.get(), "meshes");
    materials_ = cJSON_AddArrayToObject(root_.get(), "materials");
    textures_ = cJSON_AddArrayToObject(root_.get(), "textures");
    images_ = cJSON_AddArrayToObject(root_.get(), "images");
    accessors_ = cJSON_AddArrayToObject(root_.get(), "accessors");
    views_ = cJSON_AddArrayToObject(root_.get(), "bufferViews");
}

int GlbFile::add_view(std::span<const std::uint8_t> bytes) {
    cJSON *view = add_entry(views_);
    cJSON_AddNumberToObject(view, "buffer", 0);
    cJSON_AddNumberToObject(view, "byteOffset", static_cast<double>(data_.size()));
    cJSON_AddNumberToObject(view, "byteLength", static_cast<double>(bytes.size()));
    data_.insert(data_.end(), bytes.begin(), bytes.end());
    data_.resize((data_.size() + 3) / 4 * 4);
    return last(views_);
}

int GlbFile::add_floats(const std::vector<float> &values, int each) {
    cJSON *accessor = add_entry(accessors_);
    const auto step = static_cast<std::size_t>(each);
    const std::size_t count = values.size() / step;
    cJSON_AddNumberToObject(accessor, "bufferView", add_view(bytes_of(values)));
    cJSON_AddNumberToObject(accessor, "componentType", kFloat);
    cJSON_AddNumberToObject(accessor, "count", static_cast<double>(count));
    cJSON_AddStringToObject(accessor, "type", each == 3 ? "VEC3" : "VEC2");
    cJSON *low = cJSON_AddArrayToObject(accessor, "min"), *high = cJSON_AddArrayToObject(accessor, "max");
    for (std::size_t axis = 0; axis < step; axis++) {
        float least = std::numeric_limits<float>::max(), most = std::numeric_limits<float>::lowest();
        for (std::size_t i = axis; i < values.size(); i += step) {
            least = std::min(least, values[i]);
            most = std::max(most, values[i]);
        }
        cJSON_AddItemToArray(low, cJSON_CreateNumber(static_cast<double>(least)));
        cJSON_AddItemToArray(high, cJSON_CreateNumber(static_cast<double>(most)));
    }
    return last(accessors_);
}

// Named for what glTF cannot say: "added" or "mixed" over what is behind, or what a walked-on surface is
int GlbFile::material_of(const Surface &surface, const Box &box, const VideoMemory &memory) {
    cJSON *material = add_entry(materials_);
    cJSON *shading = cJSON_AddObjectToObject(material, "pbrMetallicRoughness");
    cJSON_AddObjectToObject(cJSON_AddObjectToObject(material, "extensions"), "KHR_materials_unlit");
    if (!surface.kind.empty()) {
        cJSON_AddStringToObject(material, "name", ("walked_" + surface.kind).c_str());
        cJSON_AddStringToObject(material, "alphaMode", "BLEND");
        return last(materials_);
    }
    const bool added = surface.see_through && (surface.page >> 5 & 3) != 0;
    const Picture picture = memory.picture(surface.page, surface.clut, box);
    const bool holes = std::ranges::any_of(picture.pixels, [&picture](std::uint8_t pixel) { return picture.palette[pixel][3] == 0; });
    cJSON_AddStringToObject(material, "name", added ? "added" : surface.see_through ? "mixed" : holes ? "cutout" : "solid");
    if (surface.see_through || holes) {
        cJSON_AddStringToObject(material, "alphaMode", surface.see_through ? "BLEND" : "MASK");
    }
    if (picture.pixels.empty()) {
        return last(materials_);
    }
    cJSON *image = add_entry(images_);
    cJSON_AddNumberToObject(image, "bufferView", add_view(png_of(picture)));
    cJSON_AddStringToObject(image, "mimeType", "image/png");
    cJSON_AddNumberToObject(add_entry(textures_), "source", last(images_));
    cJSON_AddNumberToObject(cJSON_AddObjectToObject(shading, "baseColorTexture"), "index", last(textures_));
    return last(materials_);
}

void GlbFile::add(const std::string &name, const Model &model, const VideoMemory &memory) {
    if (std::ranges::all_of(model, [](const Surface &surface) { return surface.triangles.empty(); })) {
        return;
    }
    cJSON *mesh = add_entry(meshes_);
    cJSON_AddStringToObject(mesh, "name", name.c_str());
    cJSON *primitives = cJSON_AddArrayToObject(mesh, "primitives");
    for (const Surface &surface : model) {
        if (surface.triangles.empty()) {
            continue;
        }
        const Box box = box_of(surface);
        std::vector<float> positions, normals, uvs;
        for (const Vertex &v : surface.vertices) {
            positions.insert(positions.end(), {v.position[0] * kMetres, -v.position[1] * kMetres, -v.position[2] * kMetres});
            normals.insert(normals.end(), {v.normal[0] / 4096, -v.normal[1] / 4096, -v.normal[2] / 4096});
            uvs.insert(uvs.end(), {(static_cast<float>(v.uv[0] - box.left) + 0.5F) / static_cast<float>(box.right - box.left),
                                   (static_cast<float>(v.uv[1] - box.top) + 0.5F) / static_cast<float>(box.bottom - box.top)});
        }
        cJSON *primitive = add_entry(primitives);
        cJSON *attributes = cJSON_AddObjectToObject(primitive, "attributes");
        cJSON_AddNumberToObject(attributes, "POSITION", add_floats(positions, 3));
        cJSON_AddNumberToObject(attributes, "NORMAL", add_floats(normals, 3));
        cJSON_AddNumberToObject(attributes, "TEXCOORD_0", add_floats(uvs, 2));
        cJSON *indices = add_entry(accessors_);
        cJSON_AddNumberToObject(indices, "bufferView", add_view(bytes_of(surface.triangles)));
        cJSON_AddNumberToObject(indices, "componentType", kUint);
        cJSON_AddNumberToObject(indices, "count", static_cast<double>(surface.triangles.size()));
        cJSON_AddStringToObject(indices, "type", "SCALAR");
        cJSON_AddNumberToObject(primitive, "indices", last(accessors_));
        cJSON_AddNumberToObject(primitive, "material", material_of(surface, box, memory));
    }
    cJSON *node = add_entry(nodes_);
    cJSON_AddStringToObject(node, "name", name.c_str());
    cJSON_AddNumberToObject(node, "mesh", last(meshes_));
    cJSON_AddItemToArray(scene_, cJSON_CreateNumber(last(nodes_)));
}

std::vector<std::uint8_t> GlbFile::finish() {
    cJSON_AddNumberToObject(add_entry(cJSON_AddArrayToObject(root_.get(), "buffers")), "byteLength", static_cast<double>(data_.size()));
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(root_.get()), cJSON_free);
    std::string json = text ? text.get() : "{}";
    json.resize((json.size() + 3) / 4 * 4, ' ');
    constexpr std::size_t kMagic = 0x46546C67, kJsonChunk = 0x4E4F534A, kDataChunk = 0x004E4942;
    std::vector<std::uint8_t> out;
    for (const std::size_t word : {kMagic, std::size_t{2}, 28 + json.size() + data_.size(), json.size(), kJsonChunk}) {
        put_word(out, word);
    }
    out.insert(out.end(), json.begin(), json.end());
    put_word(out, data_.size());
    put_word(out, kDataChunk);
    out.insert(out.end(), data_.begin(), data_.end());
    return out;
}

} // namespace port::area
