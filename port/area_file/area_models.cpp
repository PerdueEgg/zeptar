#include "area_models.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>
#include <tuple>

namespace port::area {

namespace {

using Bytes = std::span<const std::uint8_t>;
using Turn = std::array<std::array<double, 3>, 3>;
using Point = std::array<double, 3>;

constexpr std::size_t kModelHeader = 12, kPartHeader = 40;
constexpr std::uint32_t kMostParts = 1024, kMostNodes = 1024;

// Reads that are checked: past the file's end they give 0, and `damaged` says so
class Reader {
public:
    explicit Reader(Bytes bytes) : bytes_(bytes) {}
    int u8(std::size_t at) {
        if (at >= bytes_.size()) {
            damaged = true;
            return 0;
        }
        return bytes_[at];
    }
    int u16(std::size_t at) { return u8(at) | u8(at + 1) << 8; }
    int s16(std::size_t at) { return static_cast<std::int16_t>(u16(at)); }
    std::uint32_t u32(std::size_t at) { return static_cast<std::uint32_t>(u16(at)) | static_cast<std::uint32_t>(u16(at + 2)) << 16; }
    int s32(std::size_t at) { return static_cast<int>(u32(at)); }
    Point point(std::size_t at) { return {static_cast<double>(s16(at)), static_cast<double>(s16(at + 2)), static_cast<double>(s16(at + 4))}; }

    bool damaged = false;

private:
    Bytes bytes_;
};

// The four kinds of face in the order they lie: where each corner's point and normal are named
struct FaceKind {
    std::size_t bytes;
    int corners;
    std::size_t count_at; // in the part's header
    std::array<std::size_t, 4> points, normals;
};
constexpr FaceKind kFaceKinds[] = {
    {20, 3, 0x18, {14, 16, 18, 0}, {12, 12, 12, 0}},
    {28, 4, 0x1C, {18, 20, 22, 24}, {16, 16, 16, 16}},
    {24, 3, 0x1A, {14, 18, 22, 0}, {12, 16, 20, 0}},
    {32, 4, 0x1E, {18, 22, 26, 30}, {16, 20, 24, 28}},
};
constexpr std::array<std::size_t, 4> kTexturePlaces = {0, 4, 8, 12};
constexpr std::array<std::array<std::size_t, 3>, 2> kHalves = {{{0, 2, 1}, {1, 2, 3}}}; // a quad's triangles, around the way glTF has them: the other way than the game

struct Part {
    std::size_t points, normals, faces, header;
};

Part part_at(Reader &file, int part) {
    const std::size_t header = kModelHeader + static_cast<std::size_t>(part) * kPartHeader;
    return {kModelHeader + file.u32(header), kModelHeader + file.u32(header + 8), kModelHeader + file.u32(header + 16), header};
}

std::size_t face_bytes(Reader &file, const Part &part) {
    std::size_t all = 0;
    for (const FaceKind &kind : kFaceKinds) {
        all += kind.bytes * static_cast<std::size_t>(file.u16(part.header + kind.count_at));
    }
    return all;
}

std::array<float, 3> as_floats(const Point &p) { return {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])}; }

// Where each of a part's points is, by its place in the file's list
using Placed = std::map<int, Point>;

