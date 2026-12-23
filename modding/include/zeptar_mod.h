/* zeptar_mod.h: what the plugin of a Zeptar mod builds against (API 1). docs/MODS.md "Native code".
 *
 * A mod names its plugin for each system in its mod.json:
 *
 *   {"game": "zeptar", "name": "...", "plugin": {"linux-x64": "bin/linux-x64/hello.so", "windows-x64": "bin/windows-x64/hello.dll"}}
 *
 * Zeptar loads it at the start when the player has turned the mod on, and calls its one export:
 *
 *   ZT_EXPORT int zt_mod_init(const ZtApi *api, ZtMod *mod);
 *
 * which keeps both, asks for the events and hooks it wants, and returns ZT_API_MAJOR (0: it steps aside). It is never
 * unloaded. All of it runs on the game's thread, while the game waits.
 *
 * API 1 keeps its meaning: later versions only add to the end of ZtApi (api->size says how much there is). The game's own
 * functions and variables are the decompilation's, and may change with any release. */
#ifndef ZEPTAR_MOD_H
#define ZEPTAR_MOD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZT_API_MAJOR 1
#define ZT_API_MINOR 2

#ifdef _WIN32
#define ZT_EXPORT __declspec(dllexport)
#else
#define ZT_EXPORT __attribute__((visibility("default")))
#endif

typedef struct ZtMod ZtMod; /* this mod, as Zeptar knows it */

/* What happens, as the scripts are told it. A creature is a handle, which `ask` takes; an object is its area * 4096 + its
 * place in the area's list. "-> it" is what the handler's answer changes. */
typedef enum {
    ZT_EVENT_FRAME,             /* a frame of play: (sixtieths of a second since the last) */
    ZT_EVENT_LOADED,            /* a save was loaded or a new game begun: () and `kept` is that game's */
    ZT_EVENT_AREA_ENTERED,      /* (area) */
    ZT_EVENT_ITEM_USED,         /* (item, 1: used up / 2: not -> it) */
    ZT_EVENT_ITEM_PICKED_UP,    /* (item) */
    ZT_EVENT_PLAYER_HURT,       /* (hit points about to be lost -> it) */
    ZT_EVENT_CREATURE_HURT,     /* (creature, hit points about to be lost -> it, the magic it is by or -1) */
    ZT_EVENT_CREATURE_KILLED,   /* (creature) */
    ZT_EVENT_CREATURE_SPAWNED,  /* (creature, its place in the area's list, its type there) */
    ZT_EVENT_CREATURE_GONE,     /* (creature) */
    ZT_EVENT_CREATURE_CHOOSING, /* (creature) it is free to begin an action: ask creature_act for its choice */
    ZT_EVENT_MAGIC_CAST,        /* (magic, magic points about to be taken -> it) */
    ZT_EVENT_OBJECT_USED,       /* (object) */
    ZT_EVENT_KEY_PRESSED,       /* (key) one of this mod's, in play: `key` gives its number (minor 1) */
    ZT_EVENT_PAGE_ANSWERED,     /* (page, the choice's place or -1: closed) any mod's: compare it with what `ask` gave for
                                   "ask_page" (title, words, choices one a line) (minor 1) */
    ZT_EVENT_CREATURE_USED,     /* (creature, 1: the game's own talk follows / 0: not -> it) the player faces it and uses it (minor 2) */
    ZT_EVENT_CLOSING = 1000     /* Zeptar ends: () the game is not to be asked anything */
} ZtEvent;

/* `now`: what the event changes, as the mods before this one left it. Its answer is what it is then; return `now` to change
 * nothing. Not called for what a handler itself makes the game do. */
typedef int64_t (*ZtHandler)(ZtMod *mod, ZtEvent event, const int64_t *args, int count, int64_t now, void *user);

typedef enum { ZT_NIL, ZT_BOOL, ZT_INT, ZT_FLOAT, ZT_TEXT, ZT_VECTOR } ZtType;
typedef struct {
    ZtType type;
    int64_t number;   /* ZT_BOOL, ZT_INT */
    double real;      /* ZT_FLOAT */
    const char *text; /* ZT_TEXT, UTF-8; a result's is good until the next `ask` */
    float vector[3];  /* ZT_VECTOR: metres, y up */
} ZtValue;

typedef struct ZtApi {
    uint32_t size; /* of ZtApi, as this Zeptar has it */
    uint16_t major, minor;

    void (*log)(ZtMod *mod, const char *format, ...); /* a line of the log, "[<mod>] ..." */
    const char *(*mod_id)(ZtMod *mod);                /* its folder's name */
    const char *(*mod_folder)(ZtMod *mod);            /* its folder, to read its files from */
    int (*mod_used)(const char *mod_id);              /* 1 when that mod is on and was applied */

    /* Up to 64 for a mod; several may be of one event */
    void (*on)(ZtMod *mod, ZtEvent event, ZtHandler handler, void *user);

    /* What the scripts' classes ask the game (verdot/addons/verdot/zeptar/api: GameLink.ask("give", [item, count])), by the
     * same names. `result` may be NULL. NULL when done, else what is wrong. Only once play has begun. */
    const char *(*ask)(ZtMod *mod, const char *name, const ZtValue *args, int count, ZtValue *result);

    /* A text kept in the player's save, for this mod. `kept` is "" when a save has none; good until the next keep or load. */
    const char *(*kept)(ZtMod *mod);
    void (*keep)(ZtMod *mod, const char *text);

    /* A function or variable of the game by its name in the decompilation ("viewer", "player_cast_magic"; an area's own code:
     * "fdat_172_map_hook_loaded"), NULL none */
    void *(*symbol)(const char *name);
    /* Every call of the game function `name` goes to `replacement`, of the same signature. *original gets what to call for the
     * function as it was: the game's, or the replacement of a mod before this one. Only within zt_mod_init. 1 when done; else
     * 0, and the log says why. */
    int (*hook)(ZtMod *mod, const char *name, void *replacement, void **original);

    /* ---- Minor 1: what the player sets of this mod (its mod.json's "settings" and "keys") ---- */
    /* A toggle's 0 or 1, a choice's place, a number; 0 when it has no such setting */
    int (*setting)(ZtMod *mod, const char *key);
    /* The nearest value it can have, kept at once in the player's file: not for every frame */
    void (*set_setting)(ZtMod *mod, const char *key, int value);
    /* The number of one of its keys, -1 none */
    int (*key)(ZtMod *mod, const char *key);
    int (*key_held)(int key);
    /* What it is bound to now, for a message: "B"; "" nothing */
    const char *(*key_bound)(int key);
    /* A folder of the player's for files this mod writes, made: what it keeps from one save to all others, or can make again.
     * What belongs to a game played goes in the save (`keep`). "" when it cannot be made */
    const char *(*data_folder)(ZtMod *mod);
    const char *(*zeptar_version)(void); /* "0.2.0"; "" for a developer's build */
} ZtApi;

#define ZT_MOD_INIT_NAME "zt_mod_init"
typedef int (*ZtModInit)(const ZtApi *api, ZtMod *mod);

#ifdef __cplusplus
}
#endif

#endif
