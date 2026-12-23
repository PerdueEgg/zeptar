/*
 * Before decomp/src/game/player/player_update.c in its unit (CMakeLists.txt, ST_UNIT_PORT_BEFORE): its calls to these
 * three go by game/st_seam_fight.c, which lets the player's hands and steps meet the creatures beyond a seamless
 * door's doorway (docs/SEAMLESS.md).
 */
#ifndef PORT_SEAM_PLAYER_H
#define PORT_SEAM_PLAYER_H

void st_seam_hand_action(int hand);
void st_seam_walk(void);
void st_seam_motion(void);

#define player_update_hand_action(hand) st_seam_hand_action(hand)
#define player_update_walk() st_seam_walk()
#define player_update_motion() st_seam_motion()

#endif
