# Keyboard and mouse

The keyboard and the mouse play Shadow Tower as pad 1, together with any gamepad, through one binding table that
`settings.ini`'s `[controls]` section keeps. The mouse turns and looks. A small API lets a settings menu (the F1
menu's Controls tab) list, rebind and save all of it.

| File | What |
| --- | --- |
| `port/include/port/controls.h` | The API: actions, bindings, mouse settings, save, listen, block; the platform, renderer and game-side entry points |
| `port/include/port/control_schemes.h`, `port/platform/control_schemes.c` | The three control schemes' default bindings (Keyboard and Mouse, Keyboard Only, Controller) and the old defaults the migration knows; `st_control_schemes_test` |
| `port/platform/controls.c` | The binding table, `[controls]`, SDL events to pad bits, mouse capture, mouse look's accumulator, the lead, `--kbm-events` (SDL3 builds; stubs in `platform_none.c`) |
| `game/st_controls.c` | Game side: the `player_update_look` hook (mouse look), the game's button assignment, `pad_state.held`, menu open (`lighting.paused == 1`), `--kbm-log` |
| `game/render/st_render_world.c` | `port_controls_camera_captured()` as the tick's camera is recorded (the lead's bookkeeping) |
| `port/render/render.c`, `render_interp.c` | The mouse lead on the interpolated camera (`render_camera_turn`) |
| decomp `src/game/player/player_motion.c` | `KF_PORT_HOOK(player_update_look)`, retail-empty (decomp PR #32) |
| decomp `src/game/menu/options.c`, `creature_book_draw.c` | `KF_PORT_HOOK(menu_page_flip)`, retail-empty: the two-page screens (decomp branch `acranon/port-hooks-menu-pages`) |
| `port/include/port/sticks.h`, `port/platform/sticks.c` | A controller's analog sticks (section 5): the deadzones, curves and speeds, arithmetic alone; `st_sticks_test` |
| decomp `src/game/player/player_motion.c` | `KF_PORT_HOOK(player_turn_speed)`, `(player_look_speed)`, `(player_walk_velocity)`, retail-empty: where the sticks set a speed (`game/st_controls.c`; decomp branch `acranon/port-hooks-sticks`) |
| `port/ui/menu_controls.cpp` | The F1 menu's Controls tab: rebinding, keys bound to two actions highlighted, the "Mouse in menus" switch |
| `game/st_menu_mouse.c` | The mouse in menus, game side: each screen's entries, cursor, steps and wheel (section 4) |
| decomp `src/game/menu/*_draw.c`, `src/game/save/card_screen_draw.c` | `KF_PORT_HOOK(menu_screen, PORT_MENU_*)`, retail-empty: the screen being drawn (decomp PR #36, branch `acranon/port-hooks-menu-mouse`) |
| `port/render/render_pipeline.c`, `render.c` | `render_map_point`, `render_window_to_screen`: a window point in the menu's screen coordinates |

## 1. Default controls

The defaults follow the Verdite ports' shared standard (team poll, 2026-12-13: **E is the interact key**, 65% to
35% over F). There are three control schemes (`port/include/port/control_schemes.h`, `port/platform/control_schemes.c`):

- **Keyboard and Mouse** (the default): KF4 Holyland's keyboard-and-mouse defaults (its `port/sdk/controls.c`,
  `default_bindings`) with E in place of its F. The mouse turns and looks, so there are no turn keys but the arrows
  (Holyland's arrows are its d-pad, and the arrows are the menus' cursor too). Where the games differ, Shadow Tower's
  own (the list below the table).
- **Keyboard Only**, for a player without a mouse: Q and E turn, R and V look up and down, F examines. No other port
  has a keyboard-only layout (Holyland, Verdite1 and Citadel are all keyboard and mouse), so this is Zeptar's own layout
  from before the standard, which already played without a mouse; F stays the interact key there because E turns,
  and F was every port's interact key before the poll. No mouse buttons, and picking it turns mouse look off (a
  touchpad brushed does not turn the view).
- **Controller**: the PS1 pad's own layout (`platform_sdl.c`'s pad map), as Holyland's default controller layout is
  the PS2's own ("Original"). In play both sticks are analog, in one of two layouts (section 5). Only the port's own
  actions are bindings here.

An action's first two slots are keys and mouse buttons, the last two controller buttons. The two keyboard schemes
give the key slots, the controller scheme the controller slots, so **picking a scheme** (the first-start setup's
Controls page, "Input Device"; the F1 menu's Key Bindings, "Keyboard and Mouse Defaults", "Keyboard Only Defaults",
"Controller Defaults") rewrites only its own slots and keeps the others. A key the player binds by hand afterwards
stays until a scheme is picked again. `scheme` in `[controls]` remembers the one picked last.