// The part's drawn faces, sorted into surfaces by their texture words. `moved`: points that are not where the file has
// them; `turn`: the normals' own.
void add_drawn(Reader &file, const Part &part, const Placed &moved, const Turn *turn, Model &out) {
    std::map<std::tuple<int, int, bool>, std::size_t> numbers;
    std::size_t at = part.faces;
    for (const FaceKind &kind : kFaceKinds) {
        for (int n = file.u16(part.header + kind.count_at); n > 0 && !file.damaged; n--, at += kind.bytes) {
            constexpr int kSeeThrough = 2; // (of the PS1's drawing command)
            const int clut = file.u16(at + 2), page = file.u16(at + 6);
            const bool see_through = (file.u8(at + 11) & kSeeThrough) != 0;
            const auto [found, fresh] = numbers.try_emplace({page, clut, see_through}, out.size());
            if (fresh) {
                out.push_back({"", page, clut, see_through, {}, {}});
            }
            Surface &surface = out[found->second];
            const auto first = static_cast<std::uint32_t>(surface.vertices.size());
            for (std::size_t corner = 0; corner < static_cast<std::size_t>(kind.corners); corner++) {
                const int point = file.u16(at + kind.points[corner]);
                const auto place = moved.find(point / 8);
                Point normal = file.point(part.normals + static_cast<std::size_t>(file.u16(at + kind.normals[corner])));
                if (turn != nullptr) {
                    const Point was = normal;
                    for (std::size_t row = 0; row < 3; row++) {
                        normal[row] = (*turn)[row][0] * was[0] + (*turn)[row][1] * was[1] + (*turn)[row][2] * was[2];
                    }
                }
                const std::size_t uv = at + kTexturePlaces[corner];
                surface.vertices.push_back(
                    {as_floats(place != moved.end() ? place->second : file.point(part.points + static_cast<std::size_t>(point))),
                     as_floats(normal), {static_cast<std::uint8_t>(file.u8(uv)), static_cast<std::uint8_t>(file.u8(uv + 1))}});
            }
            for (std::size_t half = 0; half + 2 < static_cast<std::size_t>(kind.corners); half++) {
                for (const std::size_t corner : kHalves[half]) {
                    surface.triangles.push_back(first + static_cast<std::uint32_t>(corner));
                }
            }
        }
    }
}

// (docs/AUTOMAP.md, "Face flags")
const char *walked_kind(int flags) {
    constexpr int kFloor = 1, kWall = 2, kWater = 0x40, kHurts = 0x80 | 0x100 | 0x200;
    if ((flags & kHurts) != 0) {
        return "hazard";
    }
    if ((flags & kWater) != 0) {
        return "water";
    }
    return (flags & kWall) != 0 ? "wall" : (flags & kFloor) != 0 ? "floor" : "ceiling";
}

// ---- A skeleton standing as its first animation begins -------------------------------------------------------------

struct Node {
    int key = -1, part = -1, parent = -1; // (numbers of parts and of nodes)
    Point rotation{}, scale{1, 1, 1}, shift{};
    Turn turn{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
};

Turn operator*(const Turn &a, const Turn &b) {
    Turn out{};
    for (std::size_t row = 0; row < 3; row++) {
        for (std::size_t column = 0; column < 3; column++) {
            for (std::size_t i = 0; i < 3; i++) {
                out[row][column] += a[row][i] * b[i][column];
            }
        }
    }
    return out;
}

Point operator*(const Turn &a, const Point &p) {
    Point out{};
    for (std::size_t row = 0; row < 3; row++) {
        out[row] = a[row][0] * p[0] + a[row][1] * p[1] + a[row][2] * p[2];
    }
    return out;
}

// About z, then y, then x; `rotation` in 4096ths
Turn turn_of(const Point &rotation) {
    std::array<double, 3> s{}, c{};
    for (std::size_t axis = 0; axis < 3; axis++) {
        s[axis] = std::sin(rotation[axis] * 2 * std::numbers::pi / 4096);
        c[axis] = std::cos(rotation[axis] * 2 * std::numbers::pi / 4096);
    }
    const Turn x{{{1, 0, 0}, {0, c[0], -s[0]}, {0, s[0], c[0]}}};
    const Turn y{{{c[1], 0, s[1]}, {0, 1, 0}, {-s[1], 0, c[1]}}};
    const Turn z{{{c[2], -s[2], 0}, {s[2], c[2], 0}, {0, 0, 1}}};
    return x * y * z;
}

// The commands of a skeleton's clip (decomp/src/game/anim/anim.c, anim_node_command)
class Skeleton {
public:
    Skeleton(Reader &file, int parts) : file_(file), parts_(parts), most_(static_cast<std::size_t>(file.u16(6))) {
        ids_ = file.u32(12);
        const std::size_t clips = file.u32(20);
        std::size_t block = file.u32(clips) + 4;
        const std::uint32_t blocks = file.u32(block);
        block += 4;
        for (std::uint32_t i = 0; i < blocks && file.u32(block + 4) == 0 && !file.damaged; i++) {
            std::size_t command = block + 8;
            for (int n = file.u16(block + 2); n > 0 && !file.damaged; n--) {
                run(command);
                command += static_cast<std::size_t>(file.u8(command + 3)) * 4;
            }
            block += static_cast<std::size_t>(file.u16(block)) * 4;
        }
    }

