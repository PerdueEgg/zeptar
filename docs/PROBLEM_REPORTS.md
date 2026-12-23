# Problem reports

Ported from Citadel's (`docs/PROBLEM_REPORTS.md` there), itself Holyland's. **Create Report** saves a report file and
opens the repository's issue form in the browser, filled in, with the folder that holds the report. A link can fill in
an issue's text but cannot attach a file, so the player drags the zip into the form, whose "Report file (.zip)" box is
required. The game sends nothing.

Where it is: the player menu (F1), **Report a Problem** > **Create Report**, the section after the Guide (Cheats, when
unlocked, and Quit come after it). The name is Citadel's; Holyland says "Report an Issue". `--report-at VBLANK[,quick]` makes one
at that vblank (with the newest quick save given `quick`).

Code: `port/include/port/problem_report.h`; `port/report/` (`problem_report.cpp` the game's flow and facts,
`report_host.c` what it reads of the port's C side, and Holyland's parts as Citadel has them: `pc_facts.cpp` the PC,
`report_bundle.cpp` the files on their way into the zip, `report_text.cpp` redaction and the link, `zip_archive.cpp`
the zip). The form: `.github/ISSUE_TEMPLATE/report.yml` (GitHub reads it from the default branch only).

## What happens

On the main thread, when the row is chosen: the facts are taken, the zip written into
`<data folder>/reports/zeptar-report-<time>.zip` (a few MB at most, stored: Zeptar has no deflate, and GitHub takes
25 MB), the form's link made, and the form and the folder opened (`SDL_OpenURL`). The screen's message line and the
row's help say where the zip is.

## The form

The link fills in, by the boxes' ids (`report::issue_url`), **Where in the game** ("SHADOW TOWER (area 0), at 262144,
267712, 258048, heading 3072. HP 752/752, MP 550/550", or "Not in play", from `st_quick_where`, the quick save's own
facts) and **Details** (the zip's name, `system.txt` and the run's facts). The same texts go in a plain issue's body
too, for when the form is not on the default branch. The link is cut to 8000 bytes.

## What the zip holds

| File | What |
|---|---|
| `README.txt` | what is in it |
| `system.txt` | the build (version, commit, optimized or not, compiler), the system, CPU, memory (the PC's and the game's), the GPU and its driver, SDL and its video and audio drivers, each display, the window, controllers, free disk space |
| `game.txt` | where in the game, the vblanks, the disc file's name, the save slot, whether the launcher started it, a newer release, where the log came from; and what the report could not take |
| `settings.ini` | the settings file as it is (picture, sound, keys, mouse) |
| `environment.txt` | the command line and the variables that change the game, SDL, the Vulkan loader or a GPU driver (`ST_`, `ZEPTAR_`, `SDL_`, `VK_`, `MESA_`, ...) |
| `logs/game.log` | this run's log: its first 300 lines and its last 3 MB (below) |
| `logs/previous.log` | under the launcher, the run before's (`zeptar.prev.log`): its first 100 lines and last 512 KB |
| `saves/` | only with **Include Quick Save** (off at each start): the current slot's newest quick save (`qN.stquick`) and its map (`qN.stamap`); not the exact state (`.ststate`, megabytes, and this build's only) |

No screenshot: the menu covers the game when the row is chosen, and the form asks for the player's own.

**The log**, the first of these there is:
1. the file the game's output goes to, when it is a file: a shell's or a .bat's redirect (`zeptar.exe ... > zeptar.log
   2>&1`), found from the output's own handle (`GetFinalPathNameByHandleW` on Windows, `/proc/self/fd/2` on Linux);
2. under the launcher (`ZEPTAR_LAUNCHER=1`, the output a pipe), the launcher's `zeptar.log` in the data folder;
3. else the port's own lines kept in memory (`port_vlog`, `port/platform/host.c`: the run's first 16 KB and its last
   256 KB). The lines printed straight to stderr (some of the renderers' and the system's) are not among them, and
   `game.txt` says so.

## Privacy

Reports are posted on a public issue. Every text in the zip and the link goes through `report::redact`: the home
folder (either slash on Windows) becomes `~`, the user's name `<user>` and the computer's name `<computer>` (a
system's default name such as Fedora's `fedora` is left), e-mail addresses `<e-mail>`. The quick save holds the
player's character; the row's help says so, and it is in only when asked for.

## Testing

- `ZEPTAR_REPORT_NO_OPEN=1`, or headless: nothing is opened; the link goes to `<zip>.url.txt`.
- `st_report_test` (`port/report/tests/test_report.cpp`): redaction (this PC's own home folder and user name too), the
  link and its cutting, a log's start and end, a zip read back, a bundle's redaction and saves budget; and the update
  notice's logic (docs/LAUNCHER.md, "Updates").
- `report_zip` (`cmake/report_check.cmake`, needs the disc): three headless reports with a data folder under the home
  folder named after the user: the log from memory with the quick save (F2 first), the output sent to a file, and as
  the launcher starts it (a made-up `zeptar.log` and `zeptar.prev.log`); each zip's files, `game.txt`'s place and log
  source, the link to the form, and no user name or home folder in any text of the zip or in the link.
