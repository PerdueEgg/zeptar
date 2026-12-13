// The game's request for an update (update_request.h). From Verdite1's libverdite release_update.cpp
// (verdite-project/verdite1), on its own so that the game builds it too.
#include "update_request.h"

#include "cJSON.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <memory>
#include <system_error>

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
    const Document document(cJSON_CreateObject());
    if (!document || !cJSON_AddStringToObject(document.get(), "tag", std::string(tag).c_str()))
        return false;
    const std::unique_ptr<char, decltype(&cJSON_free)> json(cJSON_Print(document.get()), &cJSON_free);
    if (!json)
        return false;
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << json.get() << '\n';
    out.close();
    return !out.fail();
}

std::optional<std::string> update_request_take(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string text(request_most_bytes, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(in.gcount()));
    in.close();
    std::error_code error;
    std::filesystem::remove(file, error);
    const Document document = parse(text);
    const std::string_view tag = document ? text_of(document.get(), "tag") : std::string_view();
    if (!release_tag_is_plain(tag))
        return std::nullopt;
    return std::string(tag);
}

} // namespace launcher
