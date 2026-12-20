// The view behind the setup's Lighting page when the game shows none of its own (docs/PRESETS.md "The lighting
// preview"): the scene at one spot of the game, made from the player's own disc by a hidden run of this program
// (port/platform/setup_preview_child.h) and drawn by the renderer with whatever the settings are now. The player's
// own game is never touched: the run is a process of its own. Main thread; a thread of its own reads the run's output.
#ifndef PORT_UI_SETUP_PREVIEW_H
#define PORT_UI_SETUP_PREVIEW_H

namespace player_menu {

enum class PreviewState {
    none,    // not asked for
    loading, // the hidden run is under way
    ready,   // the scene is there
    failed,  // no scene: the run could not start, or ended without one
};

// the hidden run starts, when there is none yet
void preview_start();
// the run ended (killed if it still goes), the scene let go of
void preview_stop();
// what there is now
PreviewState preview_state();
// the same, once the run is through (headless: its pictures do not wait)
PreviewState preview_wait();
// pictures show the scene (when ready) in place of the game's own, or the game's again
void preview_show(bool on);

// --setup-preview-test loading|fail: the preview never comes, or its run fails (tests); false: neither
bool preview_test(const char *how);

} // namespace player_menu

#endif
