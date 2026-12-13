// The Load and Save screens (docs/SAVE_STATES.md, "Save slots"; port/include/port/saves.h): the port's screens in place
// of the memory card's, drawn in the player menu's window (port/ui/player_menu.h) with its look, while the game waits
// inside card_screen_run (game/st_saves.c).
//
//   Load (the title's CONTINUE, the pause menu's LOAD DATA, the game over's load): the save slots down the left
//   (every slot with a folder, and the current one; scrolling, no limit), the chosen slot's saves in the middle (its
//   three quick saves newest first, then its manual saves newest first), the focused save's picture and figures on
//   the right. Loading a quick save uses its exact state when this build took it, else its image (F4's rule).
//   Save (a save point, the save prompt): the current slot's manual saves, "Save as new" first; writing over one asks
//   first.
//
// Keys: Up / Down move, Left / Right between the slots and the saves (Load), Enter / Cross chooses, Escape / Circle
// backs out (the game's own cancel), Q / E or L1 / R1 the slot before / after (Load), Delete / Square deletes the save
// (or, on the slots, the slot) after a warning that it is for good, R / Triangle renames the slot (typed on the
// keyboard: Enter keeps, Escape cancels; an empty name is the automatic "Slot N"). The mouse: over a row focuses it, a
// click chooses it (a slot: shows it), a right click backs out, the wheel scrolls; the prompts along the bottom can be
// clicked. The game's menu sounds follow (the model's cues).
#ifndef PORT_UI_SAVE_SCREEN_H
#define PORT_UI_SAVE_SCREEN_H

#include <string>
#include <vector>

#include "menu_model.h"

extern "C" {
#include "../platform/saves.h"
}

union SDL_Event;

namespace player_menu {

class SaveScreen {
public:
    // the screen as the game opens it: save (the Save screen) or load; the lists read from the files
    void open(bool save);
    bool save() const {
        return save_;
    }
    // (once a choice is handed to the host the screen waits for the game to take it: no more input)
    bool chosen() const {
        return chosen_;
    }

    // ---- Input ----
    void press(MenuInput input);
    // the keys the screen has of its own (R: rename) and, while renaming, the typing; true when taken
    bool key(const SDL_Event &event);
    void rename_start();
    // the pointer: over a slot or a row (focus), a click on one (data-slot-index / data-row), on a dialog's choice
    // (data-choice), on a prompt (data-action: delete, rename, back, choose)
    void point_at_row(int row);
    void click_slot(int index);
    void click_row(int row);
    void click_choice(int choice);
    void click_action(const std::string &action);
    MenuCue take_cue();

    // ---- The page, as RML ----
    std::string heading_rml() const;
    std::string side_rml() const;
    std::string rows_rml() const;
    std::string help_rml() const;
    std::string dialog_rml() const;
    std::string status_rml() const;
    // the keys along the bottom: pad for the controller's pictures, else the keyboard's
    std::string prompts_rml(bool pad) const;
    bool dialog_open() const {
        return dialog_ != Dialog::none;
    }
    int focused_row() const {
        return column_ == 1 ? row_ : -1;
    }
    int focused_slot() const {
        return slot_;
    }
    // a line for the log after each input (tests: --kbm-events)
    std::string describe() const;

private:
    enum class Dialog { none, overwrite, delete_save, delete_slot, rename };
    struct Slot {
        int slot = 0;
        std::string name;
        bool exists = false;
        int saves = 0;
        PortSaveEntry newest{}; // (saves > 0)
    };

    void read_slots(int keep_slot);
    void read_saves();
    int row_count() const; // the rows that can be focused (Save: "Save as new" first)
    const PortSaveEntry *entry_at(int row) const;
    void choose_row();
    void confirm_dialog(bool yes);
    void select_slot(int index);

    bool save_ = false;
    bool chosen_ = false;
    std::vector<Slot> slots_;
    std::vector<PortSaveEntry> saves_;
    int slot_ = 0;   // the slot shown (an index into slots_)
    int column_ = 1; // (Load) 0 the slots, 1 the saves
    int row_ = 0;    // the focused row (-1 none)
    Dialog dialog_ = Dialog::none;
    int dialog_choice_ = 1; // 0 yes, 1 no (no first: nothing is lost by a quick Enter)
    std::string typed_;     // (rename) the name being typed
    std::string status_;    // a line after something that could not be done
    MenuCue cue_ = MenuCue::none;
};

} // namespace player_menu

#endif
