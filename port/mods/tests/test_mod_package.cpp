// port/mods/zip_file.hpp and mod_package.hpp: data deflated by zlib, zips whole and damaged, packages that are not mods or
// would leave their folder, and installing, updating and installing at start.
#include "../../report/zip_archive.hpp"
#include "../mod_list.hpp"
#include "../mod_package.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include "deflated.inc"

namespace {

namespace fs = std::filesystem;
using namespace port::mods;
using Bytes = std::vector<std::uint8_t>;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

constexpr std::size_t kMost = std::size_t{1} << 20;
constexpr const char *kDetails = R"({"game": "zeptar", "name": "The Maid"})";

bool says(const std::string &text, const char *words) { return text.find(words) != std::string::npos; }

Bytes bytes_of(const std::string &text) { return {text.begin(), text.end()}; }

Bytes lines() {
    std::string out;
    for (int i = 0; i < 300; i++) {
        out += "line " + std::to_string(i % 37) + " of a mod's script, line after line\n";
    }
    return bytes_of(out);
}

Bytes zip_of(const std::vector<std::pair<std::string, std::string>> &files) {
    std::vector<report::ZipEntry> entries;
    entries.reserve(files.size());
    for (const auto &[path, text] : files) {
        entries.push_back({path, bytes_of(text)});
    }
    return report::zip_archive(entries, 1795000000).value_or(Bytes());
}

void put(const fs::path &file, const Bytes &bytes) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::string text_in(const fs::path &file) {
    const auto bytes = read_file(file, kMost);
    return bytes ? std::string(bytes->begin(), bytes->end()) : "(none)";
}

void inflating() {
    const Bytes wanted = lines();
    for (const std::span<const std::uint8_t> packed : {std::span<const std::uint8_t>(kDynamic), std::span<const std::uint8_t>(kFixed)}) {
        CHECK(inflate(packed, wanted.size()) == wanted);
        CHECK(!inflate(packed, wanted.size() - 1) && !inflate(packed, wanted.size() + 1));
        for (std::size_t length = 0; length < packed.size(); length++) {
            CHECK(!inflate(packed.first(length), wanted.size()));
        }
        Bytes wrong(packed.begin(), packed.end());
        for (std::size_t at = 0; at < wrong.size(); at++) { // (whatever comes out: nothing out of bounds)
            for (const int bit : {1, 8, 128}) {
                wrong[at] ^= static_cast<std::uint8_t>(bit);
                const auto out = inflate(wrong, wanted.size());
                CHECK(!out || out->size() == wanted.size());
                wrong[at] ^= static_cast<std::uint8_t>(bit);
            }
        }
    }
    const Bytes stored{1, 2, 0, 0xFD, 0xFF, 7, 8};
    CHECK(inflate(stored, 2) == Bytes({7, 8}));
}

void zips() {
    const Bytes zip = zip_of({{"a.txt", "one"}, {"b/c.txt", ""}});
    const auto back = read_zip(zip, kMost);
    CHECK(back && back->size() == 2 && (*back)[0].path == "a.txt" && (*back)[0].data == bytes_of("one") && (*back)[1].data.empty());
    CHECK(!read_zip(zip, 2) && !read_zip({}, kMost));
    for (std::size_t length = 0; length < zip.size(); length++) {
        CHECK(!read_zip(std::span(zip).first(length), kMost));
    }
    Bytes wrong = zip;
    for (std::size_t at = 0; at < wrong.size(); at++) { // (some bytes, such as the dates, do not matter)
        wrong[at] ^= 0xFF;
        const auto out = read_zip(wrong, kMost);
        CHECK(!out || out->size() <= 2);
        wrong[at] ^= 0xFF;
    }
}

void reading(const fs::path &root) {
    std::string problem;
    const auto read = [&](const std::string &name, const std::vector<std::pair<std::string, std::string>> &files) {
        put(root / name, zip_of(files));
        problem.clear();
        return read_package(root / name, problem);
    };
    const auto in_folder = read("x.stmod", {{"maid/mod.json", kDetails}, {"maid/scripts/main.gd", "a"}});
    CHECK(in_folder && in_folder->id == "maid" && in_folder->name == "The Maid" && in_folder->files[1].path == "scripts/main.gd");
    const auto at_top = read("my mod!.stmod", {{"mod.json", R"({"game": "zeptar"})"}, {"maps/017.json", "{}"}});
    CHECK(at_top && at_top->id == "my-mod-" && at_top->name == "my-mod-");
    const auto hidden = read("x.stmod", {{".maid/mod.json", kDetails}});
    CHECK(hidden && hidden->id == "maid");
    CHECK(!read("x.stmod", {{"mod.json", R"({"game": "holyland"})"}}) && says(problem, "another game"));
    CHECK(!read("x.stmod", {{"mod.json", "{"}}) && says(problem, "mod.json"));
    CHECK(!read("x.stmod", {{"readme.txt", ""}}) && says(problem, "not a mod"));
    CHECK(!read("x.stmod", {}) && !problem.empty());
    for (const char *path : {"../out.txt", "a/../../out.txt", "/out.txt", "C:/out.txt", "a\\..\\out.txt", "a//b", "./a", "con.txt", "a/LPT1",
                             "a.", "a "}) {
        CHECK(!read("x.stmod", {{"mod.json", kDetails}, {path, "x"}}) && says(problem, "leave the mod's folder"));
    }
    CHECK(!read_package(root / "nowhere.stmod", problem));
}

void installing(const fs::path &root) {
    const fs::path mods = root / "mods";
    put(mods / "plain/mod.json", bytes_of(kDetails));
    CHECK(install_waiting(mods).empty());
    put(mods / "maid.stmod", zip_of({{"maid/mod.json", kDetails}, {"maid/scripts/main.gd", "one"}, {"maid/gone.txt", ""}}));
    put(mods / "broken.stmod", bytes_of("not a zip"));
    const auto first = install_waiting(mods);
    CHECK(first.size() == 2 && first[0].file == "broken.stmod" && first[0].id.empty() && !first[0].problem.empty());
    CHECK(first.size() == 2 && first[1].id == "maid" && first[1].problem.empty());
    CHECK(text_in(mods / "maid/scripts/main.gd") == "one");
    CHECK(!fs::exists(mods / "maid.stmod") && fs::exists(mods / ".installed/maid.stmod") && fs::exists(mods / "broken.stmod"));
    put(mods / "Maid 2.STMOD", zip_of({{"maid/mod.json", kDetails}, {"maid/scripts/main.gd", "two"}}));
    const auto second = install_waiting(mods);
    CHECK(second.size() == 2 && second[0].id == "maid");
    CHECK(text_in(mods / "maid/scripts/main.gd") == "two" && !fs::exists(mods / "maid/gone.txt"));
    CHECK(text_in(mods / ".old-maid/scripts/main.gd") == "one" && !fs::exists(mods / ".new-maid"));
    const auto list = read_mods(mods, {});
    CHECK(list.size() == 2 && list[0].id == "maid" && list[0].standing == Standing::off); // (it has code)
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "st_mods_package_test";
    fs::remove_all(root);
    inflating();
    zips();
    reading(root);
    installing(root);
    fs::remove_all(root);
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
