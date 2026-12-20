// The game's request for an update (update_request.h). From Verdite1's libverdite release_update.cpp
// (verdite-project/verdite1), on its own so that the game builds it too.
#include "update_request.h"

#include "cJSON.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <system_error>
#include <thread>
#include <utility>

namespace launcher {
namespace {
constexpr std::size_t tag_most_chars = 40;
constexpr std::size_t request_most_bytes = 4096;

struct DocumentFree {
    void operator()(cJSON *document) const { cJSON_Delete(document); }
};
using Document = std::unique_ptr<cJSON, DocumentFree>;

Document parse(std::string_view json) { return Document(cJSON_ParseWithLength(json.data(), json.size())); }

std::string_view text_of(const cJSON *object, const char *key) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);
    return cJSON_IsString(item) && item->valuestring ? std::string_view(item->valuestring) : std::string_view();
}

// a small file's whole text; nothing when it is not there
std::optional<std::string> read_small(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string text(request_most_bytes, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(in.gcount()));
    return text;
}

// {"key": "value", ...}, written beside and then renamed: the other program, polling, never reads half of it
bool write_texts(const std::filesystem::path &file,
                 std::initializer_list<std::pair<const char *, std::string>> texts) {
    const Document document(cJSON_CreateObject());
    if (!document)
        return false;
    for (const auto &[key, value] : texts) {
        if (!cJSON_AddStringToObject(document.get(), key, value.c_str()))
            return false;
    }
    const std::unique_ptr<char, decltype(&cJSON_free)> json(cJSON_Print(document.get()), &cJSON_free);
    if (!json)
        return false;
    std::filesystem::path part = file;
    part += ".part";
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out << json.get() << '\n';
    out.close();
    if (out.fail())
        return false;
    std::error_code error;
    for (int tries = 0; tries < 10; tries++) {
        std::filesystem::rename(part, file, error);
        if (!error)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10)); // (Windows: the other program reads the old one)
    }
    return false;
}
} // namespace

bool release_tag_is_plain(std::string_view tag) {
    std::string_view rest = tag;
    if (rest.starts_with('v') || rest.starts_with('V'))
        rest.remove_prefix(1);
    const auto allowed = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '.' || c == '-'; };
    return tag.size() <= tag_most_chars && !rest.empty() && std::isdigit(static_cast<unsigned char>(rest.front())) != 0 &&
           std::all_of(tag.begin(), tag.end(), allowed);
}

bool update_request_write(const std::filesystem::path &file, std::string_view tag) {
    if (!release_tag_is_plain(tag))
        return false;
    return write_texts(file, {{"tag", std::string(tag)}});
}

std::optional<std::string> update_request_take(const std::filesystem::path &file) {
    const std::optional<std::string> text = read_small(file);
    if (!text)
        return std::nullopt;
    std::error_code error;
    std::filesystem::remove(file, error);
    const Document document = parse(*text);
    const std::string_view tag = document ? text_of(document.get(), "tag") : std::string_view();
    if (!release_tag_is_plain(tag))
        return std::nullopt;
    return std::string(tag);
}

bool update_ask_write(const std::filesystem::path &file, std::string_view id) {
    return write_texts(file, {{"id", std::string(id)}});
}

std::optional<std::string> update_ask_take(const std::filesystem::path &file) {
    const std::optional<std::string> text = read_small(file);
    if (!text)
        return std::nullopt;
    std::error_code error;
    std::filesystem::remove(file, error);
    const Document document = parse(*text);
    const std::string_view id = document ? text_of(document.get(), "id") : std::string_view();
    if (id.empty())
        return std::nullopt;
    return std::string(id);
}

bool update_answer_write(const std::filesystem::path &file, std::string_view id, bool ok) {
    return write_texts(file, {{"id", std::string(id)}, {"answer", ok ? "ok" : "failed"}});
}

std::optional<bool> update_answer_read(const std::filesystem::path &file, std::string_view id) {
    const std::optional<std::string> text = read_small(file);
    const Document document = text ? parse(*text) : nullptr;
    if (!document || id.empty() || text_of(document.get(), "id") != id)
        return std::nullopt;
    return text_of(document.get(), "answer") == "ok";
}

} // namespace launcher
