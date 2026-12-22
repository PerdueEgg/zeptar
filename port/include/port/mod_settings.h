/* What the player sets of the mods that are used (port/mods/mods.cpp, docs/MODS.md "Settings and keys"): their settings, kept
 * in <data>/mods.json, and their keys, which are actions of port/controls.h kept in settings.ini. After port_mods_open. The
 * game's thread. Safe to include from game-side code: no host headers, no `long`. */
#ifndef PORT_MOD_SETTINGS_H
#define PORT_MOD_SETTINGS_H

#ifdef __cplusplus
extern "C" {
#endif

/* ---- By name, for the mods' own code: `mod` is its folder's name ---- */
/* 1 and its value (a toggle's 0 or 1, a choice's place, a number); 0 when the mod has no such setting */
int port_mods_setting(const char *mod, const char *key, int *value);
/* The nearest value it can have, from now on and kept. 0 when the mod has no such setting */
int port_mods_set_setting(const char *mod, const char *key, int value);

typedef struct {
    const char *mod, *key;
    int action; /* port/controls.h's */
} PortModKey;
/* Every key of the mods', numbered from 0 */
int port_mods_key_count(void);
PortModKey port_mods_key(int number);
/* The key's action, -1 when the mod has no such key */
int port_mods_key_action(const char *mod, const char *key);

/* ---- For the Mods page: by the mod's number (port_mods_get) and the setting's ---- */
typedef enum { PORT_MOD_TOGGLE, PORT_MOD_CHOICE, PORT_MOD_NUMBER } PortModSettingKind;
typedef struct {
    const char *key, *label, *help;
    PortModSettingKind kind;
    int least, most, step, value;
} PortModSetting;
/* 0 for a mod that is not used */
int port_mods_setting_count(int mod);
PortModSetting port_mods_setting_get(int mod, int setting);
const char *port_mods_setting_choice(int mod, int setting, int choice);

#ifdef __cplusplus
}
#endif

#endif