Shadow Tower has no run, so there is no run key. In the table, "In play" means the player is walking: `player_update_look`
ran in the last 9 vblanks and no menu or pause screen is open. Out of play means menus, the pause screen, the
front end, dialogue and door scenes. The controller column is the button that does it (Xbox names; a PlayStation
pad's in brackets), fixed except where it says "binding".

| Action (`[controls]` key) | Keyboard and Mouse | Keyboard Only | Controller | In play | Out of play |
| --- | --- | --- | --- | --- | --- |
| `forward` | W, Up | W, Up | D-pad up, left stick up | walk forward (the game's FORWARD button, UP) | UP |
| `back` | S, Down | S, Down | D-pad down, left stick down | walk back (DOWN) | DOWN |
| `strafe_left` | A | A | LB (L1), left stick left (twin) | step left (L1) | LEFT |
| `strafe_right` | D | D | RB (R1), left stick right (twin) | step right (R1) | RIGHT |
| `turn_left` | Left | Q, Left | D-pad left, left stick left (tank), right stick left (twin) | turn (LEFT) | LEFT |
| `turn_right` | Right | E, Right | D-pad right, left stick right (tank), right stick right (twin) | turn (RIGHT) | RIGHT |
| `look_up` | PageUp, I | R, PageUp | LT (L2), right stick up | look up (L2) | L2 |
| `look_down` | PageDown, K | V, PageDown | RT (R2), right stick down | look down (R2) | R2 |
| `look_center` | Home | Home | LT + RT | level the view (L2 and R2 together, the game's own levelling) | nothing |
| `right_hand` | Space, Mouse Left | Space | Y (Triangle) | right hand: attack (TRIANGLE) | TRIANGLE (Mouse Left: CROSS) |
| `left_hand` | Left Ctrl, Mouse Right | Left Ctrl | X (Square) | left hand (SQUARE) | SQUARE (Mouse Right: CIRCLE) |
| `cast_right` | 1, Mouse X2 | 1 | B, then Y | the right hand's magic: CIRCLE, then the hand | nothing |
| `cast_left` | 2, Mouse X1 | 2 | B, then X | the left hand's magic: CIRCLE, then the hand | nothing |
| `swap_right` | R, Wheel Up | G | A, then Y | swap the right hand with its reserve: CROSS, then the hand | nothing |
| `swap_left` | T, Wheel Down | T | A, then X | swap the left hand with its reserve | nothing |
| `interact` | E, Mouse Middle | F | A (Cross) | examine, take, use, talk (CROSS) | CROSS: confirm |
| `quick_items` | X | X | B (Circle) | the quick items (CIRCLE) | CIRCLE: cancel |
| `menu` | Tab, Escape | Tab, Escape | Back (Select) | the menu (SELECT) | CIRCLE: back |
| `pause` | Return | Return | Start | pause (START) | START |
| `pad_l1` | Z | Z | LB (L1) | L1 as it is (a menu's previous page) | L1 |
| `pad_r1` | C | C | RB (R1) | R1 as it is (a menu's next page) | R1 |
| `cancel` | Backspace | Backspace | B (Circle) | CIRCLE as it is | CIRCLE |
| `release_mouse` | F8 | F8 | - | let the mouse go, or take it back | same |
| `stats` | F6 | F6 | - | nothing in a wide picture; in 4:3 show or hide the extended stats' panels ([STATS.md](STATS.md)) | same (the game sees nothing) |
| `map` | M | M | - | the automap's full map, with the automap on ([AUTOMAP.md](AUTOMAP.md)); the Map key, Escape or B close it | nothing |
| `fast_forward` | `` ` `` | `` ` `` | right stick pressed (R3; binding) | the game at 5 times its speed while held | same |
| `cinematic_camera` | V | B | misc1 (mute, share; binding) | with the Cinematic Camera cheat on, start and end the flight ([F1_MENU.md](F1_MENU.md)) | nothing |
| `fly_up` | X | X | RB (R1; binding) | rise, only while the camera flies | nothing |
| `fly_down` | Left Ctrl | Left Ctrl | LB (L1; binding) | sink, only while the camera flies | nothing |
| `fly_fast` | Left Shift | Left Shift | A (Cross; binding) | four times the speed, only while the camera flies | nothing |
| (mouse) | moving | - | - | turn and look | nothing |

L3 + R3 opens the F1 menu on a controller. `st_control_schemes_test` checks the two keyboard columns against
`control_schemes.c`, that no key is on two actions inside a scheme, and that each scheme fills only its own slots.

**While the cinematic camera flies** the game gets only the menu and the pause: walking, stepping, turning, looking
and the mouse move the camera, and every other key waits. So the three `fly_*` actions may share a key with an action
that waits then (X is also the quick items, Left Ctrl the left hand), and Key Bindings marks such a pair as no clash.
With the cheat off none of the four does anything and their keys are the other actions'. Keyboard Only has the flight
on B, as V looks down there.

**Where Zeptar departs from Holyland's keyboard and mouse**, and why (the games differ):

| Holyland | Zeptar | Why |
| --- | --- | --- |
| Q, the right button: magic (its one spell) | 1 / 2 and the side buttons (Mouse X2 / X1): each hand's magic; the right button: the left hand | Shadow Tower has two magic slots at once, one a hand; the left hand (a shield, a second weapon) has no place in KF4, and the right button is the PC's off-hand button |
| 1 / R: the other weapon, 2 / T: the other spell (its hands mod) | R / T and the wheel: swap the right / left hand with its reserve | the same idea on Shadow Tower's reserves; 1 and 2 are the magic |
| 3 / G, 4: the next and previous hotkey | - | Shadow Tower has no hotkeys; its quick items are on X |
| Backspace: SELECT (the shortcut item) | X: the quick items; Backspace: CIRCLE (cancel) | the quick items are Shadow Tower's shortcut; X as before. Escape moved to the menu as Holyland's, so CIRCLE kept a key of its own |
| Escape, Tab: CIRCLE (the menu in play) | Escape, Tab: the menu (SELECT in play, CIRCLE back in menus) | the same keys and the same use: Shadow Tower's menu button is SELECT |
| Left Shift: run | Left Shift: fast flight, with the cinematic camera only | Shadow Tower has no run |
| Mouse 4 / 5: L1 / R1 | Mouse X1 / X2: the left / right hand's magic | step left / right are on A / D and Z / C already; the side buttons were Zeptar's magic |
| I, K, J, L: the right stick (look; J / L turn with twin-stick) | I / K: look up / down; J / L unbound | no turn keys with the mouse |
| V, X, Left Ctrl: the cinematic camera, fly up / down | the same while it flies; otherwise Left Ctrl: the left hand, X: the quick items | the hand and the quick items wait during a flight |
| F2 / F4, F5 / F7, F3, F9, F10, F12 | F2 / F4 save and load, F9 / F10 teleport, F11 full screen | Zeptar's own host keys ([SAVE_STATES.md](SAVE_STATES.md)); F6 is the stats panel in both |
| - | Home: level the view; F8: free the mouse; the backtick: fast forward | Zeptar's own actions |

**The controller against Holyland's.** Holyland's default controller layout is the PS2's own (Original, twin-stick
off): its face buttons are KF4's (Square attacks, Triangle casts, Cross uses, Circle the menu), its d-pad the hands mod's
in play. Zeptar keeps the PS1's own layout the same way: Cross (A) examines as in Holyland, Start pauses, LB / RB step,
LT / RT look; Triangle and Square are Shadow Tower's two hands,
Circle its magic and quick items and Select its menu, and the d-pad walks as on the PS1 (no hands mod: Shadow Tower's
swaps and casts are button pairs). The sticks are section 5's: Classic keeps the PS1's layout, analog, and the other
presets take Holyland's and Verdite1's twin-stick. Moving the face buttons would leave the game's own button pictures wrong. A player
who wants other buttons sets them in Key Bindings' controller slots (the game's own BUTTON page now opens there:
below).

### The game's BUTTON page

The game's options page (pause menu, OPTIONS) has a BUTTON entry, its row 5, which opens the PS1's button
configuration (`menu_options_run`, mode 2: twelve actions on the pad's buttons, `pad_state.buttons`, kept in the
save). In normal play that page would be a second mapping under Key Bindings, so the port takes it over without a
change to the decomp:

- **The entry opens F1.** `port_controls_button_page` (`port/platform/controls.c`, called by `platform_pad_buttons`
  on pad 1's buttons each vblank) knows the options page is up from its `KF_PORT_HOOK(menu_screen, PORT_MENU_OPTIONS)`
  (drawn in the last 10 vblanks) and its cursor from `st_menu_mouse_query`. While the cursor is on BUTTON it takes
  CROSS out of what the game reads, so the game never enters its page; a new CROSS press there (E, A / Cross, a
  click on the row) opens the player menu on Key Bindings, the focus on the first action's first controller slot
  (`menu_open_controller_bindings`, `player_menu::open_controller_bindings`). Back or F1 closes it and the game is
  where it was, on the options page with BUTTON lit.
- **No double presses.** What is held as the menu opens acts there only once pressed again (`block_held`, as the save
  screens), and what is held as it closes reaches the game only once let go (`menu_pad_filter`). CROSS held on
  BUTTON opens it once.
- **The game's assignment stays at its defaults.** Each vblank in ST.EXE the same function puts `pad_state.buttons`
  back to `pad_set_default_buttons`' (and the action mask) when they differ (`st_controls_default_buttons`), logged
  once a change: `[controls] the game's button configuration put back to its defaults`. So a save (or a save state)
  made after a player moved the buttons in the game's page loads with the PS1's defaults, and the bindings are the
  only mapping; the next save writes the defaults. The page cannot be reached, so nothing sets them again.
- **Replays keep the game's page.** With `--input`, `--timing` or `--state-out` (the PCSX-Redux comparisons, the
  state tests) nothing is taken over: CROSS reaches the game, BUTTON opens the PS1's page and its buttons stay as the
  game sets them, as `port_saves_active` leaves the memory card screen to the game.
- Test: `button_page` (`tools/kbm/button_page.txt`): the pause menu, OPTIONS, down to BUTTON, E: the log says the
  F1 menu opened on Key Bindings' controller slot and never `menu_button_config`; Escape closes it, the options page
  is still up on row 5, and a second E opens it again. `button_page_fallback`: with no player menu (headless, no
  `--ui-open`) the game's own page opens as on the PS1, and a button given there is put back at once.
- **No player menu.** Should the player menu not start, BUTTON opens the game's own page, but whatever it changes is
  put back to the defaults at once (above). Not set up yet (all twelve 0, before the game's start) counts as default.

- **The game's own button configuration.** In play, the game's actions press the button the game's assignment
  gives them (`pad_state.buttons`), which the port holds at the PS1's defaults (above); in a replay it is the game's.
- **Out of play.** The mouse's left and right buttons are always CROSS (confirm) and CIRCLE (back), whatever they are
  bound to. In the game's menus the left button confirms only the entry under the pointer, or backs out when it is
  clicked clear of everything, and the pointer is free (section 4, "Mouse in menus").
- **Magic.** Retail casts a hand's spell with CIRCLE and then the hand's button within the combination window
  (`pad_read`, `PAD_COMBO_CAST_*`). `cast_right` and `cast_left` press CIRCLE first. They add the hand once the game
  has read CIRCLE (`pad_state.held`), and hold both while the key is down.
- **Swapping a hand with its reserve.** Retail swaps the right hand's item with the right reserve's (the left with
  the left) with CROSS (event) and then the hand's button within the combination window (`PAD_COMBO_SWAP_*`;
  `player_update_hands` calls `player_swap_hand_items` when no hand's action is under way and the reserve holds
  something). `swap_right` and `swap_left` press CROSS, add the hand once the game has read CROSS, and let both go
  once it has read the hand (a held hand would raise the shield). One press is one swap, carried through even
  when the key is let go first (a wheel notch lasts 6 vblanks).
- **The combination window.** `pad_read` pairs a press of a hand, CROSS or CIRCLE with the press before it if that
  came within `combo_window` (20) vblanks. Pressed inside a window an attack, an examine or the quick items opened,
  CROSS or CIRCLE would close that window instead of starting a combination, and would examine or open the quick
  items. So the magic and swap keys wait for the window to close before their first press (a third of a second at
  most), and a swap also waits for the hands' action to end (a swing) and for the game to hold neither CROSS nor
  the hand, giving up after 90 vblanks (1.5 seconds). Press swap during an attack, and the swap comes when the
  swing is over.
- **Why R, T and the wheel.** Holyland swaps its weapon on R and its spell on T; Zeptar's swaps are the hands'
  (R the right hand, swapped more often, T the left), next to E (interact) under the left hand's index finger.
  Weapon switching on the wheel is the PC habit; up is the right hand, down the left. Keyboard Only has R for looking
  up, so its swaps are G and T (Zeptar's keys before the standard). Out of play the swap keys press nothing; in the
  menus the wheel scrolls (section 4).
- **The quick items.** While the quick items are open (`VIEWER_STATE_QUICK_ITEM`) the swap keys and the wheel
  choose an item: they press the hand's button, as the hands do there (R, or G in Keyboard Only, and the wheel up the next
  item, T and the wheel down the one before). Before, they pressed CROSS first, which used the item under the frame and closed
  the quick items.
- **Menus are found from the game's state.** Every screen that is not play gets the menu mapping, with no list of
  screens: a nested menu loop (the main menu and its pages, the pause screen, the memory card screens, game over,
  the end-game and save prompts) stops calling `player_update_look`, and so do the shops (`VIEWER_STATE_SHOP`),
  scripted scenes and warps (`VIEWER_STATE_SCRIPTED`), the pick-up view and the front end (another program). The
  main menu and the pause screen also set `lighting.paused` to 1, so they count as menus from their first frame.
  W/S/A/D and the arrows are the d-pad there.
- **Two-page screens.** The area list (Space: TRIANGLE, in the main menu: location, Cunes, items, creatures, time,
  then the list of areas) and a creature's entry in the creature book have two pages, flipped by L1 and R1, and
  read no LEFT or RIGHT; the arrow they draw points at the other page. There the left and right keys (A, D, the arrows,
  Keyboard Only's Q and E: whatever gives LEFT or RIGHT) press L1 and R1 instead, so A/D flip the pages and W/S scroll the area
  list. The screens are marked in the decomp by `KF_PORT_HOOK(menu_page_flip)` where their loop reads L1 and R1
  (retail-empty); the keyboard uses the page mapping while that hook ran in the last 6 vblanks. The equip info
  screen also flips pages with L1/R1 but moves its cursor with LEFT/RIGHT, so it keeps Z/C for its pages. A gamepad
  is unchanged everywhere.
- **Changing modes.** A key or button held while play starts or stops is ignored until it is let go, but only if
  its buttons differ between the two modes (A, Tab, the mouse buttons, the magic and swap keys). The key that closed a
  menu does not act in play. Movement keys (walk, strafe, turn, look) are the exception when play starts: held
  through the pick-up view or a door, they move the player as soon as play resumes. A click in play does not confirm in the menu it opened. W held across a load or a
  door keeps walking, since it is UP either way.
- **Controllers.** Gamepads use SDL's standard layout as the PS1 pad, the left stick as the d-pad out of
  play; in play both sticks are analog (section 5). In the menus the right stick presses nothing. Their buttons are ORed with the keyboard's. These keys also stay as they were: F2/F4/F9/F10 (save,
  load, teleport), and F11 and Alt+Enter (full screen). Alt+Enter never presses
  START, and Alt+Tab never opens the menu.
- **Fast forward** (`fast_forward`: the backtick `` ` ``, left of 1, or a controller's right stick pressed, R3). Held,
  the game runs at 5 times its speed (or as fast as the machine can, when that is less), showing a picture per refresh
  of the display (or per `frame_cap` period), and pacing starts again from the moment it is let go. A picture every
  vblank would hold the game to the display's rate (the swap waits for it). L3 with R3 opens the player menu, as before.
- **Key Bindings** highlights a key or button bound to more than one action (each press does both, e.g. a player's
  own E for interact kept beside Keyboard Only's E for turn_right), and its note names the other actions. No scheme's
  defaults put one key on two actions (`st_control_schemes_test`).
- **Escape** is the menu key, as Holyland's (in play it opens the main menu, in menus it goes back). Before the
  standard it was CIRCLE as it is, which in play opened the quick items; CIRCLE's own key is now Backspace.

### Combinations and holds the game reads

Every place the game (ST.EXE) reads two buttons together, two in a row, or a hold, and how the keyboard does it.
The decomp's `src/game/input/pad.c` (`pad_read`) makes the combinations; the rest are in the places named.

| What | Retail | Keyboard and mouse | Dedicated key |
| --- | --- | --- | --- |
| The main menu (`PAD_COMBO_MENU`, `player_update`) | CIRCLE twice, or SELECT | Tab (SELECT) | already: `menu` |
| Swap a hand with its reserve (`PAD_COMBO_SWAP_*`) | CROSS, then the hand | R / T (Keyboard Only G / T), the wheel | `swap_right`, `swap_left` (new) |
| A hand's magic (`PAD_COMBO_CAST_*`) | CIRCLE, then the hand | 1 / 2, Mouse X2 / X1 | already: `cast_right`, `cast_left` |
| Level the view (`player_update_look`) | L2 and R2 together | Home | already: `look_center` |
| Guard, the weapon gauge (`player_hands.c`) | hold the hand: the shield stays up, the gauge refills only when let go | hold Left Ctrl / Space | none needed |
| Scripted sequences, messages and warps (`objects_update.c`) | hold CROSS standing in or facing them | hold E (Keyboard Only F) | none needed |
| Quick items (`player_update`, `VIEWER_STATE_QUICK_ITEM`) | CIRCLE opens (once the window has closed), the hands choose, CROSS uses, CIRCLE closes | X, Space / Left Ctrl, E (F), X | suggestion: a key per quick slot |
| Arrange items as icons (`menu_main.c`) | hold R1 while choosing ARRANGE ITEMS (else the list) | hold C, then E (F) | suggestion |
| Scroll a list by pages (arrange items, the creature book) | hold SQUARE with UP / DOWN | hold Left Ctrl with W / S | suggestion: the wheel in menus |
| The equipment's values (EQUIP INFO) | hold TRIANGLE | hold Space | none needed |
| The pause screen | START | Return | already: `pause` |

## 2. Settings (`settings.ini`, `[controls]`)

`[controls]` is a section of the renderer's `settings.ini`, which lives in the data folder, after the general keys
([M2_FEATURES.md](M2_FEATURES.md), "The settings file's layout"). The controls read only the section's keys; the
renderer's reader skips them, but takes a general key found in the section (earlier builds appended the menu's new
keys after it). With a window, a file that has no `[controls]` section
gets one at start, with the defaults. Headless runs read only the file that `--render-settings` names, and never
write.

```ini
[controls]
mouse_sensitivity = 1.000   # 1.0 turns 0.15 degrees a mouse count (0.05 .. 20)
mouse_invert_y = 0
mouse_look = 1              # turn and look with the mouse
mouse_lead = 1              # the picture turns with the mouse at once (section 3)
menu_mouse = 1              # the mouse in the game's menus (section 4)
scheme = keyboard_mouse     # the scheme picked last: keyboard_mouse, keyboard, controller (section 1)
forward = W, Up             # up to 4 per action, comma-separated
right_hand = Space, Mouse Left
...
```

- **Names.** Keys use SDL's scancode names (`SDL_GetScancodeName`: `W`, `Up`, `Space`, `Left Ctrl`, `PageUp`,
  `Return`, `Escape`, `F8`, `1`, ...). The mouse uses `Mouse Left`, `Mouse Right`, `Mouse Middle`, `Mouse X1`,
  `Mouse X2`, `Wheel Up` and `Wheel Down`. A wheel notch counts as a press of 6 vblanks. A controller's buttons are
  `Pad ` and SDL's name (`Pad a`, `Pad b`, `Pad x`, `Pad y`, `Pad back`, `Pad start`, `Pad leftshoulder`,
  `Pad rightstick`, ...). A controller button bound to an action is that action's only: the game no longer sees it
  as its PS1 button (`port_controls_pad_reserved`, used by `platform_sdl.c`'s pad mapping).
- **Slots.** The first two of an action's four slots take the file's keys and mouse buttons first, the last two a
  controller's buttons, as the player menu's Key Bindings shows them.
- **Empty or unknown.** An empty value unbinds the action. An unknown name is logged and skipped.
- **Every binding is written**, the defaults too, so a file keeps the keys it had when a later build's defaults
  change.
- **Settings from before the standard** (a `[controls]` section without `scheme`, written before 2026-12-13): an
  action whose line is still its old default (`port_scheme_old_binds`: `interact = F, Mouse Middle`, `turn_right =
  E, Right`, `swap_right = G, Wheel Up`, `look_up = R, PageUp`, `look_down = V, PageDown`, `turn_left = Q, Left`,
  `menu = Tab`, `cancel = Escape`, `stats = I`, ...) gets the new default; a line the player changed is kept as it
  is. With a window the file is then written again, with `scheme = keyboard_mouse` (logged: `[controls] ... is from
  before the standard binds: N old defaults moved to the new ones`). A player who wants the old keys back picks
  Keyboard Only (Zeptar's old layout without the mouse buttons) or rebinds in Key Bindings.
- **Command line.** The command line wins over the file: `--mouse-sensitivity S`, `--mouse-invert-y 0|1`,
  `--mouse-look 0|1`, `--mouse-lead 0|1`, `--menu-mouse 0|1`.

### The API, for the F1 menu's Controls tab (`port/include/port/controls.h`)

| Call | Does |
| --- | --- |
| `port_controls_action_count()`, `_action_id(a)`, `_action_label(a)` | The actions (`PORT_ACT_*`), their settings keys and labels |
| `port_controls_binding(a, slot)`, `_set_binding(a, slot, name)` | Get or set a slot (0..3) by name. `""` or NULL clears it. Returns -1 for an unknown name |
| `port_controls_listen(a, slot)`, `_listen_kind(a, slot, kind)`, `_listening()`, `_listen_left_ms()` | Rebind: the next key, mouse button, wheel notch or controller button goes into the slot (`_listen_kind`: only keys and the mouse, `PORT_LISTEN_KEYS`, or only controller buttons, `PORT_LISTEN_PAD`; the other kind does nothing). Escape or F1 gives up, Delete empties the slot, and the wait ends by itself after 5 s (`PORT_CONTROLS_LISTEN_MS`; 300 vblanks with `--kbm-events`). The game sees nothing of that press |
| `port_controls_mouse_sensitivity()` / `_set_...`, `_mouse_invert_y`, `_mouse_look`, `_mouse_lead`, `_menu_mouse` | The mouse settings |
| `port_controls_reset_defaults()` | Section 1's defaults: Keyboard and Mouse's keys, the Controller's buttons, the mouse settings |
| `port_controls_scheme()`, `_apply_scheme(s)` | The scheme picked last; picking one (its own slots rewritten, mouse look on for Keyboard and Mouse, off for Keyboard Only) |
| `port_controls_first_key(a)` | The first key or mouse button of an action, for the prompts that name it (the automap's close key, the menus' notes) |
| `port_controls_save()` | Rewrite the file's `[controls]` section and keep the rest of the file, in its layout (`render.c`'s one writer) |
| `port_controls_set_blocked(1/0)` | The overlay opened or closed: the mouse is let go, the game gets nothing from the keyboard and mouse, and keys held when it closes are ignored until let go |

`port_controls_event(const SDL_Event *)` sees every event first, in `platform_pump`. It returns 1 only for the
events it uses itself: a rebinding press, and the click that takes the mouse back. When an ImGui overlay is open,
give it the events first, but still pass key-ups to `port_controls_event` (or call `set_blocked`, which
ignores what is held) so that no key sticks.

## 3. Mouse look

**How the game turns.** Turning is digital, at the 20 Hz tick. `player_update_look` (0x80041d4c) eases
`viewer.yaw_speed` by `yaw_speed_max / 4` per tick, up to 32 units a tick while walking and 40 standing (4096
units a turn, so at most 70 degrees a second). It then adds the speed to `viewer.view_rot.vy`. Pitch works the
same way with steps of 3, up to 32, and is held to `view_rot.vx` 3396..700 (signed -700..700, about 61 degrees each
way). There is no analog path. A mouse fed in as d-pad presses could only turn in those eased steps.

**The hook.** `KF_PORT_HOOK(player_update_look)` sits at the end of `player_update_look`, after the pad's turn and
the pitch limits. Retail expands it to nothing, and the 43 images are byte-identical (`E:\code\st-wsl\verify-kbm.sh`).
The port's `port_hook_player_update_look` (`game/st_controls.c`) does three things:
1. It asks `port_controls_take_look` for whole units of yaw and pitch.
2. It adds them to `view_rot`, holding the pitch to the same limits.
3. It reports what it applied.

The turn is the game's own state, so the next tick's camera, the hands' aim, the walking direction, saves and save
states all have it, just as they would have a pad's turn. With no input the hook writes nothing.

**Precision.**
- Mouse counts become game units as a double: 1.0 sensitivity is 0.15 degrees, or 1.7067 units, a count.
- Each tick takes the whole units (rounded towards zero) and carries the rest. Nothing is lost or rounded away: three
  one-count moves turn 5 units together, where rounding each one would give 3 or 6.
- The game's resolution is 1 unit, 0.088 degrees. That is the finest step the view can take.
- At most 1000 units (88 degrees) wait between ticks. Movement past a pitch limit is dropped, not stored.
- Mouse motion only counts in play, while the mouse is held (or the events are synthetic), the window is focused
  and the F1 menu is closed.

**The mouse lead (`mouse_lead`, on by default).** M2h draws pictures between the ticks one tick behind the game.
Without the lead, a mouse turn appears only after the game's next tick takes it, and then it is interpolated over
one more tick. That is roughly 50 to 100 ms, and it feels heavy on a mouse. With the lead, each picture swaps the
mouse's part of the interpolated camera for the mouse's whole turn so far. That whole turn is what the game has
taken plus what is still waiting, with the pitch held to the limits.
- The camera of each record holds the count of the mouse turn the game had taken when it was captured
  (`port_hook_world_draw`). The picture's camera is turned by `now - (prev + tcam * (cur - prev))` of that count
  (`render_camera_turn`): the yaw about the world's vertical, the pitch about the camera's horizontal.
- The display loop samples the mouse before each picture (`port_controls_sample_mouse`, motion events only).
- The keyboard's and pad's turns, the eye's position and the models stay interpolated as M2h draws them. When the
  tick takes the turn, the picture does not move (measured in the picture log: 105.0000 degrees from the mouse's
  vblank through the tick and its interpolation).

The trade-off:
- **Gain.** The picture turns within one display refresh of the mouse moving, like a native PC game, and it stays
  smooth at any refresh rate.
- **The picture shows a heading the game has not reached yet,** by up to one tick of mouse movement. An attack or
  a click acts on the game's heading, which is at most 50 ms of mouse movement behind what is shown.
- **Culling at the screen's edge.** Models and effects the game culled at its last tick are missing at the edge,
  as they are in M2h when turning. The world's extra blocks are chosen from the turned camera, so the world does not
  pop.
- **The eye still lags.** The eye's position lags a tick while the rotation leads. Walking and turning at once is
  slightly inconsistent, and it cannot be seen.
- **Turning it off.** `mouse_lead = 0` gives M2h's pure interpolation (everything one tick behind, in step). With
  `extrapolate_camera = 1` the mouse's part is still taken from the lead (no overshoot from the mouse), and the
  keyboard's turns are extrapolated.
- **At the tick itself.** A picture at t = 1 (the next record is late: a hitch, or before 12-13 a frame cap's
  slot that overran the vblank) keeps the lead too (`render_interp_lead`): the latest tick's camera turned by it,
  drawn through the turned view. Until 12-13 the lead was dropped there, and that one picture showed the game's
  camera, turned back by the mouse's waiting movement (0.1 to 4 degrees), the next turning forward again: the
  owner's ghost pictures with a frame cap (uncapped such a picture lasts a fraction of a millisecond), and likely
  Fatalis's mouse jitter (WRAPUP.md). Test: `cap_lead`, and `st_render_test`'s lead at t = 1.
- **Where it applies.** The lead only acts on interpolated pictures (and at t = 1, above), also in the PS1 look (its
  in-between pictures go through the turned view in the GTE's units: [M2_HIGHFPS.md](M2_HIGHFPS.md) section 10; test
  `cap_lead_ps1`). It never acts with interpolation off, in the comparison, or in headless runs without `--display-hz`.

**Capture.**
- Relative mouse mode is on while the window is focused, the player has not let go (F8), and the F1 menu is
  closed (`port_controls_set_blocked`).
- Losing focus lets the mouse go and drops everything held. Gaining focus takes it back.
- After F8, a click in the window takes the mouse back, and that click does nothing else.
- In the game's own menus the pointer is free and shown (section 4), and held again in play. With `menu_mouse = 0`
  it is held in the menus too, and its buttons confirm and cancel there as before.

## 4. Mouse in menus

(The Load and Save screens, which take the memory card screen's place, are the F1 menu's kind: their keys and
mouse are in [SAVE_STATES.md](SAVE_STATES.md), "Save screens".)

On by default (`menu_mouse = 1` in `[controls]`, the F1 menu's Controls tab "Mouse in menus", `--menu-mouse 0|1`).
In the game's own menus the pointer is free and shown, and:

- **Hover** puts the game's cursor on the entry under the pointer at once (by the menu's next frame), however far
  it is, with the game's cursor sound.
- **A left click** on an entry confirms it (CROSS) once the cursor is there. The press takes the cursor to the entry,
  the release on that same entry confirms: drag off it before letting go and nothing is confirmed. A click on an
  entry the cursor has not reached yet goes there first and then confirms. A click on a screen's arrow or switch
  presses its button (the page arrows L1 / R1, ON / OFF), also on the release over it. The volume slider takes
  the value under the pointer from the press, and while dragging.
- **A left click clear of everything** (pressed and let go more than 8 screen pixels from every entry, arrow and
  slider; 16 across on the 640-wide screens) backs out: CIRCLE, as the right button. Nearer than that it does
  nothing, so a click that just misses an entry neither confirms nor backs out. This is Verdite1's menu pointer
  (libverdite `MenuPointer`, its `margin_px`); `st_menu_mouse_near` checks the margin with the screen's own
  hit test at the eight points that far round the pointer (every entry is bigger than the margin).
- **The wheel** scrolls: UP / DOWN where the screen has a list (one entry a notch, in the long lists too), LEFT / RIGHT where it shows one item at a time, L1 / R1 on the
  two-page screens without a list. Notches are never dropped: a fast spin's steps queue up, and where the screen
  has its own page move (the arrange lists' L1 / L2 and R1 / R2, the creature book's R1 / R2) a queue of a page or
  more takes it. Turning the wheel back drops the steps still waiting.
- **The right button** is CIRCLE (back), as before.
- The keyboard and the gamepad work as before. A key pressed stops the mouse's moves until the mouse moves again,
  and a still pointer never pulls the cursor back.

**How it works.** As Verdite1's menu pointer (libverdite `MenuPointer`; there each menu loop takes the pointed row
beside its Up and Down). Each screen's draw function carries `KF_PORT_HOOK(menu_screen, PORT_MENU_*)` (decomp
branch `acranon/port-hooks-menu-mouse`, retail-empty, the 43 hashes unchanged), so the port knows which screen is
up. `game/st_menu_mouse.c` knows each screen's entries as its draw function lays them out (in the screen's own
coordinates: 320x240, or 640x240 for the equip info, arrange and creature book screens) and reads the game's own
cursor (`sp->cursor`, `main_row`, `file_row`, ...).

- **Hover and the click's move are a jump.** When the pointer moves onto an entry (or presses one), the host
  (`port/platform/controls.c`, `menu_mouse_bits`) asks for a jump; the next `menu_screen` hook of that screen, at
  the start of its draw, does it (`st_menu_mouse_jump`): the screen's `jump` writes the variable the loop's own
  moves write (and resets the cursor's blink where they do) and plays `play_cursor_sound`. By then the loop has
  taken this loop's input, so the jump stands where one of its moves would, and the frame drawn shows the cursor
  there. A jump never scrolls a list, so nothing a scroll loads is skipped; the arrange screens' details icon is
  loaded by their loop when the entry under the cursor changes, as for a pad. The equip info slot grid's loop
  plays the cursor sound itself when its cursor changes, so its jump plays none. The volume slider's click sets
  `game_settings.sfx_volume` to the value under the pointer (`st_menu_mouse_slide`), as its LEFT / RIGHT steps
  would, all at once.
- **Everything else is a pad press**: the confirm, back, the page arrows, ON / OFF and the wheel, so each loop's
  own arm runs (its sound, its checks). A press is held until the game has used it (the cursor or the scroll moved,
  or the loop cleared it from `pad_state.pressed_repeat`), 1 to 20 vblanks, never the 30 that would start the
  game's auto-repeat, then let go for one vblank so that `pad_read` sees a new press next: a step a loop (every 3
  vblanks, `gfx_flip`'s `VSync(3)`), as fast as the game takes any input. A click's confirm comes once the cursor is
  on the clicked entry, so a click that arrives with its move cannot confirm the entry the cursor was on.
- **The one move that still steps**: the arrange list's other side (LEFT / RIGHT), whose move also clears the range
  being moved; the host presses the step, then the row is a jump. A step that does not move the cursor is tried 3
  times, then the hover waits for the pointer to move.
- **Replays.** The mouse is not part of an `--input` script (with `--input` it is ignored), so the jumps change
  nothing there. `--kbm-events` runs repeat exactly (the jump is asked at a vblank and done at the next draw), and
  a save state taken between the two drops the request, as it drops the rest of the host's input state.

Speed (headless, `tools/kbm/menu_mouse_fast_events.txt`; vblanks from the pointer's move to the cursor drawn there):

| Move | First version | Stepping a loop | Jump, at the tick rate | Now (jump, menu frames) |
| --- | --- | --- | --- | --- |
| Main menu, top row to bottom row | 39 (0.65 s) | 3 | 3 | 1 |
| Main menu, row 0 to row 4 (the farthest) | 20 | 11 (0.18 s) | 1 to 3 | 1 |
| Equip slot list, row 0 to row 4 | 22 | 13 | 1 to 3 | 1 |
| Arrange list, row 0 to row 10 | 58 | 31 (0.52 s) | 1 to 3 | 1 |
| Equip info, empty slot to the helmet | - | 9 (three grid moves) | 1 to 3 | 1 |
| Volume slider, 63 to 31 | - | about 100 (a step a loop) | 1 to 3 | 1 |
| Wheel, a fast spin in the arrange list | 5 rows over 93 vblanks (5 notches) | 15 rows in 15 vblanks (5 notches, 3 rows each) | the same | 15 rows in 15 vblanks (15 notches, a row each) |

(Headless, at the PS1's 20 ticks a second. With a window the default is 15, 4 vblanks a tick, so before menu frames
a jump waited up to 4 vblanks for the menu's next frame and its picture up to 4 more, and a row the pointer crossed
in less than a tick never lit up.)

**Menu frames.** The menus' loops ran at the tick rate (15 or 20 a second): the highlight trailed the pointer and
rows crossed quickly were skipped. Now `port_hook_menu_screen` calls `port_menu_frame` (port/sdk/etc.c) on each
frame a menu screen draws, and that frame's `gfx_flip` waits one vblank instead of the tick: the menu reads its
input and draws 60 times a second, so the highlight and its sound follow the pointer within a vblank, and every row
crossed lights up. The game's speed is not touched: play never marks a frame, and the first frame after the menu
closes waits the tick as before. The keyboard's and the pad's auto-repeat are counted in vblanks by `pad_read`, so
they keep their pace. The one thing the menu loops count in frames is the cursor's blink (`blink_phase`, once a
loop): `port_menu_frame` takes back a step that came sooner than a tick after the last, so it blinks as before (its
memory is in a save state, `etc`). Left at the tick rate: the memory card screens (their loops count frames as
waits) and the area list (its draw function keeps its own blink); an `--input` replay keeps retail's timing; with
the menu mouse off nothing changes.

**The pointer.** The window's point goes through the picture's fit into the window and the 4:3 screen centred in
the picture (`render_map_point`: the menus' 2D sits there whether the record is pillarboxed or widescreen; the
aspect setting and the PS1 look are followed). It is free while a screen with the hook was drawn in the last 90
vblanks (a screen's CD reads stall its loop) or the main menu or pause screen is open, and held again in play.
Motion in the first 3 vblanks after it goes free is SDL's own and ignored. The F1 menu still takes the mouse first
(`port_controls_set_blocked`). The automap (branch `feat/automap`) handles its own mouse while it is open.

| Screen (hook) | Entries (screen coordinates) | Cursor | Hover | Click | Wheel |
| --- | --- | --- | --- | --- | --- |
| Main menu (`menu_main_draw`, 320) | 8 rows, x 172..298, y 89 + 16i | `main_row` | jump | CROSS (opens the page) | UP / DOWN |
| Use item (`menu_use_item_draw`) | up to 5 rows, x 23..299, y 69 + 26i | `cursor` (scroll kept) | jump | CROSS (uses) | UP / DOWN x3 (scrolls at the ends) |
| Soul Pod points (`menu_attribute_points_draw`) | 2 columns of 7, x 40..156 / 164..280, y 66 + 20i | `state.stats.selected` | jump | CROSS (one point a click) | UP / DOWN |
| Area list (`menu_area_info_draw`) | no cursor; the page arrows, the list's up / down arrows | page, `state.map.scroll` | - | R1 / L1, UP / DOWN | first page: down R1; list: UP / DOWN x3 |
| Options (`menu_options_draw`) | 6 rows, y 78 + 20i; ON x 186..236, OFF 236..292; the volume slider | `cursor` | jump | row 5 (BUTTON) opens Key Bindings in F1; ON LEFT, OFF RIGHT; the slider takes the value under the pointer at once (dragging works) | UP / DOWN |
| Button configuration (`menu_button_config_draw`; reached only in replays or with no player menu) | 2 columns of 6, y 79 + 18i; STANDARD SET, DONE | `cursor` 0..13 | jump | CROSS | UP / DOWN |
| End game, save prompt (`menu_end_game_draw`, `menu_save_prompt_draw`) | YES / NO halves | `cursor`, `main_row` | jump | CROSS | LEFT / RIGHT |
| Game over (`menu_game_over_draw`) | NEW GAME / LOAD GAME, x 80..240 | `state.word` | jump | CROSS | UP / DOWN |
| Equip: slot list, magic list (`menu_equip_draw`) | 5 rows, x 24..296, y 44 + 36i (the magic list's filled rows) | `cursor` (scroll kept) | jump | CROSS | UP / DOWN x3 (scrolls at the ends) |
| Equip: an item list | one item at a time; the arrows at (24, 100), (160, 100); the item from (20, 40) | `list_index` | - | arrows LEFT / RIGHT; the item CROSS (equips) | LEFT / RIGHT |
| Equip info: slot grid (`menu_equip_info_draw`, 640) | the 21 slot rectangles; the page arrows | `cursor` 0..21 | jump (the loop's own sound) | CROSS; arrows R1 / L1 | L1 / R1 (pages) |
| Equip info: an item list | one item at a time; arrows at (16, 72), (300, 72); the pictures | `choice_index` | - | arrows LEFT / RIGHT; the pictures CROSS | LEFT / RIGHT |
| Equip info: ring magic grid | 6 x 2 cells 48 x 24 at (11 + 49c, 12 + 25r) | `choice_index` | jump | CROSS | LEFT / RIGHT |
| Arrange items, icons (`menu_arrange_icons_draw`, 640) | hand and bag grids, 4 x 5 cells each (only the grid shown beside the details) | `cursor` 0..39 | jump | CROSS (the move prompt; a click on the prompt confirms) | UP / DOWN x3 (scrolls at the ends); 5 or more waiting: L1 / L2 or R1 / R2 (5 rows of the cursor's side) |
| Arrange items, list (`menu_arrange_list_draw`, 640) | hand and bag lists, 11 rows, y 33 + 16i | `cursor`, `arrange_list_state.grid` | LEFT / RIGHT (the other list, a step), then a jump | CROSS, as above | UP / DOWN x3; 11 or more waiting: L1 / L2 or R1 / R2 (11 rows of the cursor's list) |
| Creature book grid (`menu_creature_book_draw`, 640) | 5 x 3 cells 96 x 48 at (48 + 112c, 32 + 56r), the kinds seen | `cursor` (scroll kept) | jump | CROSS (the entry) | UP / DOWN; 3 or more waiting: R1 / R2 (3 rows) |
| Creature book entry | the page arrows | page | - | R1 / L1 | L1 / R1 |
| Shops (`shop_draw`) | up to 5 rows, y 44 + 36i (x 24..296, the trades 50..268); the confirm's two buttons at y 206 | `cursor`; `confirm_choice` | jump | CROSS | UP / DOWN x3 |
| Memory card (`card_screen_draw`) | the two slots (y 108, 132); the file list, 3 rows x 32..288, y 74 + 48i; the YES / NO questions | `port`, `file_row`, `dialog_choice` | jump | CROSS | UP / DOWN |

Tested on the disc (`kbm_menu_mouse`): the main menu, the equip slot list, the options, the equip info slot grid
(640 wide), the area list; `kbm_menu_mouse_fast`: the speed (each hover's cursor there within 3 vblanks with no
row between, the arrange list's wheel pages, the volume slider's value in one click); `kbm_menu_mouse_back`: a press on one row let go on another confirms
nothing, a click far from the rows backs out to play, clicks inside the margin press nothing. The other rows follow the decomp's draw and input code and have not
been driven by a
disc test (they need items, Cunes, a shop visit, a memory card or a game over).

Where the mouse does nothing new, and why:
- **The button configuration waiting for a button** (after CROSS on an action; replays or no player menu only): the game binds the next button
  pressed, whatever it is. The mouse presses nothing there, not even CIRCLE; press the button on the keyboard or
  the pad.
- **The quick items** are part of play: the mouse turns the view there. The wheel (and R / T) choose (section 1);
  hover and clicks are play's (the left button is the right hand, which also chooses the next item).
- **Screens without the hook**: the pause screen (START), the memory card screens' messages (they wait for any
  button, with no picture of their own), dialogue and the front end (the title's NEW GAME / CONTINUE menu is
  another program with its own pad code). The left button is CROSS there as before, and the pointer is held as
  in play (free on the pause screen, which sets `lighting.paused`).
- **Wheel steps scroll a list only at its ends.** The game scrolls without moving the cursor only with its page
  keys, so a notch moves the cursor and the list follows at its ends; only a queue of a page or more takes the
  page key (L1 / L2, R1 / R2: never SQUARE with UP / DOWN, which would also toggle the arrange list's range).
- **The equip info screen** drops input for a frame or three after each move (its own debounce): a step it drops
  is pressed again.
- **Retail's own pressed-clear in the equip info and creature book entry draws** (they clear `pad_state.pressed`
  each frame) can drop a click that lands between the loop's read and the draw, as it can drop a pad press; click
  again.

## 5. The sticks

In play a controller's sticks are analog. `stick_controls` (F1 > Controls > Stick Controls; `--stick-controls`) picks
the layout:

| | `tank` (the default; Classic) | `twin` (Classic + Visuals, Remake) |
| --- | --- | --- |
| Left stick | walks and turns | walks and steps sideways |
| Right stick | looks up and down; sideways does nothing | turns and looks |

| Setting | Values | What |
| --- | --- | --- |
| `stick_turn_speed` | 100 .. 300 (100) | `twin`: the right stick's top speeds, in percent of the game's |
| `stick_invert_x` | 0, 1 (0) | `twin`: pushing the right stick left turns right |
| `stick_invert_y` | 0, 1 (0) | pushing the right stick up looks down |

They are general keys of `settings.ini`, not `[controls]`'.

- **The game's speeds.** A full push asks for the top speed a held button reaches this tick (`viewer.walk_speed_max`,
  `yaw_speed_max`, 32 for the look), so weight, slowness and paralysis count as ever; less of a push asks for less.
  The game turns at 32 a tick walking and 40 standing, told apart by the forward and back buttons, so the stick's
  walking is counted too.
- **The shape**, Holyland's and Verdite1's values: a round deadzone of 0.15, then straight for walking and to the power
  1.35 for the view. Tank's left stick has a deadzone of 0.3 on each axis and a turn to the power 2, so a thumb a
  little off straight ahead walks straight. The fraction of a unit a turn leaves over is kept for the next tick.
- **Easing.** Twin-stick's view has the stick's speed at once and stops when it is let go, as Holyland's. Tank's speeds
  up and slows down by the game's own step, as Verdite1's 3D. Walking has the stick's speed at once in both; let go,
  the game slows the player as it always has.
- **Diagonals.** `player_update_walk` scales each part of the velocity by its own share, which keeps two held buttons at
  the top speed but would bend a part-diagonal push towards the nearer axis. `port_stick_walk` gives it the velocity
  that comes out where the stick points.
- **With the buttons.** An axis the stick is not pushed along stays the buttons': the d-pad, L1 / R1, L2 / R2, the keys
  and the mouse all work beside the sticks.
- **Out of play** the left stick is the d-pad, past half its throw. One still pushed as play stops presses nothing until
  it is let go, so a menu opened while walking does not move its cursor. While the F1 menu is open the sticks rest.
- **How.** Three hooks run once the game's buttons have moved a speed and before it is used: `player_turn_speed`,
  `player_look_speed` and `player_walk_velocity`. `game/st_controls.c` gives each to `port/platform/sticks.c` and
  writes back what it returns.
- **Not taken over**: Holyland's Attack Tracking (enemies turn faster to match a raised turn speed), its modern button
  layouts, and Verdite1's look acceleration.

## 6. Determinism

What reaches the game can only be:
- pad 1's 16 buttons at each vblank (`port_controls_pad_buttons`, ORed with the gamepads' in
  `platform_pad_buttons`, read by LIBPAD's `port_pad_vblank`);
- whole yaw and pitch units at each `player_update_look`;
- the controller's sticks, as the three speeds of section 5.

The first two can be written in an `--input` script (comparison build):
- `<frame> press <BUTTON> <frames>` lines;
- `<frame> look <yaw> <pitch>` lines (the port's own). These are given at the first `player_update_look` at or
  after the frame, summed. Where they have been given is part of a save state.

With `--input` the keyboard, mouse and gamepads are ignored, as before; the sticks also rest with `--timing` and
`--state-out`. An `--input` script has no line for a stick. With no keyboard or mouse input the hook
adds nothing, so every state comparison matches.

The controls' host state (what is held, the movement waiting) is not in a save state. A state load drops it all
(`port_controls_state_loaded`).

## 7. Tests and tools

- `--kbm-events FILE` pushes synthetic SDL events into SDL's own queue at given vblanks, headless too, so they take
  the real event path. The lines are `<vblank> key down|up NAME`, `button down|up Mouse Left`, `pad down|up Pad y`
  (a controller's button), `motion DX DY`, `move X Y` (the pointer to a point of the window, as it moves free in a
  menu), `wheel up|down`, `focus lost|gained` and `axis leftx|lefty|rightx|righty VALUE` (a controller's axis,
  -32768 .. 32767, until its next line). Headless, `move` points are in a window of `--kbm-window WxH`
  (default 1280x720).
- `--kbm-log` prints one line per `player_update_look`: the vblank, the view's yaw and signed pitch, the position,
  `pad_state.held`, and the mouse's turn this tick. Each time the hands or their reserves change it also prints
  `[kbm] vblank V hands right R reserve RR left L reserve LR` (the item ids, 65535 for none).
- ctest `kbm_headless` (`cmake/kbm_check.cmake`, events in `tools/kbm/kbm_events.txt`):
  - W walks (UP held, x grows 3360 in 20 ticks);
  - 100 counts right turns 170 units at the next tick, and 50 counts up looks 85 up;
  - the Left arrow turns with the game's easing (10, 20, 30, 40 a tick);
  - the left button is TRIANGLE, and A is L1 (a step left);
  - three one-count moves turn 5 units (the carry);
  - a second run gives the identical log;
  - at a simulated 240 Hz the lead's picture at the mouse's vblank is already at 105.0 degrees (90 without).
- `st_sticks_test` (no disc): the sticks' deadzones, top speeds, easing and release, the carried fraction, and the
  direction and speed walked all round the stick once the game has evened out the diagonal.
- `sticks_tank`, `sticks_twin` (`cmake/sticks_check.cmake`, events in `tools/kbm/sticks_events.txt`): each layout's walk,
  step, turn and look to the unit, the look's limit, and the main menu opened with the stick pushed. `sticks_f1`
  (`tools/kbm/sticks_menu_events.txt`): the stick turns nothing while the F1 menu is open over a running game.
- `state_kbm` and `state_kbm_highfps`: save-state round trips across the same events (the loaded run replays them
  from the state's vblank).
- `kbm_menus` (events in `tools/kbm/menu_events.txt`; `--kbm-log` also prints the keyboard's pad bits and the
  mode each time they change, `[kbm] vblank V pad XXXX play|menu`): Tab opens the main menu, Space its area
  list; there D is R1 (the list shown), S is DOWN, A is L1; Escape goes back, where D is RIGHT again and S
  moves the cursor; Tab closes the menu and W walks. `state_kbm_menus`: a save-state round trip saved with the
  area list open.
- `kbm_swap` (`cmake/kbm_swap_check.cmake`, events in `tools/kbm/swap_events.txt`): a LONG SWORD put in the right
  reserve, a SMALL SHIELD in the left hand and a BUCKLER in its reserve (`--auto-key-test`'s `equip` steps), then
  R swaps the right hand, the wheel up swaps it back, T and the wheel down do the same for the left; R pressed 6
  vblanks after an attack swaps when the swing and the window are over, with no CROSS before; R in the main menu
  presses nothing.
- `st_control_schemes_test` (no disc): each keyboard scheme's defaults are section 1's table, no key or button is on
  two actions inside a scheme, the keyboard schemes give only keys and mouse buttons (Keyboard Only none of the
  mouse's) in at most two slots, the controller scheme only controller buttons, and the standard's points (E
  interacts with the mouse, Q / E turn and F interacts without it, magic on 1 / 2).
- `cinematic_keys` (`cmake/cinematic_check.cmake`, events in `tools/kbm/cinematic_events.txt`): the flight by its keys
  ([F1_MENU.md](F1_MENU.md), "Cinematic Camera").
- `controls_old_defaults` / `controls_scheme_kept` (`tools/state_tests/controls_old.ini`, `controls_scheme.ini`,
  `--print-settings 1`): a file from before the standard gets the new defaults where it had the old ones and keeps the
  player's own keys; a file with `scheme` is read as it is.
- `kbm_input_look` (comparison build): an `--input` script's `look` lines turn the view.
- `kbm_menu_mouse` (events in `tools/kbm/menu_mouse_events.txt`, the pointer in a 1280x720 window; `--kbm-log`
  prints `[mouse] vblank V screen S cursor C scroll S target T kind K at X Y` each time they change, each press
  the mouse makes, `jump (hover|click|slider) to T` as a jump is asked and `jumped at X Y` as it is done): hover moves the main menu's cursor down to row 4 and back up to row 1; a click beside the rows
  presses nothing; a click opens EQUIP; hover moves its slot list's cursor to row 2, then three wheel notches three
  entries (rows 3, 4, then scroll 1); right-click goes back; a click on OPTIONS from row 1 goes there and
  confirms; hover in the options; EQUIP INFO (640 wide) and hover over the helmet: the cursor goes 0 to 8 in one
  jump, by vblank 1802; the area list's arrows (R1, L1) and two wheel notches (scroll 2); play again after Tab.
  The hover to row 4 is drawn by vblank 402. `kbm_menu_mouse_off`: the same with `--menu-mouse 0`, where
  the click beside the rows is CROSS as before. `state_kbm_menu_mouse`: a save state round trip saved during the
  hover.
- `kbm_menu_mouse_fast` (`tools/kbm/menu_mouse_fast_events.txt`): the speed. Each hover's cursor is drawn on its
  row the vblank after the move, with no row between: the main menu's top row to its bottom row (by vblank 452)
  and back, the equip slot list's row 0 to row 4, ARRANGE ITEMS' list row 0 to row 10 (by vblank 1152) and back;
  a fast spin there (fifteen notches, three a vblank), 15 rows with one page move (L2, scroll 11), and
  fifteen back (L1, scroll 0); a click
  on the options' volume slider takes the row and the value (63 to 31) in one jump.
- `st_render_test` `test_menu_mouse_map`: window points in the screen's coordinates at 4:3, 16:9 (and a 4:3
  picture pillarboxed in it), a 16:9 picture letterboxed in a 4:3 window, a tall window, 21:9, and 640-wide pages.

## 8. Notes for later

- Recording a session to an `--input` script (presses and looks) would make playtest bugs replayable. Everything
  needed is in place: the pad bits per vblank and the hook's take per tick.
- The decomp hooks (`player_update_look`, decomp PR #32; `menu_page_flip`, branch `acranon/port-hooks-menu-pages`;
  `menu_screen`, decomp PR #36)
  are byte-identical to retail: the 43 hashes match decomp main's.
