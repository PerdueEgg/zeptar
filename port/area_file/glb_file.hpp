// Models put into one binary glTF file, each a node at the scene's top with its name. In: the game's units and axes. Out:
// kMetres to a unit, y up. For the editor's export. Any thread.
#ifndef PORT_GLB_FILE_HPP
#define PORT_GLB_FILE_HPP

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "area_images.hpp"
#include "area_models.hpp"
#include "cJSON.h"

namespace port::area {

inline constexpr float kMetres = 0.001F; // the player's eyes are 1600 units up

class GlbFile {
public:
    GlbFile();
    // Its textures are read out of `memory` as it is now. A model with no triangles is left out.
    void add(const std::string &name, const Model &model, const VideoMemory &memory);
    std::vector<std::uint8_t> finish();

private:
    struct JsonGone {
        void operator()(cJSON *json) const { cJSON_Delete(json); }
    };

    int add_view(std::span<const std::uint8_t> bytes);
    int add_floats(const std::vector<float> &values, int each);
    int material_of(const Surface &surface, const Box &box, const VideoMemory &memory);

    std::unique_ptr<cJSON, JsonGone> root_;
    cJSON *scene_, *nodes_, *meshes_, *materials_, *textures_, *images_, *accessors_, *views_; // in root_
    std::vector<std::uint8_t> data_;
};

} // namespace port::area

#endif
