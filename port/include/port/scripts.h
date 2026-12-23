/* Mods' scripts (port/scripts/, docs/MODS.md "Scripts"): GDScript, run by Godot's own engine built as a library
 * (libverdot, from third_party/verdot). It is loaded only when a mod that is on has scripts: without one nothing of Godot
 * is in the program, and every function here does nothing.
 *
 * Threads: call everything here from the game's or the host's side, one at a time. The scripts run on a thread of Godot's
 * own while the caller waits, so a script's call into the game finds it standing still. */
#ifndef PORT_SCRIPTS_H
#define PORT_SCRIPTS_H


#ifdef __cplusplus
extern "C" {
#endif

/* 64 bits, spelled without "long", which the game's sources are compiled with as int (CMakeLists.txt, -Dlong=int) */
typedef int PortScriptsInt __attribute__((__mode__(__DI__)));

/* ---- What happens, told to the scripts (game/st_scripts.c) ---- */
typedef enum {
    PORT_SCRIPTS_FRAME,            /* a frame of play: (vblanks since the last) */
    PORT_SCRIPTS_LOADED,           /* a save was loaded or a new game begun: () (port_scripts_take_game) */
    PORT_SCRIPTS_AREA_ENTERED,     /* (area) */
    PORT_SCRIPTS_ITEM_USED,        /* (item, 1: used up / 2: not) -> the same, as the scripts have it */
    PORT_SCRIPTS_ITEM_PICKED_UP,   /* (item) */
    PORT_SCRIPTS_PLAYER_HURT,      /* (hit points about to be lost) -> how many are */
    PORT_SCRIPTS_CREATURE_HURT,    /* (creature, hit points about to be lost, the magic it is by, -1: the weapon) -> how many are */
    PORT_SCRIPTS_CREATURE_KILLED,  /* (creature) */
    PORT_SCRIPTS_CREATURE_SPAWNED, /* (creature, its place in the area's list, its type there) */
    PORT_SCRIPTS_CREATURE_GONE,    /* (creature) dead and cleared away, or its area left */
    PORT_SCRIPTS_CREATURE_CHOOSING, /* (creature) it is free to begin an action: creature_act now is its choice */
    PORT_SCRIPTS_MAGIC_CAST,       /* (magic, magic points about to be taken) -> how many are */
    PORT_SCRIPTS_OBJECT_USED,      /* (object) the player examined it */
    PORT_SCRIPTS_KEY_PRESSED,      /* (key: port/mod_settings.h's number) in play; plugins hear of their own only */
    PORT_SCRIPTS_PAGE_ANSWERED,    /* (page: ask_page's number, the choice's place, -1: closed) */
    PORT_SCRIPTS_CREATURE_USED,    /* (creature, 1: the game's own talk follows, if it has one / 0: not) -> whether it does */
    PORT_SCRIPTS_BUTTON_PRESSED,   /* (button: PortMenuButton) of those a mod's menu holds the game for (port/mod_menu.h) */
    PORT_SCRIPTS_SHOT_FIRED,       /* (shot, its magic) one left the player's hand; game/st_shots.h */
    PORT_SCRIPTS_GEAR_CHANGED,     /* (slot, what is in it now, what was; -1 nothing) all that is on is told after LOADED; game/st_gear.h */
    PORT_SCRIPTS_EVENTS
} PortScriptsEvent;

/* A creature is a handle: its place in the game's table (0-63) + 64 times which life of that place. `kind`s, items, areas
 * and magic are the game's own numbers; an object is its area * 4096 + its place in the area's list. */
/* `otherwise`: the answer when no script runs, or one gives none. What a script's own call causes is not told. */
PortScriptsInt port_scripts_event(PortScriptsEvent event, const PortScriptsInt *args, int count, PortScriptsInt otherwise);

/* Which argument of an event its answer is of, -1 when it has none (port/plugins/plugins.cpp) */
int port_scripts_changed_argument(PortScriptsEvent event);

/* ---- What a script may ask of the game ---- */
typedef enum {
    PORT_SCRIPTS_NIL,
    PORT_SCRIPTS_BOOL,
    PORT_SCRIPTS_INT,
    PORT_SCRIPTS_FLOAT,
    PORT_SCRIPTS_TEXT,
    PORT_SCRIPTS_VECTOR /* a place in metres, y up (the editor's space) */
} PortScriptsType;

typedef struct {
    PortScriptsType type;
    PortScriptsInt number;   /* BOOL, INT */
    double real;      /* FLOAT */
    const char *text; /* TEXT, UTF-8: good during the call */
    float vector[3];
} PortScriptsValue;

/* Checks its arguments; gives a result, or leaves it NIL. Returns the problem, which the script gets as an error, or
 * NULL. */
typedef const char *(*PortScriptsFunction)(const PortScriptsValue *args, int count, PortScriptsValue *result);
typedef struct {
    const char *name;
    PortScriptsFunction call;
} PortScriptsEntry;
/* game/st_scripts.c's, ending in {NULL, NULL} */
extern const PortScriptsEntry st_scripts_functions[];

/* One of those, or of the program's own (port/scripts/mod_sounds.hpp), by its name; NULL: there is none */
PortScriptsFunction port_scripts_function(const char *name);

/* ---- The program's side ---- */
/* After port_mods_open: starts the scripts of the mods that are used. What cannot start is said in the log. */
void port_scripts_start(void);
/* At exit */
void port_scripts_stop(void);
/* --watch-scripts (the editor's Play Here): once a second in play, scripts changed on disk are loaded again */
int port_scripts_parse_option(int argc, char **argv, int *i);

/* What the mods keep, for the save being written (port/platform/mods_part.h): malloc'd text, NULL nothing. Mods not here
 * now keep what the save loaded had of theirs, also with no scripts running. */
char *port_scripts_save(void);
/* The save file the game is read from; NULL: a new game */
void port_scripts_game_loaded(const char *save_path);
/* (st_scripts.c, at a frame of play) 1 once after the start and each game begun or loaded: the scripts have been given what
 * they kept, and nothing they knew of the game's creatures holds any more */
int port_scripts_take_game(void);
/* 1: a mod's scripts or plugin hear what happens in the game */
int port_scripts_any(void);

#ifdef __cplusplus
}
#endif

#endif
