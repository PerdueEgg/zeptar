// The Load and Save screens (port/ui/save_screen.h)
#include "save_screen.h"

#include "key_caps.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string_view>

extern "C" {
#include "../platform/save_slots.h"
void port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
const char *automap_area_name(int area);
const char *automap_area_world(int area);
}

namespace player_menu {

namespace {

constexpr int list_max = 512; // saves read for one slot (quick and manual)
constexpr int slots_max = 1000;

void escaped(std::string &out, std::string_view text) {
    for (char c : text) {
        switch (c) {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '"':
            out += "&quot;";
            break;
        default:
            out += c;
        }
    }
}

std::string esc(std::string_view text) {
    std::string out;
    escaped(out, text);
    return out;
}

std::string attr(const char *name, int value) {
    return std::string(" ") + name + "=\"" + std::to_string(value) + "\"";
}

// 3:12:40
std::string play_time(int seconds) {
    char text[32];
    seconds = std::max(seconds, 0);
    std::snprintf(text, sizeof text, "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
    return text;
}

// "Today 21:14", "Yesterday 21:14", "2026-12-10 23:55"
std::string when(int64_t t) {
    time_t at = time_t(t), now = std::time(nullptr);
    struct tm a {}, n {};
    if (std::tm *p = std::localtime(&at)) {
        a = *p;
    }
    if (std::tm *p = std::localtime(&now)) {
        n = *p;
    }
    char text[48];
    if (a.tm_year == n.tm_year && a.tm_yday == n.tm_yday) {
        std::strftime(text, sizeof text, "Today %H:%M", &a);
    } else if ((a.tm_year == n.tm_year && a.tm_yday + 1 == n.tm_yday) ||
               (a.tm_year + 1 == n.tm_year && n.tm_yday == 0 && a.tm_mon == 11 && a.tm_mday == 31)) {
        std::strftime(text, sizeof text, "Yesterday %H:%M", &a);
    } else {
        std::strftime(text, sizeof text, "%Y-%m-%d %H:%M", &a);
    }
    return text;
}

std::string area_line(int area) {
    std::string out = automap_area_name(area);
    if (const char *world = automap_area_world(area)) {
        out += std::string("  (") + world + ")";
    }
    return out;
}

std::string kind_name(const PortSaveEntry &e) {
    if (e.kind == SAVE_KIND_QUICK) {
        return "QUICK";
    }
    return "SAVE " + std::to_string(e.number);
}

// a thumbnail file's size (its header): false when it does not read
bool thumb_size(const char *path, int &w, int &h) {
    unsigned char head[16];
    FILE *f = std::fopen(path, "rb");
    if (f == nullptr) {
        return false;
    }
    bool ok = std::fread(head, sizeof head, 1, f) == 1 && std::memcmp(head, "STTHUMB", 7) == 0;
    std::fclose(f);
    if (ok) {
        w = head[8] | head[9] << 8;
        h = head[10] | head[11] << 8;
    }
    return ok && w > 0 && h > 0;
}

// the save's picture fitted into a box of box_w x box_h dp (its own shape, centred), or a dark box when it has none
std::string thumb_rml(const PortSaveEntry &e, float box_w, float box_h, const char *cls) {
    int w = 0, h = 0;
    char style[200];
    if (e.thumb[0] != 0 && thumb_size(e.thumb, w, h)) {
        float scale = std::min(box_w / float(w), box_h / float(h));
        float dw = float(w) * scale, dh = float(h) * scale;
        std::snprintf(style, sizeof style, "width: %.1fdp; height: %.1fdp; margin-left: %.1fdp; margin-top: %.1fdp;",
                      double(dw), double(dh), double((box_w - dw) / 2), double((box_h - dh) / 2));
        // (the time in the name: a save written over in this place shows its new picture, not RmlUi's kept one)
        return std::string("<thumbbox class=\"") + cls + "\"><img src=\"save-thumb:" + std::to_string(e.time) + "|" +
               esc(e.thumb) + "\" style=\"" + style + "\"/></thumbbox>";
    }
    return std::string("<thumbbox class=\"") + cls + " none\"><nothumb>NO PICTURE</nothumb></thumbbox>";
}

std::string prompt(std::initializer_list<const char *> keys, std::initializer_list<const char *> pad, bool use_pad,
                   const char *what, const char *action);

} // namespace

// ---- The lists ----------------------------------------------------------------------------------------------------
void SaveScreen::read_slots(int keep_slot) {
    std::vector<int> numbers(slots_max);
    int n = port_save_slot_list(numbers.data(), slots_max);
    numbers.resize(size_t(n));
    int current = port_save_slot();
    if (std::find(numbers.begin(), numbers.end(), current) == numbers.end()) {
        numbers.push_back(current); // (the current slot, even before anything is saved in it)
        std::sort(numbers.begin(), numbers.end());
    }
    slots_.clear();
    std::vector<PortSaveEntry> list(list_max);
    for (int number : numbers) {
        Slot s;
        s.slot = number;
        char name[128];
        port_save_slot_name(number, name, sizeof name);
        s.name = name;
        s.exists = port_save_slot_used(number) != 0;
        s.saves = port_saves_list(number, 1, !save_, list.data(), list_max);
        for (int i = 0; i < s.saves; i++) {
            if (i == 0 || list[size_t(i)].time > s.newest.time) {
                s.newest = list[size_t(i)];
            }
        }
        slots_.push_back(s);
    }
    slot_ = 0;
    for (size_t i = 0; i < slots_.size(); i++) {
        if (slots_[i].slot == keep_slot) {
            slot_ = int(i);
        }
    }
}

void SaveScreen::read_saves() {
    saves_.assign(list_max, PortSaveEntry{});
    int n = slots_.empty() ? 0 : port_saves_list(slots_[size_t(slot_)].slot, !save_, 1, saves_.data(), list_max);
    saves_.resize(size_t(n));
    row_ = std::min(row_, row_count() - 1);
    if (row_ < 0 && row_count() > 0) {
        row_ = 0;
    }
}

int SaveScreen::row_count() const {
    return int(saves_.size()) + (save_ ? 1 : 0);
}

const PortSaveEntry *SaveScreen::entry_at(int row) const {
    int i = save_ ? row - 1 : row;
    return i >= 0 && i < int(saves_.size()) ? &saves_[size_t(i)] : nullptr;
}

void SaveScreen::open(bool save) {
    save_ = save;
    chosen_ = false;
    dialog_ = Dialog::none;
    typed_.clear();
    status_.clear();
    cue_ = MenuCue::none;
    read_slots(port_save_slot());
    row_ = 0;
    read_saves();
    // (Load) on the saves when the current slot has some, else on the slots; (Save) on Save as new
    column_ = save_ || !saves_.empty() ? 1 : 0;
    port_log("[saves] screen: %s, slot %d, %d slots, %d saves\n", save_ ? "Save" : "Load",
             slots_.empty() ? 0 : slots_[size_t(slot_)].slot, int(slots_.size()), int(saves_.size()));
}

void SaveScreen::select_slot(int index) {
    if (index < 0 || index >= int(slots_.size()) || index == slot_) {
        return;
    }
    slot_ = index;
    row_ = 0;
    read_saves();
    cue_ = MenuCue::move;
}

// ---- Input --------------------------------------------------------------------------------------------------------
void SaveScreen::choose_row() {
    if (chosen_) {
        return;
    }
    if (save_ && row_ == 0) {
        chosen_ = true;
        cue_ = MenuCue::confirm;
        port_saves_choose(nullptr); // (save as new)
        return;
    }
    const PortSaveEntry *e = entry_at(row_);
    if (e == nullptr) {
        cue_ = MenuCue::refused;
        return;
    }
    if (save_) {
        dialog_ = Dialog::overwrite;
        dialog_choice_ = 1;
        cue_ = MenuCue::confirm;
        return;
    }
    chosen_ = true;
    cue_ = MenuCue::confirm;
    port_saves_choose(e);
}

void SaveScreen::confirm_dialog(bool yes) {
    Dialog was = dialog_;
    dialog_ = Dialog::none;
    if (!yes) {
        cue_ = MenuCue::back;
        return;
    }
    cue_ = MenuCue::confirm;
    if (was == Dialog::overwrite) {
        if (const PortSaveEntry *e = entry_at(row_)) {
            chosen_ = true;
            port_saves_choose(e);
        }
    } else if (was == Dialog::delete_save) {
        if (const PortSaveEntry *e = entry_at(row_)) {
            PortSaveEntry gone = *e;
            if (port_saves_delete(&gone) != 0) {
                status_ = "That save could not be deleted";
            }
            int keep = slots_[size_t(slot_)].slot;
            read_slots(keep);
            read_saves();
        }
    } else if (was == Dialog::delete_slot && !slots_.empty()) {
        int gone = slots_[size_t(slot_)].slot;
        if (port_save_slot_delete(gone) != 0) {
            status_ = "Not all of that slot could be deleted";
        }
        int keep = slot_ > 0 ? slots_[size_t(slot_ - 1)].slot : port_save_slot();
        read_slots(keep);
        row_ = 0;
        read_saves();
    }
}

void SaveScreen::rename_start() {
    if (slots_.empty() || chosen_) {
        return;
    }
    dialog_ = Dialog::rename;
    // (an automatic name starts the typing empty: a name typed over it, not after it)
    const Slot &s = slots_[size_t(slot_)];
    typed_ = s.name == "Slot " + std::to_string(s.slot) ? std::string() : s.name;
    cue_ = MenuCue::confirm;
}

void SaveScreen::press(MenuInput input) {
    if (chosen_) {
        return;
    }
    if (dialog_ == Dialog::rename) {
        if (input == MenuInput::back) {
            dialog_ = Dialog::none;
            cue_ = MenuCue::back;
        } else if (input == MenuInput::confirm) {
            int slot = slots_[size_t(slot_)].slot;
            if (port_save_slot_rename(slot, typed_.c_str()) != 0) {
                status_ = "The name could not be written";
            }
            dialog_ = Dialog::none;
            cue_ = MenuCue::confirm;
            read_slots(slot);
        }
        return;
    }
    if (dialog_ != Dialog::none) {
        switch (input) {
        case MenuInput::left:
        case MenuInput::right:
        case MenuInput::up:
        case MenuInput::down:
            dialog_choice_ = 1 - dialog_choice_;
            cue_ = MenuCue::move;
            break;
        case MenuInput::confirm:
            confirm_dialog(dialog_choice_ == 0);
            break;
        case MenuInput::back:
            confirm_dialog(false);
            break;
        default:
            break;
        }
        return;
    }
    status_.clear();
    switch (input) {
    case MenuInput::up:
    case MenuInput::down: {
        int step = input == MenuInput::up ? -1 : 1;
        if (!save_ && column_ == 0) {
            int to = slot_ + step;
            if (to >= 0 && to < int(slots_.size())) {
                select_slot(to);
            }
        } else {
            int to = row_ + step;
            if (to >= 0 && to < row_count()) {
                row_ = to;
                cue_ = MenuCue::move;
            }
        }
        break;
    }
    case MenuInput::left:
        if (!save_ && column_ == 1) {
            column_ = 0;
            cue_ = MenuCue::move;
        }
        break;
    case MenuInput::right:
        if (!save_ && column_ == 0 && row_count() > 0) {
            column_ = 1;
            row_ = std::max(row_, 0);
            cue_ = MenuCue::move;
        }
        break;
    case MenuInput::previous_section:
    case MenuInput::next_section:
        if (!save_) {
            select_slot(slot_ + (input == MenuInput::next_section ? 1 : -1));
        }
        break;
    case MenuInput::confirm:
        if (!save_ && column_ == 0) {
            if (row_count() > 0) {
                column_ = 1;
                row_ = 0;
                cue_ = MenuCue::confirm;
            } else {
                cue_ = MenuCue::refused;
            }
        } else {
            choose_row();
        }
        break;
    case MenuInput::back:
        chosen_ = true;
        cue_ = MenuCue::back;
        port_saves_back();
        break;
    case MenuInput::clear:
        if (!save_ && column_ == 0) {
            if (!slots_.empty() && slots_[size_t(slot_)].exists) {
                dialog_ = Dialog::delete_slot;
                dialog_choice_ = 1;
                cue_ = MenuCue::confirm;
            } else {
                cue_ = MenuCue::refused;
            }
        } else if (entry_at(row_) != nullptr) {
            dialog_ = Dialog::delete_save;
            dialog_choice_ = 1;
            cue_ = MenuCue::confirm;
        } else {
            cue_ = MenuCue::refused;
        }
        break;
    }
}

bool SaveScreen::key(const SDL_Event &e) {
    if (e.type != SDL_EVENT_KEY_DOWN || chosen_) {
        return false;
    }
    if (dialog_ != Dialog::rename) {
        if (e.key.scancode == SDL_SCANCODE_R && dialog_ == Dialog::none) {
            rename_start();
            return true;
        }
        return false;
    }
    // typing the slot's name: Enter keeps it, Escape cancels (press), Backspace takes the last character back
    SDL_Keycode k = e.key.key;
    if (e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_KP_ENTER) {
        press(MenuInput::confirm);
    } else if (e.key.scancode == SDL_SCANCODE_ESCAPE) {
        press(MenuInput::back);
    } else if (e.key.scancode == SDL_SCANCODE_BACKSPACE) {
        if (!typed_.empty()) {
            typed_.pop_back();
            cue_ = MenuCue::move;
        }
    } else if (typed_.size() < 40 && k >= 32 && k < 127) {
        // (the key's character on the player's layout; Shift for capitals and the shifted signs of a US keyboard)
        char c = char(k);
        bool shift = (e.key.mod & SDL_KMOD_SHIFT) != 0, caps = (e.key.mod & SDL_KMOD_CAPS) != 0;
        if (c >= 'a' && c <= 'z' && shift != caps) {
            c = char(c - 'a' + 'A');
        } else if (shift) {
            static const char plain[] = "1234567890-=[];',./", shifted[] = "!@#$%^&*()_+{}:\"<>?";
            if (const char *at = std::strchr(plain, c)) {
                c = shifted[at - plain];
            }
        }
        typed_ += c;
        cue_ = MenuCue::move;
    }
    return true; // (every key while typing)
}

void SaveScreen::point_at_row(int row) {
    if (chosen_ || dialog_ != Dialog::none || row < 0 || row >= row_count()) {
        return;
    }
    if (column_ != 1 || row != row_) {
        column_ = 1;
        row_ = row;
    }
}

void SaveScreen::click_slot(int index) {
    if (chosen_ || dialog_ != Dialog::none) {
        return;
    }
    if (index == slot_) {
        column_ = 0;
        return;
    }
    select_slot(index);
    column_ = 0;
}

void SaveScreen::click_row(int row) {
    if (chosen_ || dialog_ != Dialog::none || row < 0 || row >= row_count()) {
        return;
    }
    column_ = 1;
    row_ = row;
    choose_row();
}

void SaveScreen::click_choice(int choice) {
    if (dialog_ == Dialog::none || dialog_ == Dialog::rename) {
        return;
    }
    dialog_choice_ = choice;
    confirm_dialog(choice == 0);
}

void SaveScreen::click_action(const std::string &action) {
    if (action == "back") {
        press(MenuInput::back);
    } else if (action == "delete") {
        press(MenuInput::clear);
    } else if (action == "rename") {
        rename_start();
    } else if (action == "choose") {
        press(MenuInput::confirm);
    } else if (action == "slot-prev") {
        press(MenuInput::previous_section);
    } else if (action == "slot-next") {
        press(MenuInput::next_section);
    }
}

MenuCue SaveScreen::take_cue() {
    MenuCue c = cue_;
    cue_ = MenuCue::none;
    return c;
}

std::string SaveScreen::describe() const {
    char text[1400];
    const PortSaveEntry *e = column_ == 1 ? entry_at(row_) : nullptr;
    const char *dialogs[] = {"", ", asking to write over", ", asking to delete the save", ", asking to delete the slot",
                             ", renaming"};
    std::snprintf(text, sizeof text, "%s screen: slot %d, %s, row %d (%s)%s%s", save_ ? "Save" : "Load",
                  slots_.empty() ? 0 : slots_[size_t(slot_)].slot, column_ == 0 && !save_ ? "on the slots" : "on the saves",
                  row_, e != nullptr ? e->path : save_ && row_ == 0 ? "save as new" : "none", dialogs[int(dialog_)],
                  dialog_ == Dialog::rename ? (" \"" + typed_ + "\"").c_str() : "");
    return text;
}

// ---- The page ----------------------------------------------------------------------------------------------------
std::string SaveScreen::heading_rml() const {
    if (slots_.empty()) {
        return "";
    }
    const Slot &s = slots_[size_t(slot_)];
    return esc(s.name);
}

std::string SaveScreen::side_rml() const {
    std::string out;
    if (save_) {
        // (the Save screen: the slot it saves in, not a list)
        if (!slots_.empty()) {
            const Slot &s = slots_[size_t(slot_)];
            out += "<slotrow class=\"lit fixed\"><lens/><sname>" + esc(s.name) + "</sname><sub>";
            out += s.saves > 0 ? std::to_string(s.saves) + (s.saves == 1 ? " save" : " saves") : std::string("No saves");
            out += "</sub></slotrow>";
            out += "<sidenote>Saves go to this slot. Another slot: CONTINUE on the title, or a new game.</sidenote>";
        }
        return out;
    }
    for (size_t i = 0; i < slots_.size(); i++) {
        const Slot &s = slots_[i];
        bool lit = int(i) == slot_;
        out += "<slotrow id=\"slot-" + std::to_string(i) + "\"" + attr("data-slot-index", int(i)) + " class=\"";
        out += lit ? (column_ == 0 ? "lit focused " : "lit ") : "";
        out += s.slot == port_save_slot() ? "current" : "";
        out += "\"><lens/><sname>" + esc(s.name) + "</sname><sub>";
        if (s.saves > 0) {
            out += esc(automap_area_name(s.newest.facts.area)) + "<br/><f>SP " + std::to_string(s.newest.facts.sp_total) +
                   "</f>" + play_time(s.newest.facts.play_seconds);
        } else {
            out += "(empty)";
        }
        out += "</sub></slotrow>";
    }
    return out;
}

std::string SaveScreen::rows_rml() const {
    std::string out;
    if (save_) {
        bool focused = row_ == 0;
        out += "<row id=\"row-0\"" + attr("data-row", 0) + " class=\"save new" + (focused ? " focused" : "") + "\">";
        out += focused ? "<glow/>" : "";
        out += "<thumbbox class=\"small none\"><plus>+</plus></thumbbox><st1><tag>SAVE AS NEW</tag></st1>";
        out += "<st2>A new save in this slot, kept beside the others</st2></row>";
        if (!saves_.empty()) {
            out += "<heading>SAVES</heading>";
        }
    } else if (slots_.empty() || saves_.empty()) {
        out += "<note>Nothing is saved in this slot yet.</note>";
        return out;
    }
    bool quick_heading = false, manual_heading = false;
    for (int r = save_ ? 1 : 0; r < row_count(); r++) {
        const PortSaveEntry &e = *entry_at(r);
        if (!save_ && e.kind == SAVE_KIND_QUICK && !quick_heading) {
            out += "<heading class=\"first\">QUICK SAVES</heading>";
            quick_heading = true;
        }
        if (!save_ && e.kind == SAVE_KIND_MANUAL && !manual_heading) {
            out += std::string("<heading") + (quick_heading ? "" : " class=\"first\"") + ">SAVES</heading>";
            manual_heading = true;
        }
        bool focused = column_ == 1 && r == row_;
        out += "<row id=\"row-" + std::to_string(r) + "\"" + attr("data-row", r) + " class=\"save" +
               (focused ? " focused" : "") + "\">";
        out += focused ? "<glow/>" : "";
        out += thumb_rml(e, 48.0f, 27.0f, "small");
        out += "<st1><tag class=\"" + std::string(e.kind == SAVE_KIND_QUICK ? "quick" : "manual") + "\">" +
               kind_name(e) + "</tag>" + esc(area_line(e.facts.area)) + "</st1><when>" + esc(when(e.time)) + "</when>";
        char hp[48], mp[48];
        std::snprintf(hp, sizeof hp, "HP %d/%d", e.facts.hp, e.max_hp);
        std::snprintf(mp, sizeof mp, "MP %d/%d", e.facts.mp, e.max_mp);
        out += "<st2><f>SP " + std::to_string(e.facts.sp_total) + "</f><f>" + play_time(e.facts.play_seconds) +
               "</f><f>" + hp + "</f><f>" + mp + "</f><f>Kills " + std::to_string(e.facts.kills) + "</f><f>Items " +
               std::to_string(e.facts.items) + "</f></st2></row>";
    }
    return out;
}

std::string SaveScreen::help_rml() const {
    std::string out;
    if (slots_.empty()) {
        return out;
    }
    const Slot &s = slots_[size_t(slot_)];
    const PortSaveEntry *e = entry_at(row_);
    if (!save_ && column_ == 0) {
        out += "<h>" + esc(s.name) + "</h>";
        if (s.saves > 0) {
            out += thumb_rml(s.newest, 140.0f, 79.0f, "big");
            out += "<p>" + std::to_string(s.saves) + (s.saves == 1 ? " save" : " saves") + ". The newest: " +
                   esc(area_line(s.newest.facts.area)) + ", " + esc(when(s.newest.time)) + ".</p>";
        } else {
            out += "<p>Nothing is saved in this slot yet.</p>";
        }
        out += std::string("<p class=\"keys\">") + (s.slot == port_save_slot() ? "The slot you play in. " : "") +
               "Choose a save on the right to go on from it; that slot becomes the one you play in.</p>";
        return out;
    }
    if (save_ && row_ == 0) {
        out += "<h>Save as new</h><p>Saves where you stand as a new save in " + esc(s.name) +
               ". Every save is kept until you delete it.</p>";
        return out;
    }
    if (e == nullptr) {
        return out;
    }
    out += "<h>" + esc(automap_area_name(e->facts.area)) + "</h>";
    out += thumb_rml(*e, 140.0f, 79.0f, "big");
    if (const char *world = automap_area_world(e->facts.area)) {
        out += "<p class=\"world\">" + esc(world) + "</p>";
    }
    out += "<facts>";
    auto fact = [&out](const char *name, const std::string &value) {
        out += "<fact><fn>" + std::string(name) + "</fn><fv>" + esc(value) + "</fv></fact>";
    };
    fact("Saved", when(e->time));
    fact("Play time", play_time(e->facts.play_seconds));
    fact("SP", std::to_string(e->facts.sp_total));
    fact("HP", std::to_string(e->facts.hp) + " / " + std::to_string(e->max_hp));
    fact("MP", std::to_string(e->facts.mp) + " / " + std::to_string(e->max_mp));
    fact("Kills", std::to_string(e->facts.kills));
    fact("Items", std::to_string(e->facts.items));
    out += "</facts>";
    if (e->kind == SAVE_KIND_QUICK) {
        out += e->exact ? "<n class=\"good\">A quick save (F2). Loads exactly as it was, the creatures where they stood.</n>"
                        : "<n>A quick save (F2), from another build: loads as a save point's would.</n>";
    } else {
        out += "<n class=\"good\">Saved at a save point.</n>";
    }
    return out;
}

std::string SaveScreen::dialog_rml() const {
    if (dialog_ == Dialog::none) {
        return "";
    }
    std::string out = "<dh>";
    if (dialog_ == Dialog::rename) {
        out += "RENAME THE SLOT</dh><typed>" + esc(typed_) + "<caret>|</caret></typed>";
        out += "<dp>Type a name. Enter keeps it, Escape leaves it as it was. Empty: \"Slot " +
               std::to_string(slots_[size_t(slot_)].slot) + "\".</dp>";
        return out;
    }
    const PortSaveEntry *e = entry_at(row_);
    if (dialog_ == Dialog::overwrite) {
        out += "WRITE OVER THIS SAVE?</dh>";
        if (e != nullptr) {
            out += "<dp>" + esc(kind_name(*e)) + ", " + esc(automap_area_name(e->facts.area)) + ", " +
                   esc(when(e->time)) + "</dp>";
        }
    } else if (dialog_ == Dialog::delete_save) {
        out += "DELETE THIS SAVE?</dh>";
        if (e != nullptr) {
            out += "<dp>" + esc(kind_name(*e)) + ", " + esc(automap_area_name(e->facts.area)) + ", " +
                   esc(when(e->time)) + "</dp>";
        }
        out += "<dp class=\"warn\">It is deleted for good: it cannot be brought back.</dp>";
    } else {
        const Slot &s = slots_[size_t(slot_)];
        out += "DELETE THE WHOLE SLOT?</dh><dp>" + esc(s.name) + ": " + std::to_string(s.saves) +
               (s.saves == 1 ? " save" : " saves") + "</dp>";
        out += "<dp class=\"warn\">Every save in it is deleted for good: none can be brought back.</dp>";
    }
    out += "<choices>";
    for (int c = 0; c < 2; c++) {
        out += "<choice" + attr("data-choice", c) + (c == dialog_choice_ ? " class=\"lit\"><lens/>" : ">") +
               (c == 0 ? (dialog_ == Dialog::overwrite ? "WRITE OVER" : "DELETE") : "CANCEL") + "</choice>";
    }
    out += "</choices>";
    return out;
}

std::string SaveScreen::status_rml() const {
    std::string line = status_.empty() ? std::string(port_saves_message()) : status_;
    return line.empty() ? "" : "<status>" + esc(line) + "</status>";
}

namespace {

// a key or button as its picture (key_caps.h), as the player menu's prompts show them
std::string key_rml_of(std::string_view name) {
    KeyCap cap = key_cap(name);
    if (cap.width <= 0) {
        return "";
    }
    char style[160];
    std::snprintf(style, sizeof style, "width: %ddp; height: %ddp; decorator: image(game-art:%s);", cap.width,
                  cap.height, cap.picture.c_str());
    return std::string("<kc style=\"") + style + "\">" + (cap.small_label ? "<t>" : "") + esc(cap.label) +
           (cap.small_label ? "</t>" : "") + "</kc>";
}

std::string prompt(std::initializer_list<const char *> keys, std::initializer_list<const char *> pad, bool use_pad,
                   const char *what, const char *action) {
    std::string out = std::string("<prompt") + (action != nullptr ? std::string(" data-action=\"") + action + "\"" : "") +
                      ">";
    for (const char *name : use_pad ? pad : keys) {
        out += key_rml_of(name);
    }
    return out + what + "</prompt>";
}

} // namespace

std::string SaveScreen::prompts_rml(bool pad) const {
    std::string out;
    if (dialog_ == Dialog::rename) {
        out += "<prompt class=\"wait\">TYPE A NAME</prompt>";
        out += prompt({"Return"}, {"Return"}, false, "KEEP", "choose");
        out += prompt({"Escape"}, {"Escape"}, false, "CANCEL", "back");
        return out;
    }
    if (dialog_ != Dialog::none) {
        out += prompt({"Left", "Right"}, {"Pad dpright"}, pad, "CHOOSE", nullptr);
        out += prompt({"Return"}, {"Pad a"}, pad, "CONFIRM", "choose");
        out += prompt({"Escape"}, {"Pad b"}, pad, "CANCEL", "back");
        return out;
    }
    out += prompt({"Up", "Down"}, {"Pad dpup"}, pad, "MOVE", nullptr);
    if (save_) {
        out += prompt({"Return"}, {"Pad a"}, pad, "SAVE", "choose");
    } else if (column_ == 0) {
        out += prompt({"Right"}, {"Pad dpright"}, pad, "SAVES", "choose");
        out += prompt({"Q", "E"}, {"Pad leftshoulder", "Pad rightshoulder"}, pad, "SLOT", nullptr);
    } else {
        out += prompt({"Return"}, {"Pad a"}, pad, "LOAD", "choose");
        out += prompt({"Q", "E"}, {"Pad leftshoulder", "Pad rightshoulder"}, pad, "SLOT", nullptr);
    }
    out += prompt({"Delete"}, {"Pad x"}, pad, column_ == 0 && !save_ ? "DELETE SLOT" : "DELETE", "delete");
    out += prompt({"R"}, {"Pad y"}, pad, "RENAME", "rename");
    out += prompt({"Escape"}, {"Pad b"}, pad, "BACK", "back");
    return out;
}

} // namespace player_menu
