/* An example of a Zeptar mod's plugin (docs/MODS.md "Native code"): events, asking the game, the save, a setting, a key, and a hook.
 *
 *   cc -shared -fPIC -I <zeptar>/modding/include hello.c -o ../bin/linux-x64/hello.so */
#include <stdio.h>
#include <stdlib.h>

#include "zeptar_mod.h"

static const ZtApi *zeptar;

static int kills;

/* The save has the count as a text */
static int64_t on_loaded(ZtMod *mod, ZtEvent event, const int64_t *args, int count, int64_t now, void *user) {
    (void)event, (void)args, (void)count, (void)user;
    kills = (int)strtol(zeptar->kept(mod), NULL, 10);
    zeptar->log(mod, "%d killed before", kills);
    return now;
}

static int64_t on_killed(ZtMod *mod, ZtEvent event, const int64_t *args, int count, int64_t now, void *user) {
    ZtValue name = {ZT_NIL, 0, 0, NULL, {0, 0, 0}}, creature = {ZT_INT, 0, 0, NULL, {0, 0, 0}};
    char text[16];

    (void)event, (void)count, (void)user;
    creature.number = args[0];
    if (zeptar->ask(mod, "creature_name", &creature, 1, &name) == NULL && name.type == ZT_TEXT) {
        zeptar->log(mod, "%s was killed", name.text);
    }
    snprintf(text, sizeof text, "%d", ++kills);
    zeptar->keep(mod, text);
    return now;
}

static int64_t on_creature_hurt(ZtMod *mod, ZtEvent event, const int64_t *args, int count, int64_t now, void *user) {
    (void)mod, (void)event, (void)args, (void)count, (void)user;
    return now > 0 ? 30000 : now;
}

static int64_t on_magic(ZtMod *mod, ZtEvent event, const int64_t *args, int count, int64_t now, void *user) {
    int64_t cost = now * zeptar->setting(mod, "cost") / 100;

    (void)event, (void)count, (void)user;
    zeptar->log(mod, "magic %d costs %d, not %d", (int)args[0], (int)cost, (int)now);
    return cost;
}

static int64_t on_key(ZtMod *mod, ZtEvent event, const int64_t *args, int count, int64_t now, void *user) {
    (void)event, (void)count, (void)user;
    if (args[0] == zeptar->key(mod, "count")) {
        zeptar->log(mod, "%d killed, says %s", kills, zeptar->key_bound((int)args[0]));
    }
    return now;
}

/* A hook: the function's own signature is in the decompilation's headers (decomp/include/game/player/player.h) */
static void (*cast_as_it_was)(unsigned char magic, unsigned char hand);
static ZtMod *this_mod;

static void cast_magic(unsigned char magic, unsigned char hand) {
    zeptar->log(this_mod, "the %s hand casts", hand != 0 ? "left" : "right");
    cast_as_it_was(magic, hand);
}

ZT_EXPORT int zt_mod_init(const ZtApi *api, ZtMod *mod) {
    void *original = NULL;

    if (api->minor < 1) {
        return 0; /* (settings and keys came with it) */
    }
    zeptar = api;
    api->log(mod, "Zeptar \"%s\", its own files in %s", api->zeptar_version(), api->data_folder(mod));
    this_mod = mod;
    api->on(mod, ZT_EVENT_LOADED, on_loaded, NULL);
    api->on(mod, ZT_EVENT_CREATURE_KILLED, on_killed, NULL);
    api->on(mod, ZT_EVENT_CREATURE_HURT, on_creature_hurt, NULL);
    api->on(mod, ZT_EVENT_MAGIC_CAST, on_magic, NULL);
    api->on(mod, ZT_EVENT_KEY_PRESSED, on_key, NULL);
    if (api->hook(mod, "player_cast_magic", (void *)cast_magic, &original)) {
        cast_as_it_was = (void (*)(unsigned char, unsigned char))original;
    }
    return ZT_API_MAJOR;
}
