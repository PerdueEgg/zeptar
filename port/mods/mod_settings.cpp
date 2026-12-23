#include "mod_settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

#include "cJSON.h"

namespace port::mods {

namespace {

constexpr std::size_t kMostSettings = 64;
constexpr std::size_t kMostKeyLetters = 40;
constexpr int kMostNumber = 1'000'000;

std::string text_of(const cJSON *object, const char *name) {
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, name));
    return text != nullptr ? text : "";
}

int number_of(const cJSON *object, const char *name, int otherwise) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (cJSON_IsBool(item)) {
        return cJSON_IsTrue(item) ? 1 : 0;
    }
    if (!cJSON_IsNumber(item) || !std::isfinite(item->valuedouble)) {
        return otherwise;
    }
    return static_cast<int>(std::clamp(item->valuedouble, -static_cast<double>(kMostNumber), static_cast<double>(kMostNumber)));
}

// Letters, digits, "_" and "-": it is written in files of the player's
bool is_key(std::string_view key) {
    return !key.empty() && key.size() <= kMostKeyLetters && std::ranges::all_of(key, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

// The entry's key, or nullopt with the problem said
template <typename Entry>
std::optional<std::string> new_key(const cJSON *entry, const std::vector<Entry> &before, const std::string &what,
                                   std::vector<std::string> &problems) {
    std::string key = text_of(entry, "key");
    if (!is_key(key)) {
        problems.push_back(what + " is left out: its \"key\" is not letters, digits, \"_\" and \"-\", at most 40");
        return std::nullopt;
    }
    if (std::ranges::find(before, key, &Entry::key) != before.end()) {
        problems.push_back(what + " \"" + key + "\" is left out: there is one already");
        return std::nullopt;
    }
    return key;
}

std::string label_of(const cJSON *entry, const std::string &key) {
    std::string label = text_of(entry, "label");
    return label.empty() ? key : label;
}

// What is wrong, "" nothing
std::string read_values(const cJSON *entry, Setting &setting) {
    const std::string type = text_of(entry, "type");
    if (type == "toggle") {
        return "";
    }
    if (type == "choice") {
        setting.kind = SettingKind::choice;
        const cJSON *choice = nullptr;
        cJSON_ArrayForEach(choice, cJSON_GetObjectItemCaseSensitive(entry, "choices")) {
            if (cJSON_IsString(choice)) {
                setting.choices.emplace_back(choice->valuestring);
            }
        }
        setting.most = static_cast<int>(setting.choices.size()) - 1;
        return setting.choices.empty() ? "it has no \"choices\"" : "";
    }
    if (type == "number") {
        setting.kind = SettingKind::number;
        setting.least = number_of(entry, "min", 0);
        setting.most = number_of(entry, "max", 100);
        setting.step = std::max(1, number_of(entry, "step", 1));
        return setting.most > setting.least ? "" : "its \"max\" is not over its \"min\"";
    }
    return R"(its "type" is not "toggle", "choice" or "number")";
}

} // namespace

std::vector<Setting> read_settings(const cJSON *mod_json, std::vector<std::string> &problems) {
    std::vector<Setting> out;
    const cJSON *entry = nullptr;
    cJSON_ArrayForEach(entry, cJSON_GetObjectItemCaseSensitive(mod_json, "settings")) {
        if (out.size() == kMostSettings) {
            problems.emplace_back("only the first 64 settings are used");
            break;
        }
        const auto key = new_key(entry, out, "a setting", problems);
        if (!key) {
            continue;
        }
        Setting setting;
        setting.key = *key;
        setting.label = label_of(entry, *key);
        setting.help = text_of(entry, "help");
        if (const std::string problem = read_values(entry, setting); !problem.empty()) {
            problems.push_back("the setting \"" + *key + "\" is left out: " + problem);
            continue;
        }
        setting.otherwise = allowed(setting, number_of(entry, "default", setting.least));
        out.push_back(std::move(setting));
    }
    return out;
}

std::vector<Key> read_keys(const cJSON *mod_json, std::vector<std::string> &problems) {
    std::vector<Key> out;
    const cJSON *entry = nullptr;
    cJSON_ArrayForEach(entry, cJSON_GetObjectItemCaseSensitive(mod_json, "keys")) {
        if (const auto key = new_key(entry, out, "a key", problems)) {
            out.push_back({*key, label_of(entry, *key), text_of(entry, "default")});
        }
    }
    return out;
}

int allowed(const Setting &setting, std::int64_t value) {
    return static_cast<int>(std::clamp<std::int64_t>(value, setting.least, setting.most));
}

} // namespace port::mods