    const std::vector<Node> &nodes() const { return nodes_; }

    // Its turn and shift in the model
    std::pair<Turn, Point> place(const Node &node) const {
        Turn turn = node.turn;
        Point shift = node.shift;
        const Node *up = &node;
        for (std::size_t i = 0; i < kMostNodes && up->parent >= 0; i++) { // (a circle ends too)
            up = &nodes_[static_cast<std::size_t>(up->parent)];
            shift = up->turn * shift;
            for (std::size_t axis = 0; axis < 3; axis++) {
                shift[axis] += up->shift[axis];
            }
            turn = up->turn * turn;
        }
        return {turn, shift};
    }

private:
    int find(int key) const {
        const auto found = std::find_if(nodes_.begin(), nodes_.end(), [key](const Node &node) { return node.key == key; });
        return found != nodes_.end() ? static_cast<int>(found - nodes_.begin()) : -1;
    }

    int part_with_id(int id) {
        for (int part = 0; part < parts_ && !file_.damaged; part++) {
            if (file_.u32(ids_ + static_cast<std::size_t>(part) * 4) == static_cast<std::uint32_t>(id)) {
                return part;
            }
        }
        return -1;
    }

    void run(std::size_t at) {
        constexpr int kTransform = 1, kPart = 2, kParent = 3, kNode = 8;
        const int key = file_.u16(at), op = file_.u8(at + 2) & 15, flags = file_.u8(at + 2) >> 4;
        const int found = find(key);
        if (op == kNode && flags == 0 && found < 0 && nodes_.size() < std::min<std::size_t>(most_, kMostNodes)) {
            nodes_.emplace_back().key = key;
        }
        if (found < 0) {
            return;
        }
        Node &node = nodes_[static_cast<std::size_t>(found)];
        if (op == kNode && flags == 1) {
            node.part = -1;
        } else if (op == kParent) {
            const std::uint32_t parent = file_.u32(at + 4);
            node.parent = parent == 0 || parent == 0xFFFF ? -1 : find(static_cast<int>(parent));
            node.parent = node.parent == found ? -1 : node.parent;
        } else if (op == kPart) {
            node.part = part_with_id(file_.u16(at + 4));
        } else if (op == kTransform) {
            transform(node, at + 4, flags);
        }
    }

    void transform(Node &node, std::size_t at, int flags) {
        const bool relative = (flags & 1) != 0;
        const auto take = [relative](double &value, double to) { value = relative ? value + to : to; };
        if ((flags & 2) != 0) {
            for (std::size_t axis = 0; axis < 3; axis++) {
                take(node.rotation[axis], file_.s32(at + axis * 4) / 360.0);
            }
            at += 12;
        }
        if ((flags & 4) != 0) {
            for (std::size_t axis = 0; axis < 3; axis++) {
                const double to = file_.s16(at + axis * 2) / 4096.0;
                node.scale[axis] = relative ? node.scale[axis] * to : to;
            }
            at += 8;
        }
        if ((flags & 8) != 0) {
            for (std::size_t axis = 0; axis < 3; axis++) {
                take(node.shift[axis], file_.s32(at + axis * 4));
                node.shift[axis] = static_cast<std::int16_t>(static_cast<std::int64_t>(node.shift[axis])); // (the game keeps 16 bits)
            }
        }
        if ((flags & 7) != 0) {
            node.turn = turn_of(node.rotation);
            if ((flags & 5) != 0) {
                for (auto &row : node.turn) {
                    for (std::size_t axis = 0; axis < 3; axis++) {
                        row[axis] *= node.scale[axis];
                    }
                }
            }
        }
    }

