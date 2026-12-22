/* The mods' native code (port/plugins/plugins.cpp, docs/MODS.md "Native code"): the plugins of the mods that are used, told
 * what happens before the scripts are. What a plugin sees is modding/include/zeptar_mod.h. The game's thread. */
#ifndef PORT_PLUGINS_H
#define PORT_PLUGINS_H

#include <port/scripts.h>

#ifdef __cplusplus
extern "C" {
#endif

/* After port_mods_open, before the game runs */
void port_plugins_start(void);
/* At exit */
void port_plugins_stop(void);
int port_plugins_any(void);

/* As port_scripts_event. `now`: what the event's answer changes; returns what the plugins make of it */
PortScriptsInt port_plugins_event(PortScriptsEvent event, const PortScriptsInt *args, int count, PortScriptsInt now);

#ifdef __cplusplus
}

#include <string>

namespace port::plugins {

// What the mods keep in a save is one JSON object (port_scripts_save). The plugins' texts put in it, and taken from it.
std::string with_kept(const std::string &all);
void take_kept(const std::string &all);

} // namespace port::plugins
#endif

#endif
