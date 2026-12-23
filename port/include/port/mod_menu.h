/*
 * A menu of a mod's own (ZeptarGame.next_button): the game stands still, its picture and the mod's over it are drawn on, and the player's
 * buttons go to the script until it asks for no more. The game's thread; game/st_mod_menu.c has it.
 */
#ifndef PORT_MOD_MENU_H
#define PORT_MOD_MENU_H

/* What a button is to a menu; scripts_main.gd's BUTTONS */
typedef enum { PORT_BUTTON_UP, PORT_BUTTON_DOWN, PORT_BUTTON_LEFT, PORT_BUTTON_RIGHT, PORT_BUTTON_ACCEPT, PORT_BUTTON_BACK } PortMenuButton;

/* A script waits for the next one: 1, and it is told by PORT_SCRIPTS_BUTTON_PRESSED; 0 when one waits already or the player is not in play */
int st_mod_menu_ask(void);
/* In a frame of play, once the scripts were told of it: comes back when none waits */
void st_mod_menu_run(void);

#endif
