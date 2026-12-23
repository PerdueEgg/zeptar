// Mods' scripts, the program's side (port/include/port/scripts.h): the used mods' project made and Godot started with it,
// events passed on, the game's functions found by name, and what the scripts keep in each save.
#include <port/scripts.h>

#include <port/cinematic.h>
#include <port/host.h>
#include <port/mod_pages.h>
#include <port/mod_settings.h>
#include <port/plugins.h>
#include <port/savestate.h>
#include <port/screen_pictures.h>
#include <port/screen_texts.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "../mods/kept_items.hpp"
#include "../mods/kept_things.hpp"
#include "../mods/new_areas.hpp"
#include "../mods/used_mods.hpp"
#include "../platform/data_dir.h"
#include "../platform/mods_part.h"
#include "godot_runtime.hpp"
#include "mod_sounds.hpp"
#include "own_folder.hpp"
#include "scripts_project.hpp"

namespace {

namespace fs = std::filesystem;
using namespace port::scripts;

constexpr int kWatchFrames = 60;
#ifdef _WIN32
constexpr const char *kLibrary = "libverdot.dll";
#else
constexpr const char *kLibrary = "libverdot.so";
#endif

using FileTimes = std::map<fs::path, fs::file_time_type>;

struct Running {
    std::unique_ptr<GodotRuntime> godot; // null: no scripts
    std::optional<OwnFolder> project;
    std::vector<ModFolder> mods; // those whose scripts run
    bool watch = false;          // --watch-scripts
    int watch_frames = 0;
    FileTimes seen;              // when each of their scripts was written
    std::string kept;            // what the save loaded had: for the scripts at the next frame of play
    bool fresh = true;           // port_scripts_take_game's
};

Running &running() {
    static Running state;
    return state;
}

fs::path program_folder() {
#ifdef _WIN32
    std::array<wchar_t, 4096> path{};
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    return size == 0 || size == path.size() ? fs::path() : fs::path(path.data()).parent_path();
#else
    std::error_code error;
    return fs::read_symlink("/proc/self/exe", error).parent_path();
#endif
}

fs::path data_folder() {
    std::array<char, 1100> path{};
    port_data_folder(path.data(), path.size(), nullptr, 1);
    return {path.data()};
}

std::string text_of(const fs::path &path) {
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

// ---- The game's functions -----------------------------------------------------------------------------------------

const char *log_line(std::span<const PortScriptsValue> args) {
    if (args.size() != 1 || args[0].type != PORT_SCRIPTS_TEXT) {
        return "it takes a text";
    }
    port_log("[scripts] %s\n", args[0].text);
    return nullptr;
}

const char *ask(const std::string &name, std::span<const PortScriptsValue> args, PortScriptsValue &result) {
    if (name == "log") {
        return log_line(args);
    }
    if (name == "resume") { // (after a script's error: the next has its whole time)
        running().godot->more_time();
        return nullptr;
    }
    const PortScriptsFunction function = port_scripts_function(name.c_str());
    return function != nullptr ? function(args.data(), static_cast<int>(args.size()), &result) : "the game has no such function";
}

// ---- Start --------------------------------------------------------------------------------------------------------

std::string resource(const std::string &mod, const std::string &script) { return "res://mods/" + mod + "/" + script; }

bool runs(const std::string &mod) {
    return std::ranges::any_of(running().mods, [&mod](const ModFolder &folder) { return folder.id == mod; });
}

void give_scripts(GodotRuntime &godot) {
    for (const port::mods::Mod &mod : port::mods::used_mods()) {
        if (!runs(mod.id)) {
            continue;
        }
        const bool good = mod.script.empty() || port::mods::is_script_path(mod.script);
        if (!good) {
            port_log("[scripts] %s: \"%s\" is not a script of the mod's\n", mod.id.c_str(), mod.script.c_str());
        }
        const std::string path = good && !mod.script.empty() ? resource(mod.id, mod.script) : "";
        godot.call("add_mod", {text_value(mod.id.c_str()), text_value(path.c_str())});
    }
    for (int i = 0; i < port_mods_key_count(); i++) {
        const PortModKey key = port_mods_key(i);
        godot.call("add_key", {int_value(i), text_value(key.mod), text_value(key.key)});
    }
    for (const port::mods::ScriptedRecord &record : port::mods::scripted_records()) {
        if (runs(record.mod)) {
            const std::string path = resource(record.mod, record.script);
            godot.call("add_behaviour", {text_value(record.list.c_str()), int_value(record.area), int_value(record.number),
                                         text_value(record.mod.c_str()), text_value(path.c_str())});
        }
    }
}

FileTimes script_times() {
    FileTimes times;
    for (const ModFolder &mod : running().mods) {
        std::error_code error;
        for (fs::recursive_directory_iterator it(mod.folder, error), end; !error && it != end; it.increment(error)) {
            std::error_code file_error;
            const auto time = it->last_write_time(file_error);
            if (is_watched(it->path()) && !file_error) {
                times.emplace(it->path(), time);
            }
        }
    }
    return times;
}

void reload_changed() {
    Running &state = running();
    FileTimes now = script_times();
    if (now == state.seen || !state.project) {
        return;
    }
    for (const ModFolder &mod : state.mods) {
        for (const auto &[path, time] : now) {
            const fs::path within = path.lexically_relative(mod.folder);
            if (within.empty() || within.begin()->string() == "..") {
                continue;
            }
            std::error_code error;
            const fs::path to = state.project->path() / "mods" / mod.id / within;
            fs::create_directories(to.parent_path(), error);
            fs::copy_file(path, to, fs::copy_options::overwrite_existing, error);
            if (error) {
                port_log("[scripts] %s cannot be copied: %s\n", text_of(path).c_str(), error.message().c_str());
            }
        }
    }
    state.seen = std::move(now);
    port_log("[scripts] the scripts changed: loaded again\n");
    state.godot->call("reload", {});
}

// ---- What happens -------------------------------------------------------------------------------------------------

struct Call {
    PortScriptsEvent event;
    std::span<const PortScriptsInt> args;
    PortScriptsInt answer;
};

void run_event(void *given) {
    auto &call = *static_cast<Call *>(given);
    Running &state = running();
    if (call.event == PORT_SCRIPTS_FRAME) {
        state.godot->iterate();
        if (state.watch && ++state.watch_frames >= kWatchFrames) {
            state.watch_frames = 0;
            reload_changed();
        }
    }
    std::vector<PortScriptsValue> values = {int_value(call.event)};
    std::ranges::transform(call.args, std::back_inserter(values), int_value);
    const PortScriptsValue answer = state.godot->call("event", values).value;
    if (answer.type == PORT_SCRIPTS_INT) {
        call.answer = answer.number;
    }
}

} // namespace

extern "C" int port_scripts_parse_option(int argc, char **argv, int *i) {
    (void)argc;
    if (std::strcmp(argv[*i], "--watch-scripts") != 0) {
        return 0;
    }
    running().watch = true;
    return 1;
}

extern "C" PortScriptsFunction port_scripts_function(const char *name) {
    for (const PortScriptsEntry *table : {st_scripts_functions, kSoundFunctions}) {
        for (const PortScriptsEntry *entry = table; entry->name != nullptr; entry++) {
            if (std::strcmp(name, entry->name) == 0) {
                return entry->call;
            }
        }
    }
    return nullptr;
}

extern "C" void port_scripts_start(void) {
    Running &state = running();
    std::vector<ModFolder> folders;
    for (const port::mods::Mod &mod : port::mods::used_mods()) {
        if (mod.has_scripts || mod.has_story) {
            folders.push_back({mod.id, mod.folder});
        }
    }
    if (folders.empty()) {
        return;
    }
    const fs::path program = program_folder();
    const fs::path library = program / kLibrary;
    std::error_code error;
    if (!fs::exists(library, error)) {
        port_log("[scripts] the mods' scripts are off: %s is missing\n", text_of(library).c_str());
        return;
    }
    const fs::path scripts = data_folder() / "scripts";
    state.project = OwnFolder::take(scripts);
    if (!state.project) {
        port_log("[scripts] the mods' scripts are off: %s cannot be written to\n", text_of(scripts).c_str());
        return;
    }
    const ScriptsProject project = make_scripts_project(state.project->path(), program / "verdot", folders);
    for (const std::string &problem : project.problems) {
        port_log("[scripts] %s\n", problem.c_str());
    }
    std::ranges::copy_if(folders, std::back_inserter(state.mods), [&project](const ModFolder &mod) {
        return std::ranges::find(project.mods, mod.id) != project.mods.end();
    });
    if (state.mods.empty()) {
        return;
    }
    std::string problem;
    state.godot = GodotRuntime::start({library, state.project->path(), "res://addons/verdot/zeptar/api/scripts_main.gd", ask}, problem);
    if (!state.godot) {
        port_log("[scripts] the mods' scripts are off: %s\n", problem.c_str());
        return;
    }
    state.seen = script_times();
    give_scripts(*state.godot);
    state.godot->call("start", {});
    port_log("[scripts] %zu mods' scripts run\n", state.mods.size());
}

extern "C" void port_scripts_stop(void) {
    Running &state = running();
    if (!state.godot) {
        return;
    }
    if (state.godot->in_call()) { // (the program ends within a script's call, on Godot's own thread: it cannot be stopped)
        [[maybe_unused]] const GodotRuntime *left = state.godot.release();
        return;
    }
    state.godot->call("stop", {});
    state.godot.reset();
}

extern "C" PortScriptsInt port_scripts_event(PortScriptsEvent event, const PortScriptsInt *args, int count, PortScriptsInt otherwise) {
    const Running &state = running();
    if (state.godot && state.godot->in_call()) {
        return otherwise;
    }
    std::vector<PortScriptsInt> now(args, args + count);
    otherwise = port_plugins_event(event, args, count, otherwise); // (first: the scripts see what they made of it)
    if (!state.godot) {
        return otherwise;
    }
    if (const int changed = port_scripts_changed_argument(event); changed >= 0) {
        now[static_cast<std::size_t>(changed)] = otherwise;
    }
    Call call{event, now, otherwise};
    port_fiber_call_host(run_event, &call); // (none of Godot's or the C library's frames on the game's own stack)
    return call.answer;
}

extern "C" char *port_scripts_save(void) {
    const Running &state = running();
    // (until the scripts are given what the save loaded had, that is what there is)
    const std::string of_scripts = state.godot && !state.fresh ? state.godot->call("save_json", {}).text : state.kept;
    const std::string of_mods = state.fresh ? of_scripts : port::plugins::with_kept(of_scripts);
    const std::string text = port::mods::with_areas(port::mods::with_things(port::mods::with_items(of_mods)));
    if (text.empty()) {
        return nullptr;
    }
    auto *out = static_cast<char *>(std::malloc(text.size() + 1)); // (C code frees it)
    if (out != nullptr) {
        std::memcpy(out, text.c_str(), text.size() + 1);
    }
    return out;
}

extern "C" void port_scripts_game_loaded(const char *save_path) {
    const std::unique_ptr<char, void (*)(void *)> text(save_path != nullptr ? mods_part_read(save_path) : nullptr, std::free);
    running().fresh = true;
    port_mod_pages_clear();
    port_screen_texts_clear();
    port_screen_pictures_clear();
    stop_mod_sounds();
    port_cinematic_film_end();
    running().kept = text ? text.get() : "";
    port::mods::take_items(running().kept);
    port::mods::take_things(running().kept);
    port::mods::take_areas(running().kept);
}

extern "C" int port_scripts_any(void) {
    return running().godot || port_plugins_any() != 0 ? 1 : 0;
}

extern "C" int port_scripts_take_game(void) {
    Running &state = running();
    if (port_scripts_any() == 0 || !std::exchange(state.fresh, false)) {
        return 0;
    }
    port::plugins::take_kept(state.kept);
    if (!state.godot) {
        return 1;
    }
    port_fiber_call_host([](void *) { running().godot->call("load_json", {text_value(running().kept.c_str())}); }, nullptr);
    return 1;
}
