#include "model_parts.hpp"

namespace port::mods {

std::optional<Model> read_model(Bytes file) {
    constexpr std::size_t kFileHeader = 12;
    if (file.size() < kFileHeader) {
        return std::nullopt;
    }
    Model out{word_at(file, 8), {}};
    if (out.start > file.size() || file.size() - out.start < kModelHeader) {
        return std::nullopt;
    }
    const std::size_t body = out.start + kModelHeader, room = file.size() - body;
    const std::size_t parts = word_at(file, out.start + 8);
    if (parts > room / kPartHeader) {
        return std::nullopt;
    }
    for (std::size_t number = 0; number < parts; number++) {
        const std::size_t header = body + number * kPartHeader;
        const std::size_t points = word_at(file, header), normals = word_at(file, header + 0x08), faces = word_at(file, header + 0x10);
        Part part{header, body + points, body + normals, body + faces, word_at(file, header + 0x04), word_at(file, header + 0x0C), 0};
        for (const FaceKind &kind : kFaceKinds) {
            part.faces_bytes += half_at(file, header + kind.count_at) * kind.bytes;
        }
        const auto fits = [room](std::size_t at, std::size_t bytes) { return at <= room && bytes <= room - at; };
        if (!fits(points, part.point_count * kPointBytes) || !fits(normals, part.normal_count * kPointBytes) || !fits(faces, part.faces_bytes)) {
            return std::nullopt;
        }
        out.parts.push_back(part);
    }
    return out;
}

} // namespace port::mods
