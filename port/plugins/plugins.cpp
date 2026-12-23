// The mods' plugins loaded, told what happens, and answered (modding/include/zeptar_mod.h, port/include/port/plugins.h).
#include <port/plugins.h>

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <port/controls.h>
#include <port/host.h>
#include <port/mod_settings.h>
#include <port/savestate.h>
#include <port/update_notice.h>

#include "../../modding/include/zeptar_mod.h"
#include "../mods/used_mods.hpp"
#include "../platform/data_dir.h"
#include "cJSON.h"
#include "game_names.hpp"
#include "hooks.hpp"

extern "C" void port_hook_probe(void); // game/hook_probe.c

struct Handler {
    ZtEvent event;
    ZtHandler call;
    void *user;
};

struct ZtMod {
    std::string id, folder, kept, data;
    std::vector<Handler> handlers;
};

namespace {

namespace fs = std::filesystem;
using namespace port::plugins;
using Json = std::unique_ptr<cJSON, void (*)(cJSON *)>;

constexpr std::size_t kMostHandlers = 64;
#ifdef _WIN32
constexpr const char *kSystem = "windows-x64";
#else
constexpr const char *kSystem = "linux-x64";
#endif

struct Plugins {
    std::deque<ZtMod> loaded; // (each plugin has its ZtMod's address)
    Hooks hooks{game_names(), reinterpret_cast<void *>(port_hook_probe)};
    bool may_hook = false; // within zt_mod_init
    bool in_event = false;
};

Plugins &plugins() {
    static Plugins state;
    return state;
}

// ---- What a plugin may call ---------------------------------------------------------------------------------------

void log_line(ZtMod *mod, const char *format, ...) {
    std::array<char, 2048> line{};
    std::va_list args;
    va_start(args, format);
    std::vsnprintf(line.data(), line.size(), format, args);
    va_end(args);
    port_log("[%s] %s\n", mod->id.c_str(), line.data());
}

const char *mod_id(ZtMod *mod) { return mod->id.c_str(); }
const char *mod_folder(ZtMod *mod) { return mod->folder.c_str(); }

int mod_used(const char *id) {
    const auto used = port::mods::used_mods();
    return id != nullptr && std::ranges::find(used, id, &port::mods::Mod::id) != used.end() ? 1 : 0;
}

void on(ZtMod *mod, ZtEvent event, ZtHandler handler, void *user) {
    if (handler == nullptr || mod->handlers.size() >= kMostHandlers) {
        log_line(mod, "a handler is left out: %s", handler == nullptr ? "it is NULL" : "there are 64 already");
        return;
    }
    mod->handlers.push_back({event, handler, user});
}

static_assert(static_cast<int>(ZT_VECTOR) == PORT_SCRIPTS_VECTOR && static_cast<int>(ZT_TEXT) == PORT_SCRIPTS_TEXT &&
              static_cast<int>(ZT_FLOAT) == PORT_SCRIPTS_FLOAT && static_cast<int>(ZT_INT) == PORT_SCRIPTS_INT &&
              static_cast<int>(ZT_BOOL) == PORT_SCRIPTS_BOOL && static_cast<int>(ZT_NIL) == PORT_SCRIPTS_NIL);

const char *ask(ZtMod * /*mod*/, const char *name, const ZtValue *args, int count, ZtValue *result) {
    std::vector<PortScriptsValue> values;
    for (int i = 0; args != nullptr && i < count; i++) {
        const ZtValue &from = args[i];
        PortScriptsValue to{static_cast<PortScriptsType>(from.type), from.number, from.real, from.text, {}};
        std::ranges::copy(from.vector, std::begin(to.vector));
        values.push_back(to);
    }
    for (const PortScriptsEntry *entry = st_scripts_functions; name != nullptr && entry->name != nullptr; entry++) {
        if (std::string_view(name) != entry->name) {
            continue;
        }
        PortScriptsValue answer{};
        const char *problem = entry->call(values.data(), static_cast<int>(values.size()), &answer);
        if (result != nullptr) {
            *result = {static_cast<ZtType>(answer.type), answer.number, answer.real, answer.text, {}};
            std::ranges::copy(answer.vector, std::begin(result->vector));
        }
        return problem;
    }
    return "the game has no such function";
}

const char *kept(ZtMod *mod) { return mod->kept.c_str(); }
void keep(ZtMod *mod, const char *text) { mod->kept = text != nullptr ? text : ""; }

void *symbol(const char *name) {
    const GameName *found = name != nullptr ? find_name(game_names(), name) : nullptr;
    return found != nullptr ? found->at : nullptr;
}

int hook(ZtMod *mod, const char *name, void *replacement, void **original) {
    const std::string function = name != nullptr ? name : "";
    const std::string problem = plugins().may_hook ? plugins().hooks.hook(mod->id, function, replacement, original)
                                                   : "it is too late: only in zt_mod_init";
    if (!problem.empty()) {
        log_line(mod, "%s is not hooked: %s", function.c_str(), problem.c_str());
    }
    return problem.empty() ? 1 : 0;
}

int setting(ZtMod *mod, const char *key) {
    int value = 0;
    if (key == nullptr || port_mods_setting(mod->id.c_str(), key, &value) == 0) {
        log_line(mod, "it has no setting \"%s\"", key != nullptr ? key : "");
    }
    return value;
}

void set_setting(ZtMod *mod, const char *key, int value) {
    if (key == nullptr || port_mods_set_setting(mod->id.c_str(), key, value) == 0) {
        log_line(mod, "it has no setting \"%s\"", key != nullptr ? key : "");
    }
}

int key(ZtMod *mod, const char *name) {
    for (int i = 0; name != nullptr && i < port_mods_key_count(); i++) {
        const PortModKey one = port_mods_key(i);
        if (mod->id == one.mod && std::string_view(name) == one.key) {
            return i;
        }
    }
    return -1;
}

int action_of(int key) { return key >= 0 && key < port_mods_key_count() ? port_mods_key(key).action : -1; }
int key_held(int key) { return port_controls_action_held(action_of(key)); }
const char *key_bound(int key) { return port_controls_first_bound(action_of(key)); }

const char *data_folder(ZtMod *mod) {
    if (mod->data.empty()) {
        std::array<char, 1100> path{};
        port_data_folder(path.data(), path.size(), "mod-data", 1); // (it makes one folder at a time)
        port_data_folder(path.data(), path.size(), ("mod-data/" + mod->id).c_str(), 1);
        std::error_code failed;
        if (fs::is_directory(path.data(), failed)) {
            mod->data = path.data();
        }
    }
    return mod->data.c_str();
}

constexpr ZtApi kApi = {sizeof(ZtApi), ZT_API_MAJOR, ZT_API_MINOR, log_line, mod_id, mod_folder, mod_used, on, ask, kept, keep, symbol, hook,
                        setting, set_setting, key, key_held, key_bound, data_folder, port_update_version};

// ---- Loading ------------------------------------------------------------------------------------------------------

std::string text_of(const fs::path &path) {
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

#ifdef _WIN32
ZtModInit open_plugin(const fs::path &path, std::string &problem) {
    // (its own folder is searched for the libraries it needs)
    HMODULE library = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (library == nullptr) {
        problem = "Windows error " + std::to_string(GetLastError());
        return nullptr;
    }
    auto init = reinterpret_cast<ZtModInit>(reinterpret_cast<void *>(GetProcAddress(library, ZT_MOD_INIT_NAME)));
#else
ZtModInit open_plugin(const fs::path &path, std::string &problem) {
    void *library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) {
        const char *why = dlerror();
        problem = why != nullptr ? why : "it cannot be opened";
        return nullptr;
    }
    auto init = reinterpret_cast<ZtModInit>(dlsym(library, ZT_MOD_INIT_NAME));
#endif
    if (init == nullptr) {
        problem = std::string("it has no ") + ZT_MOD_INIT_NAME;
    }
    return init;
}

void load(const port::mods::Mod &mod) {
    const auto wanted = mod.plugins.find(kSystem);
    if (wanted == mod.plugins.end()) {
        port_log("[mods] %s: its plugin is not made for %s: the rest of the mod is used\n", mod.id.c_str(), kSystem);
        return;
    }
    std::string problem = port::mods::is_path_within(wanted->second) ? "" : "it is not a file of the mod's";
    std::error_code error;
    const fs::path path = fs::absolute(mod.folder / fs::path(std::u8string(wanted->second.begin(), wanted->second.end())), error);
    const ZtModInit init = problem.empty() ? open_plugin(path, problem) : nullptr;
    if (init == nullptr) {
        port_log("[mods] %s: %s could not be loaded: %s\n", mod.id.c_str(), wanted->second.c_str(), problem.c_str());
        return;
    }
    Plugins &state = plugins();
    ZtMod &made = state.loaded.emplace_back(ZtMod{mod.id, text_of(fs::absolute(mod.folder, error)), "", "", {}});
    state.may_hook = true;
    const int answer = init(&kApi, &made);
    state.may_hook = false;
    if (answer != ZT_API_MAJOR) {
        made.handlers.clear(); // (what it hooked stays hooked)
        port_log("[mods] %s: its plugin stepped aside (%d; this is API %d)\n", mod.id.c_str(), answer, ZT_API_MAJOR);
        return;
    }
    port_log("[mods] %s: its plugin runs\n", mod.id.c_str());
}

// ---- What happens -------------------------------------------------------------------------------------------------

struct Call {
    ZtEvent event;
    std::vector<std::int64_t> args;
    int changed; // which of args the answer is of, -1 none
    std::int64_t now;
};

void run_event(void *given) {
    auto &call = *static_cast<Call *>(given);
    Plugins &state = plugins();
    state.in_event = true;
    for (ZtMod &mod : state.loaded) {
        if (call.event == ZT_EVENT_KEY_PRESSED && mod.id != port_mods_key(static_cast<int>(call.args[0])).mod) {
            continue; // (another mod's)
        }
        for (std::size_t i = 0; i < mod.handlers.size(); i++) { // (a handler may ask for more events)
            const Handler handler = mod.handlers[i];
            if (handler.event != call.event) {
                continue;
            }
            call.now = handler.call(&mod, call.event, call.args.data(), static_cast<int>(call.args.size()), call.now, handler.user);
            if (call.changed >= 0) {
                call.args[static_cast<std::size_t>(call.changed)] = call.now;
            }
        }
    }
    state.in_event = false;
}

static_assert(static_cast<int>(ZT_EVENT_KEY_PRESSED) == PORT_SCRIPTS_KEY_PRESSED &&
              static_cast<int>(ZT_EVENT_PAGE_ANSWERED) == PORT_SCRIPTS_PAGE_ANSWERED &&
              static_cast<int>(ZT_EVENT_CREATURE_USED) == PORT_SCRIPTS_CREATURE_USED && PORT_SCRIPTS_CREATURE_USED + 1 == PORT_SCRIPTS_EVENTS &&
              static_cast<int>(ZT_EVENT_PLAYER_HURT) == PORT_SCRIPTS_PLAYER_HURT && static_cast<int>(ZT_EVENT_MAGIC_CAST) == PORT_SCRIPTS_MAGIC_CAST &&
              static_cast<int>(ZT_EVENT_CREATURE_HURT) == PORT_SCRIPTS_CREATURE_HURT);

// A mod's text in a save, beside what its scripts keep under its name alone (no folder's name has a colon on every system)
std::string key_of(const ZtMod &mod) { return mod.id + ":plugin"; }

} // namespace

extern "C" int port_scripts_changed_argument(PortScriptsEvent event) {
    switch (event) {
    case PORT_SCRIPTS_PLAYER_HURT:
        return 0;
    case PORT_SCRIPTS_ITEM_USED:
    case PORT_SCRIPTS_CREATURE_HURT:
    case PORT_SCRIPTS_MAGIC_CAST:
    case PORT_SCRIPTS_CREATURE_USED:
        return 1;
    default:
        return -1;
    }
}

extern "C" void port_plugins_start(void) {
    for (const port::mods::Mod &mod : port::mods::used_mods()) {
        if (!mod.plugins.empty()) {
            load(mod);
        }
    }
}

extern "C" void port_plugins_stop(void) {
    if (port_plugins_any() == 0 || plugins().in_event) { // (the program ends within a plugin's call)
        return;
    }
    Call call{ZT_EVENT_CLOSING, {}, -1, 0};
    run_event(&call);
}

extern "C" int port_plugins_any(void) { return plugins().loaded.empty() ? 0 : 1; }

extern "C" PortScriptsInt port_plugins_event(PortScriptsEvent event, const PortScriptsInt *args, int count, PortScriptsInt now) {
    if (port_plugins_any() == 0 || plugins().in_event) {
        return now;
    }
    Call call{static_cast<ZtEvent>(event), {args, args + count}, port_scripts_changed_argument(event), now};
    port_fiber_call_host(run_event, &call); // (no frames of theirs on the game's own stack, which save states hold)
    return call.now;
}

std::string port::plugins::with_kept(const std::string &all) {
    if (port_plugins_any() == 0) {
        return all;
    }
    Json json(cJSON_Parse(all.c_str()), cJSON_Delete);
    if (!cJSON_IsObject(json.get())) {
        json.reset(cJSON_CreateObject());
    }
    for (const ZtMod &mod : ::plugins().loaded) {
        cJSON_DeleteItemFromObjectCaseSensitive(json.get(), key_of(mod).c_str());
        if (!mod.kept.empty()) {
            cJSON_AddStringToObject(json.get(), key_of(mod).c_str(), mod.kept.c_str());
        }
    }
    const std::unique_ptr<char, void (*)(void *)> text(cJSON_PrintUnformatted(json.get()), cJSON_free);
    return text && cJSON_GetArraySize(json.get()) > 0 ? text.get() : "";
}

void port::plugins::take_kept(const std::string &all) {
    const Json json(cJSON_Parse(all.c_str()), cJSON_Delete);
    for (ZtMod &mod : ::plugins().loaded) {
        const cJSON *text = cJSON_GetObjectItemCaseSensitive(json.get(), key_of(mod).c_str());
        mod.kept = cJSON_IsString(text) ? text->valuestring : "";
    }
}
