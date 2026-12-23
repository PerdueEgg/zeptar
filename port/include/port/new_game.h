/* The beginning of the game as a mod has it (new_game.json: port/mods/new_game.cpp, docs/MODS.md "The beginning of the game").
 * Main thread and the game's; it does not change after port_mods_open. Safe to include from game code. */
#ifndef PORT_NEW_GAME_H
#define PORT_NEW_GAME_H

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_START_ATTRIBUTES 14
#define PORT_START_AS_IT_IS (-1)

typedef struct {
    int item, count; /* 1 to 99 */
    int is_worn;     /* put where its kind goes, while there is room */
} PortStartItem;

typedef struct {
    int area;                              /* PORT_START_AS_IT_IS: where the game begins */
    int feet[3], heading;                  /* in it: the game's units, 4096 to a turn */
    int attributes[PORT_START_ATTRIBUTES]; /* without what is worn; PORT_START_AS_IT_IS each */
    int has_items;                         /* whether `items` are all the player has, instead of the game's */
    int item_count;
    const PortStartItem *items;
    unsigned flags;                        /* the story's that are set, a bit each */
    int magic[2];                          /* in the right and the left hand, whose ring must give it; PORT_START_AS_IT_IS: none */
} PortNewGame;

/* NULL: as on the disc. Where several mods have one, the last mod's */
const PortNewGame *port_new_game(void);

/* The decomp's hook (game_load_start_file): the game has given the player what it begins with, and nothing is loaded yet */
void port_hook_start_given(void);

#ifdef __cplusplus
}
#endif

#endif