    Reader &file_;
    int parts_;
    std::size_t most_, ids_ = 0;
    std::vector<Node> nodes_;
};

std::uint32_t points_in(Reader &file, const Part &part) {
    constexpr std::uint32_t kMost = 8192; // (a face names a point by 16 bits, 8 to a point)
    return std::min(file.u32(part.header + 4), kMost);
}

// The first clip's first shape, added to the part's points
Placed first_shape(Reader &file, Reader &model, const Part &part) {
    const std::size_t clip = file.u32(file.u32(16)), key = file.u32(clip + 4);
    const std::size_t shape = file.u32(file.u32(12) + static_cast<std::size_t>(file.u8(key + 3)) * 4);
    Placed out;
    for (std::uint32_t i = 0; i < points_in(model, part) && !file.damaged; i++) {
        Point at = model.point(part.points + std::size_t{i} * 8);
        const Point by = file.point(shape + std::size_t{i} * 8);
        for (std::size_t axis = 0; axis < 3; axis++) {
            at[axis] += by[axis];
        }
        out[static_cast<int>(i)] = at;
    }
    return out;
}

} // namespace

int part_count(Bytes model) {
    Reader file(model);
    const std::uint32_t count = file.u32(8);
    return file.damaged || count > kMostParts ? 0 : static_cast<int>(count);
}

Model drawn_part(Bytes model, int part) {
    Reader file(model);
    Model out;
    add_drawn(file, part_at(file, part), {}, nullptr, out);
    return file.damaged ? Model{} : out;
}

Model walked_part(Bytes model, int number) {
    Reader file(model);
    const Part part = part_at(file, number);
    std::map<std::string, Surface> kinds;
    std::size_t at = part.faces + face_bytes(file, part);
    for (const auto &[count_at, corners] : {std::pair<std::size_t, std::size_t>{0x20, 3}, {0x24, 4}}) {
        for (int n = file.u16(part.header + count_at); n > 0 && !file.damaged; n--) {
            const std::string kind = walked_kind(file.u16(at + 2));
            Surface &surface = kinds[kind];
            surface.kind = kind;
            const auto first = static_cast<std::uint32_t>(surface.vertices.size());
            const Point normal = file.point(part.normals + static_cast<std::size_t>(file.u16(at + 4)));
            for (std::size_t corner = 0; corner < corners; corner++) {
                const auto point = static_cast<std::size_t>(file.u16(at + 6 + corner * 2));
                surface.vertices.push_back({as_floats(file.point(part.points + point)), as_floats(normal), {}});
            }
            for (std::size_t half = 0; half + 2 < corners; half++) {
                for (const std::size_t corner : kHalves[half]) {
                    surface.triangles.push_back(first + static_cast<std::uint32_t>(corner));
                }
            }
            at += corners == 3 ? 12 : 16;
        }
    }
    Model out;
    for (auto &[kind, surface] : kinds) {
        out.push_back(std::move(surface));
    }
    return file.damaged ? Model{} : out;
}

Model standing_model(Bytes bytes) {
    Reader file(bytes);
    const std::size_t start = file.u32(8);
    if (file.damaged || start >= bytes.size()) {
        return {};
    }
    const Bytes whole = bytes.subspan(start);
    const int parts = part_count(whole);
    Reader model(whole);
    const bool animated = file.u16(4) != 0;
    Model out;
    if (animated && file.u16(6) != 0) {
        const Skeleton skeleton(file, parts);
        for (const Node &node : skeleton.nodes()) {
            if (node.part < 0) {
                continue;
            }
            const Part part = part_at(model, node.part);
            const auto [turn, shift] = skeleton.place(node);
            Placed placed;
            for (std::uint32_t i = 0; i < points_in(model, part) && !model.damaged; i++) {
                Point at = turn * model.point(part.points + std::size_t{i} * 8);
                for (std::size_t axis = 0; axis < 3; axis++) {
                    at[axis] += shift[axis];
                }
                placed[static_cast<int>(i)] = at;
            }
            add_drawn(model, part, placed, &turn, out);
        }
    } else if (parts > 0) {
        const Part part = part_at(model, 0);
        add_drawn(model, part, animated ? first_shape(file, model, part) : Placed{}, nullptr, out);
    }
    return file.damaged || model.damaged ? Model{} : out;
}

} // namespace port::area
