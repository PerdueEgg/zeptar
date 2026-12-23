// Sounds and music from the mods' own files, .ogg and .wav, as their scripts and stories ask for them (docs/MODS.md "Scripts").
// Mixed into the sound output with the player's volumes (port/audio/audio.h, audio_set_file_mixer). The game's or host's side, as scripts.h.
#pragma once

#include <port/scripts.h>

namespace port::scripts {

// What a script may ask, ending in {nullptr, nullptr}
extern const PortScriptsEntry kSoundFunctions[];

// Another game begins or is loaded: nothing of the one before goes on
void stop_mod_sounds();

} // namespace port::scripts
