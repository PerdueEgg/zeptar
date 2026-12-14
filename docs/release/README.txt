Zeptar: a native PC port of Shadow Tower (PlayStation)
https://github.com/verdite-project/zeptar

This is a preview release: expect bugs, and settings and keys that change before 1.0.

YOU NEED YOUR OWN DISC IMAGE
  No game data is included. You need a disc image of Shadow Tower for North America (SLUS-00863): a .cue with its
  .bin, a .bin or an .iso. Convert a .chd with: chdman extractcd -i game.chd -o game.cue

FIRST START
  1. Start zeptar-launcher (Zeptar in the Start menu after the installer; the AppImage runs it directly).
  2. Choose your disc image: drop the .cue on the window, click to browse, or type the path. It is read in place,
     never copied.
  3. The game opens Setup. Choose a preset (Classic, Classic + Visuals or Remake), check Controls and Display, then
     Finish. Later starts go straight into the game.

KEYS
  F1                 Options (all settings; Key Bindings to rebind; can run Setup again)
  W A S D, Q E       Move and strafe, turn (or use the mouse)
  Space, Left Ctrl   Right hand (attack), left hand (or the mouse buttons)
  F                  Interact, confirm
  Escape, Tab        Cancel, game menu
  F2, F4             Quick save, quick load
  M, I               Map, stats panels (when turned on in F1)
  `  (hold)          Fast forward
  F11, Alt+Enter     Fullscreen
  A controller works too: Cross confirms, Start pauses, L3 + R3 opens Options.
  Full list: https://github.com/verdite-project/zeptar/blob/main/docs/CONTROLS.md

SAVES AND SETTINGS
  Settings, saves and the log (zeptar.log) are in the data folder:
    Windows  %APPDATA%\zeptar
    Linux    ~/.local/share/zeptar
  zeptar-launcher --launcher opens the launcher's home page: Play, change the disc, open the data folder, update.

UPDATES
  The launcher checks GitHub for a newer release while you play and offers it at the next start; F1 > Updates also
  shows it. Updating keeps your settings and saves. Only releases signed with the project's key are installed.

REPORTING A PROBLEM
  F1 > Report a Problem > Make a Report saves a zip and opens a GitHub issue form. Attach the zip and describe what
  happened. If the game closes with an error, the launcher shows the end of the log.

RUNNING THE GAME WITHOUT THE LAUNCHER
  zeptar --disc PATH, or plain zeptar once the launcher has remembered the disc.

LICENSE
  Zeptar and the decompilation it is built from are MIT-licensed. Neither grants any rights to FromSoftware's game or
  Sony's libraries. The licenses of everything in this package are in licenses/.
