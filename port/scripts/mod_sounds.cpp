#include "mod_sounds.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <port/host.h>
#include <port/mod_title.h>

#include <audio.h>
#include <spu.h>

#include <file_sounds.hpp>

#include "../mods/used_mods.hpp"

namespace port::scripts {
namespace {

namespace fs = std::filesystem;
using Args = std::span<const PortScriptsValue>;

std::string last_problem; // what a function says stays good until the next call

std::optional<verdot::FileSounds> made; // from the first one asked for on

verdot::FileSounds &sounds() {
    if (!made) {
        made.emplace(SPU_RATE);
        audio_set_file_mixer([](audio_s16 *samples, int frames, float sounds_volume, float music_volume) {
            made->mix({samples, static_cast<std::size_t>(frames) * 2}, sounds_volume, music_volume);
        });
    }
    return *made;
}

const char *problem_with(std::string_view file, std::string_view problem) {
    last_problem = "\"" + std::string(file) + "\": " + std::string(problem);
    return last_problem.c_str();
}

// "my-mod/sounds/bell.ogg", of a mod that is on; nothing when there is no such file
std::optional<std::vector<std::byte>> bytes_of(std::string_view file) {
    const std::size_t cut = file.find('/');
    if (cut == std::string_view::npos || !port::mods::is_path_within(file.substr(cut + 1))) {
        return std::nullopt;
    }
    const auto &mods = port::mods::used_mods();
    const auto mod = std::ranges::find(mods, file.substr(0, cut), &port::mods::Mod::id);
    if (mod == mods.end()) {
        return std::nullopt;
    }
    const std::string path(file.substr(cut + 1));
    const auto read = port::mods::read_file(mod->folder / fs::path(std::u8string(path.begin(), path.end())), verdot::kMostSoundBytes);
    if (!read) {
        return std::nullopt;
    }
    const auto bytes = std::as_bytes(std::span(*read));
    return std::vector<std::byte>(bytes.begin(), bytes.end());
}

std::optional<float> number(Args args, std::size_t at) {
    if (at >= args.size() || (args[at].type != PORT_SCRIPTS_INT && args[at].type != PORT_SCRIPTS_FLOAT)) {
        return std::nullopt;
    }
    const float value = args[at].type == PORT_SCRIPTS_INT ? static_cast<float>(args[at].number) : static_cast<float>(args[at].real);
    return value >= 0.0F ? std::optional(value) : std::nullopt; // (also not for what is no number)
}

// A sound's number; 0, which none has, for anything else
int sound(Args args) {
    const bool good = !args.empty() && args[0].type == PORT_SCRIPTS_INT && args[0].number > 0 && args[0].number <= INT32_MAX;
    return good ? static_cast<int>(args[0].number) : 0;
}

void answer(PortScriptsValue *result, bool yes) {
    result->type = PORT_SCRIPTS_BOOL;
    result->number = yes ? 1 : 0;
}

// (file, loudness) -> the sound's number
const char *play_file(const PortScriptsValue *given, int count, PortScriptsValue *result) {
    const Args args(given, static_cast<std::size_t>(count));
    const std::optional<float> loudness = number(args, 1);
    if (args.empty() || args[0].type != PORT_SCRIPTS_TEXT || !loudness) {
        return "it takes a file of a mod's and a loudness, 0 or more";
    }
    std::optional<std::vector<std::byte>> file = bytes_of(args[0].text);
    if (!file) {
        return problem_with(args[0].text, "there is no such file of a mod that is on, or it is too large");
    }
    std::string problem;
    const int playing = sounds().play(std::move(*file), {*loudness, *loudness}, problem);
    if (playing == 0) {
        return problem_with(args[0].text, problem);
    }
    result->type = PORT_SCRIPTS_INT;
    result->number = playing;
    return nullptr;
}

// (sound, loudness)
const char *set_file_loudness(const PortScriptsValue *given, int count, PortScriptsValue *result) {
    (void)result;
    const Args args(given, static_cast<std::size_t>(count));
    const std::optional<float> loudness = number(args, 1);
    if (!loudness) {
        return "it takes a sound and a loudness, 0 or more";
    }
    sounds().set_loudness(sound(args), {*loudness, *loudness});
    return nullptr;
}

// (sound, its place, how far it is heard, loudness, the listener's place, their heading)
const char *place_file(const PortScriptsValue *given, int count, PortScriptsValue *result) {
    (void)result;
    const Args args(given, static_cast<std::size_t>(count));
    const std::optional<float> reach = number(args, 2), loudness = number(args, 3);
    if (args.size() != 6 || args[1].type != PORT_SCRIPTS_VECTOR || !reach || !loudness || args[4].type != PORT_SCRIPTS_VECTOR ||
        args[5].type != PORT_SCRIPTS_FLOAT) {
        return "it takes a sound, a place, a reach, a loudness, and the listener's place and heading";
    }
    const auto place = [](const PortScriptsValue &value) { return verdot::Place{value.vector[0], value.vector[1], value.vector[2]}; };
    sounds().set_loudness(sound(args), verdot::heard_from(place(args[1]), {place(args[4]), static_cast<float>(args[5].real)}, *reach, *loudness));
    return nullptr;
}

const char *stop_file(const PortScriptsValue *given, int count, PortScriptsValue *result) {
    (void)result;
    sounds().stop(sound({given, static_cast<std::size_t>(count)}));
    return nullptr;
}

const char *is_file_heard(const PortScriptsValue *given, int count, PortScriptsValue *result) {
    answer(result, sounds().is_heard(sound({given, static_cast<std::size_t>(count)})));
    return nullptr;
}

// (file, loudness, seconds to fade in) -> whether it plays
const char *play_music_file(const PortScriptsValue *given, int count, PortScriptsValue *result) {
    const Args args(given, static_cast<std::size_t>(count));
    const std::optional<float> loudness = number(args, 1), fade_s = number(args, 2);
    answer(result, false);
    if (args.empty() || args[0].type != PORT_SCRIPTS_TEXT || !loudness || !fade_s) {
        return "it takes a file of a mod's, a loudness and the seconds to fade, 0 or more";
    }
    std::optional<std::vector<std::byte>> file = bytes_of(args[0].text);
    if (!file) {
        return problem_with(args[0].text, "there is no such file of a mod that is on, or it is too large");
    }
    std::string problem;
    if (!sounds().play_music(std::move(*file), *loudness, *fade_s, problem)) {
        return problem_with(args[0].text, problem);
    }
    answer(result, true);
    return nullptr;
}

const char *stop_music(const PortScriptsValue *given, int count, PortScriptsValue *result) {
    (void)result;
    const std::optional<float> fade_s = number({given, static_cast<std::size_t>(count)}, 0);
    if (!fade_s) {
        return "it takes the seconds to fade, 0 or more";
    }
    sounds().stop_music(*fade_s);
    return nullptr;
}

} // namespace

const PortScriptsEntry kSoundFunctions[] = {
    {"play_file", play_file}, {"set_file_loudness", set_file_loudness}, {"place_file", place_file}, {"stop_file", stop_file},
    {"is_file_heard", is_file_heard}, {"play_music_file", play_music_file}, {"stop_music", stop_music}, {nullptr, nullptr},
};

void stop_mod_sounds() {
    if (made) {
        made->stop_all();
    }
}

} // namespace port::scripts

extern "C" void port_mod_title_music_begin(void) {
    constexpr float kFadeS = 0.5F;
    const PortModTitle *title = port_mod_title();
    if (title->music == nullptr) {
        return;
    }
    auto file = port::scripts::bytes_of(title->music);
    std::string problem = "there is no such file";
    if (!file || !port::scripts::sounds().play_music(std::move(*file), title->loudness, kFadeS, problem)) {
        port_log("[mods] title.json: %s: %s\n", title->music, problem.c_str());
    }
}

extern "C" void port_mod_title_music_end(void) {
    constexpr float kFadeS = 1.0F;
    if (port_mod_title()->music != nullptr) {
        port::scripts::sounds().stop_music(kFadeS);
    }
}
