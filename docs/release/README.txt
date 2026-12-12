Zeptar: Shadow Tower (PS1) as a native PC game
https://github.com/verdite-project/zeptar

No game data is included. You need your own disc image of Shadow Tower for North America (SLUS-00863): a .cue with its
.bin, a .bin or an .iso. A .chd can be turned into a .cue/.bin with chdman (chdman extractcd -i game.chd -o game.cue).

Start Zeptar with zeptar-launcher (the Start menu's Zeptar after the installer). The first time it asks for the disc:
drop the .cue on its window, click to find it, or type its path. The disc is read where it is; nothing is copied. Then
the game starts on its own setup (presets, controls, display). Later starts go straight into the game.

  zeptar-launcher --launcher   the launcher's page: play, change disc, open the data folder, update
  F1 in the game               the game's options

Settings, saves and the game's log (zeptar.log) are in the data folder: %APPDATA%\zeptar on Windows,
~/.local/share/zeptar on Linux. If the game stops with an error, the launcher shows the end of the log; please send
the log with what you were doing.

The launcher looks for a newer release on GitHub while you play and offers it at the next start. It installs only a
release signed with the project's key, and keeps your settings and saves.

zeptar.exe also runs on its own: zeptar --disc PATH, or plain zeptar once the launcher has remembered the disc.
The licences of everything in the package are in licenses/.
