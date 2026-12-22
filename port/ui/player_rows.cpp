// The player menu's sections and rows (port/ui/player_rows.h)
#include "player_rows.h"

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "guide.h"
#include "menu_rows.h"

#include <SDL3/SDL.h>

extern "C" {
#include "../platform/save_slots.h"
#include <port/control_schemes.h>
#include <port/controls.h>
#include <port/mods.h>
#include <port/mod_settings.h>
#include <port/presets.h>
#include <port/problem_report.h>
#include <port/update_notice.h>
int render_get_option(const char *key, char *out, int size);
int render_set_option(const char *key, const char *value);
void port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
}

namespace player_menu {

namespace {

// ---- The sections -------------------------------------------------------------------------------------------------
enum class Source {
    tab,      // the shared table's tab of the same id
    gameplay, // the shared Gameplay tab, then This Menu's rows under their heading
    controls, // the mouse and the controller
    bindings, // the keys and buttons of each action
    guide,    // the Guide's topics (port/ui/guide.h), each page beside the list
    mods,     // the mods found, each on or off (port/include/port/mods.h)
    updates,  // the version, a newer release and Update (port/include/port/update_notice.h)
    report,   // Create Report (port/include/port/problem_report.h)
    cheats,   // every shared row marked CHEAT, shown once unlocked (five clicks on the menu's name)
};

struct SectionSpec {
    const char *id, *title;
    Source source;
};

// (the order the other ports keep: the picture, the sound, the controls, then play; the Guide, a reference page; then
// Updates and Report a Problem (Citadel's name; Holyland's Report an Issue), then the Cheats, hidden until unlocked,
// last, as holyland's)
const SectionSpec section_specs[] = {
    {"display", "Display", Source::tab},         {"graphics", "Graphics", Source::tab},
    {"framerate", "Frame Rate", Source::tab},    {"audio", "Audio", Source::tab},
    {"controls", "Controls", Source::controls},  {"bindings", "Key Bindings", Source::bindings},
    {"gameplay", "Gameplay", Source::gameplay},  {"map", "Map", Source::tab},
    {"guide", "Guide", Source::guide},          {"mods", "Mods", Source::mods},
    {"updates", "Updates", Source::updates},    {"report", "Report a Problem", Source::report},
    {"cheats", "Cheats", Source::cheats},
};

// the Cheats section's heading for each shared tab's cheat rows
const struct {
    const char *tab, *heading;
} cheat_groups[] = {{"map", "Automap"}, {"gameplay", "Extended Stats"}};

// older ids (--ui-open, --ui-shot) and where their rows are now
const struct {
    const char *id, *now;
} section_aliases[] = {{"menu", "gameplay"}, {"keys", "bindings"}};

const char *section_id_now(const char *id) {
    for (const auto &alias : section_aliases) {
        if (std::strcmp(alias.id, id) == 0) {
            return alias.now;
        }
    }
    return id;
}

// the actions' names in Key Bindings, shorter than the developers' menu's (port_controls_action_label)
const struct {
    int action;
    const char *label;
} action_labels[] = {
    {PORT_ACT_FORWARD, "Walk Forward"},
    {PORT_ACT_BACK, "Walk Back"},
    {PORT_ACT_STRAFE_LEFT, "Strafe Left"},
    {PORT_ACT_STRAFE_RIGHT, "Strafe Right"},
    {PORT_ACT_TURN_LEFT, "Turn Left"},
    {PORT_ACT_TURN_RIGHT, "Turn Right"},
    {PORT_ACT_LOOK_UP, "Look Up"},
    {PORT_ACT_LOOK_DOWN, "Look Down"},
    {PORT_ACT_LOOK_CENTER, "Center View"},
    {PORT_ACT_RIGHT_HAND, "Right Hand (Attack)"},
    {PORT_ACT_LEFT_HAND, "Left Hand"},
    {PORT_ACT_CAST_RIGHT, "Right Hand Magic"},
    {PORT_ACT_CAST_LEFT, "Left Hand Magic"},
    {PORT_ACT_SWAP_RIGHT, "Swap Right Hand"},
    {PORT_ACT_SWAP_LEFT, "Swap Left Hand"},
    {PORT_ACT_INTERACT, "Examine / Confirm"},
    {PORT_ACT_QUICK_ITEMS, "Quick Items / Cancel"},
    {PORT_ACT_MENU, "Menu / Back"},
    {PORT_ACT_PAUSE, "Pause"},
    {PORT_ACT_PAD_L1, "Previous Page (L1)"},
    {PORT_ACT_PAD_R1, "Next Page (R1)"},
    {PORT_ACT_CANCEL, "Cancel (Circle)"},
    {PORT_ACT_RELEASE_MOUSE, "Release Mouse"},
    {PORT_ACT_STATS, "Stats Panels"},
    {PORT_ACT_MAP, "Map"},
    {PORT_ACT_FAST_FORWARD, "Fast Forward (Hold)"},
};

const char *action_label(int action) {
    for (const auto &a : action_labels) {
        if (a.action == action) {
            return a.label;
        }
    }
    return port_controls_action_label(action);
}

// the Key Bindings' groups: the first action of each and its heading
const struct {
    int first;
    const char *heading;
} binding_groups[] = {
    {PORT_ACT_FORWARD, "Movement"},
    {PORT_ACT_RIGHT_HAND, "Combat"},
    {PORT_ACT_INTERACT, "Menus"},
    {PORT_ACT_RELEASE_MOUSE, "Other"},
    {PORT_ACT_COUNT, "Mods"},
};

const menu::Tab *shared_tab(const char *id) {
    int count = 0;
    const menu::Tab *tabs = menu::settings_tabs(&count);
    for (int i = 0; i < count; i++) {
        if (std::strcmp(tabs[i].id, id) == 0) {
            return &tabs[i];
        }
    }
    return nullptr;
}

// ---- A settings-file row's value ------------------------------------------------------------------------------------
std::string value_of(const char *key) {
    char buf[128];
    return render_get_option(key, buf, sizeof buf) == 0 ? buf : "";
}

int int_of(const char *key) {
    return std::atoi(value_of(key).c_str());
}

int choice_index(const menu::Row &row) {
    std::string value = value_of(row.key);
    for (int i = 0; i < row.choice_count; i++) {
        if (value == row.choices[i].value) {
            return i;
        }
    }
    return -1;
}

void apply_int_quiet(const menu::Row &row, int value) {
    char text[16];
    std::snprintf(text, sizeof text, "%d", value);
    render_set_option(row.key, text);
}

void apply_int(const menu::Row &row, int value) {
    char text[16];
    std::snprintf(text, sizeof text, "%d", value);
    menu::menu_apply(row.key, text);
}

RowKind kind_of(PortModSettingKind kind) {
    return kind == PORT_MOD_TOGGLE ? RowKind::toggle : kind == PORT_MOD_CHOICE ? RowKind::choice : RowKind::number;
}

RowKind kind_of(menu::RowKind kind) {
    switch (kind) {
    case menu::RowKind::heading:
        return RowKind::heading;
    case menu::RowKind::note:
        return RowKind::note;
    case menu::RowKind::toggle:
        return RowKind::toggle;
    case menu::RowKind::choice:
        return RowKind::choice;
    case menu::RowKind::slider:
        return RowKind::number;
    }
    return RowKind::note;
}

} // namespace

// ---- The player menu's own rows: the mouse, Reset to Defaults ------------------------------------------------------
struct OwnRow {
    const char *label;
    const char *help;
    RowKind kind;
    int (*get)() = nullptr; // toggle: 0 / 1; number: the value
    void (*set)(int value) = nullptr;
    int min = 0, max = 1, step = 1;              // number
    void (*describe)(int value, char *out, size_t size) = nullptr; // number: its text (nullptr: the number)
    void (*act)() = nullptr;                                       // action
    std::string (*text_now)() = nullptr; // the label (an action) or the words (a note) as they are now
    bool (*enabled)() = nullptr;         // nullptr: always
};

namespace {

void saved() {
    port_controls_save();
}

// the sensitivity in hundredths (1.00: 0.15 degrees a mouse count)
const OwnRow sensitivity = {
    "Mouse Sensitivity", "How fast the view turns with the mouse.",
    RowKind::number,
    [] { return int(std::lround(port_controls_mouse_sensitivity() * 100.0)); },
    [](int v) { port_controls_set_mouse_sensitivity(v / 100.0); saved(); },
    5, 500, 5,
    [](int v, char *out, size_t size) { std::snprintf(out, size, "%d.%02d", v / 100, v % 100); },
};
const OwnRow mouse_look = {
    "Mouse Look", "The mouse turns and looks up and down.", RowKind::toggle,
    [] { return port_controls_mouse_look(); }, [](int v) { port_controls_set_mouse_look(v); saved(); },
};
const OwnRow invert_y = {
    "Invert Mouse Y", "Moving the mouse forward looks down.", RowKind::toggle,
    [] { return port_controls_mouse_invert_y(); }, [](int v) { port_controls_set_mouse_invert_y(v); saved(); },
};
const OwnRow mouse_lead = {
    "Low-Latency Mouse", "The view follows the mouse instantly instead of at the game's tick rate.",
    RowKind::toggle, [] { return port_controls_mouse_lead(); },
    [](int v) { port_controls_set_mouse_lead(v); saved(); },
};
const OwnRow menu_mouse = {
    "Mouse in Menus",
    "Point and click in the game's menus.",
    RowKind::toggle, [] { return port_controls_menu_mouse(); },
    [](int v) { port_controls_set_menu_mouse(v); saved(); },
};
// the control schemes (port/include/port/control_schemes.h): each puts its default keys or buttons back
void pick_scheme(int scheme) {
    port_controls_apply_scheme(scheme);
    saved();
}
const OwnRow scheme_keyboard_mouse = {
    "Keyboard and Mouse Defaults",
    "Restores the default keys and mouse buttons (mouse look, E examines). Controller buttons are kept.",
    RowKind::action, nullptr, nullptr, 0, 1, 1, nullptr, [] { pick_scheme(PORT_SCHEME_KEYBOARD_MOUSE); },
};
const OwnRow scheme_keyboard = {
    "Keyboard Only Defaults",
    "Restores keys for playing without a mouse (Q/E turn, R/V look, F examines) and turns off Mouse Look. "
    "Controller buttons are kept.",
    RowKind::action, nullptr, nullptr, 0, 1, 1, nullptr, [] { pick_scheme(PORT_SCHEME_KEYBOARD); },
};
const OwnRow scheme_controller = {
    "Controller Defaults", "Restores the default controller buttons. Keys are kept.", RowKind::action, nullptr,
    nullptr, 0, 1, 1, nullptr, [] { pick_scheme(PORT_SCHEME_CONTROLLER); },
};
const OwnRow scheme_now = {
    "", "", RowKind::note, nullptr, nullptr, 0, 1, 1, nullptr, nullptr, [] {
        return std::string("Last applied: ") + port_scheme_title(port_controls_scheme()) + ".";
    },
};
// the keys the game's menus take, as bound now
std::string key_or_dash(int action) {
    const char *name = port_controls_first_key(action);
    return name[0] ? name : "-";
}
// every key of the action ("Tab or Escape"), mouse buttons and the wheel left out
std::string keys_of(int action) {
    std::string out;
    for (int slot = 0; slot < PORT_CONTROLS_KEY_BINDS; slot++) {
        std::string name = port_controls_binding(action, slot);
        if (name.empty() || name.rfind("Mouse ", 0) == 0 || name.rfind("Wheel ", 0) == 0) {
            continue;
        }
        out += (out.empty() ? "" : " or ") + name;
    }
    return out.empty() ? "-" : out;
}
const OwnRow fixed_keys = {
    "", "", RowKind::note, nullptr, nullptr, 0, 1, 1, nullptr, nullptr, [] {
        return "In the game's menus, " + key_or_dash(PORT_ACT_FORWARD) + ", " + key_or_dash(PORT_ACT_BACK) + ", " +
               key_or_dash(PORT_ACT_STRAFE_LEFT) + ", " + key_or_dash(PORT_ACT_STRAFE_RIGHT) +
               " and the arrows move, " + key_or_dash(PORT_ACT_INTERACT) + " or a click confirms, " +
               keys_of(PORT_ACT_MENU) + " or " + keys_of(PORT_ACT_CANCEL) + " goes back and " +
               key_or_dash(PORT_ACT_RIGHT_HAND) + " is TRIANGLE.";
    },
};
bool setup_requested = false;
const OwnRow run_setup = {
    "Run Setup",
    "Opens the first-start setup to choose a preset. Cancel restores your settings.",
    RowKind::action, nullptr, nullptr, 0, 1, 1, nullptr, [] { setup_requested = true; },
};

// a folder in the file manager (headless: only named in the log)
bool headless_rows = false;
void open_folder(const char *what, const std::string &folder) {
    port_log("[menu] the %s folder: %s%s\n", what, folder.c_str(), headless_rows ? " (headless: not opened)" : "");
    if (headless_rows) {
        return;
    }
    std::string url = "file:///" + folder;
    for (char &c : url) {
        c = c == '\\' ? '/' : c;
    }
    SDL_OpenURL(url.c_str());
}

// the save slots' folder (<data>/saves)
const OwnRow open_saves_folder = {
    "Open Saves Folder",
    "Opens the save slot folders in your file manager.",
    RowKind::action, nullptr, nullptr, 0, 1, 1, nullptr, [] {
        char folder[1000];
        port_save_slot_folder(folder, sizeof folder, nullptr, 1);
        std::string root = folder;
        size_t cut = root.find_last_of("/\\");
        open_folder("saves", cut == std::string::npos ? root : root.substr(0, cut)); // (slotNN's parent)
    },
};

// ---- Updates (port/include/port/update_notice.h) ----
bool update_known() {
    return port_update_newer()[0] != 0;
}
const OwnRow update_status = {
    "", "", RowKind::note, nullptr, nullptr, 0, 1, 1, nullptr, nullptr, [] {
        const std::string version = port_update_version(), newer = port_update_newer();
        if (version.empty()) {
            return std::string("Developer build. Update checks are off.");
        }
        if (!newer.empty()) {
            return "Zeptar " + newer + " is available. You have " + version + ".";
        }
        return "Zeptar " + version + " is up to date.";
    },
};
const OwnRow update_now = {
    "Update",
    "Closes the game, then the launcher downloads and installs the new release. Settings and saves are kept.",
    RowKind::action, nullptr, nullptr, 0, 1, 1, nullptr, [] { port_update_start(); },
    [] {
        const std::string newer = port_update_newer();
        if (newer.empty()) {
            return std::string("Update");
        }
        return port_update_by_launcher() ? "Update to " + newer : "Download " + newer;
    },
    update_known,
};
const OwnRow update_skip = {
    "Skip This Version", "Stops notices for this release. Newer releases still show.", RowKind::action,
    nullptr, nullptr, 0, 1, 1, nullptr, [] { port_update_skip(); }, nullptr, update_known,
};
const OwnRow update_how = {
    "", "", RowKind::note, nullptr, nullptr, 0, 1, 1, nullptr, nullptr, [] {
        return std::string(port_update_by_launcher()
                               ? "The launcher checks for updates at most once an hour."
                               : "Started without the launcher: only updates found on earlier runs show. Start Zeptar "
                                 "from the launcher to update automatically.");
    },
};

// ---- Report a Problem (port/include/port/problem_report.h) ----
const OwnRow make_report = {
    "Create Report",
    "Saves a report (.zip) and opens the GitHub issue form and the report's folder. Drag the file into the form.\n"
    "Contains the log, PC details and settings, with user and computer names removed. Nothing is sent automatically.",
    RowKind::action, nullptr, nullptr, 0, 1, 1, nullptr, [] { port_report_start(); },
};
const OwnRow include_quick = {
    "Include Quick Save",
    "Adds the current slot's latest quick save to the report, posted with the issue. Turns off at the next start.",
    RowKind::toggle, [] { return port_report_include_quick(); }, [](int v) { port_report_set_include_quick(v); },
};

// ---- Mods ---------------------------------------------------------------------------------------------------------
const OwnRow mods_now = {
    "", "", RowKind::note, nullptr, nullptr, 0, 1, 1, nullptr, nullptr, []() -> std::string {
        if (port_mods_count() == 0) {
            return port_mods_restart_needed() ? "Restart Zeptar to install the mod."
                                              : "No mods installed. Drop a mod's .stmod file on this window, then restart Zeptar.";
        }
        return port_mods_restart_needed() ? "Restart Zeptar to apply your changes."
                                          : "Drop a mod's .stmod file on this window to install it. Turning mods on or off takes effect after a restart.";
    },
};

const OwnRow open_mods_folder = {
    "Open Mods Folder",
    "Opens the mods folder in your file manager.",
    RowKind::action, nullptr, nullptr, 0, 1, 1, nullptr, [] { open_folder("mods", port_mods_folder()); }, nullptr,
    [] { return port_mods_folder()[0] != 0; },
};

// "Version 1.2 by Someone", then its own words
std::string mod_about(const PortMod &mod) {
    std::string out = mod.version[0] != 0 ? std::string("Version ") + mod.version : "";
    if (mod.author[0] != 0) {
        out += (out.empty() ? "By " : " by ") + std::string(mod.author);
    }
    return out + (out.empty() ? "" : ". ") + mod.description;
}

std::string mod_note(const PortMod &mod) {
    if (mod.problem[0] != 0) {
        return mod.problem;
    }
    if (mod.can_use && mod.on != mod.used) {
        return "Requires restart.";
    }
    return mod.replaced_by[0] != 0 ? std::string(mod.replaced_by) + " replaces some of its files." : "";
}

constexpr int binding_slots = PORT_CONTROLS_MAX_BINDS; // (two keys or mouse buttons, then two controller buttons)
constexpr int key_slots = 2;

} // namespace

PlayerRows::PlayerRows(bool headless) : headless_(headless) {
    headless_rows = headless;
    for (const SectionSpec &spec : section_specs) {
        Section section{spec.id, spec.title, {}};
        // (a cheat row only in the Cheats section)
        auto add_setting_rows = [&](const menu::Row *rows, int count, bool cheats = false) {
            for (int i = 0; i < count; i++) {
                if ((rows[i].needs & menu::DEV_ONLY) || ((rows[i].needs & menu::CHEAT) != 0) != cheats ||
                    (cheats && rows[i].key == nullptr)) { // (the section has its own headings and note)
                    continue;
                }
                section.lines.push_back(Line{kind_of(rows[i].kind), rows[i].label, "", &rows[i], nullptr, -1});
            }
        };
        auto own = [&](const OwnRow &row) {
            section.lines.push_back(Line{row.kind, row.label, "", nullptr, &row, -1});
        };
        auto words = [&](RowKind kind, std::string text) {
            section.lines.push_back(Line{kind, "", std::move(text), nullptr, nullptr, -1});
        };
        switch (spec.source) {
        case Source::tab:
            if (const menu::Tab *tab = shared_tab(spec.id)) {
                add_setting_rows(tab->rows, tab->row_count);
            }
            if (std::strcmp(spec.id, "display") == 0) {
                words(RowKind::heading, "Setup");
                own(run_setup);
            }
            break;
        case Source::cheats:
            words(RowKind::note, "Reveal hidden information and spoil some exploration. All off by default. Click "
                                 "the name five more times to hide this section.");
            for (const auto &group : cheat_groups) {
                if (const menu::Tab *tab = shared_tab(group.tab)) {
                    words(RowKind::heading, group.heading);
                    add_setting_rows(tab->rows, tab->row_count, true);
                }
            }
            break;
        case Source::gameplay: {
            if (const menu::Tab *tab = shared_tab(spec.id)) {
                add_setting_rows(tab->rows, tab->row_count);
            }
            int count = 0;
            const menu::Row *rows = menu::menu_option_rows(&count);
            add_setting_rows(rows, count);
            words(RowKind::note, "Shift+F1 opens the developer menu (save states, teleport, frame times).");
            words(RowKind::heading, "Saves");
            own(open_saves_folder);
            break;
        }
        case Source::controls:
            words(RowKind::heading, "Mouse");
            for (const OwnRow *row : {&sensitivity, &mouse_look, &invert_y, &mouse_lead, &menu_mouse}) {
                own(*row);
            }
            words(RowKind::note, "F8 releases the mouse; click the window to capture it again.");
            words(RowKind::heading, "Controller");
            if (const menu::Tab *tab = shared_tab(spec.id)) {
                add_setting_rows(tab->rows, tab->row_count); // (the sticks, Button Prompts)
            }
            words(RowKind::note, "Buttons work as on the PS1 controller. In menus the left stick acts as the "
                                 "d-pad.");
            words(RowKind::note, "Remap buttons in Key Bindings. The game's BUTTON option opens it too.");
            words(RowKind::heading, "Menu Keys");
            own(fixed_keys);
            break;
        case Source::bindings: {
            words(RowKind::note, "Each action has two key slots and two controller slots.");
            words(RowKind::note, "Press Enter, then the new key within 5 seconds. Delete clears a slot; F1 or Escape "
                                 "cancels.");
            words(RowKind::note, "Keys in red are also bound to another action. A shared controller button does both.");
            words(RowKind::heading, "Defaults");
            own(scheme_now);
            for (const OwnRow *row : {&scheme_keyboard_mouse, &scheme_keyboard, &scheme_controller}) {
                own(*row);
            }
            size_t group = 0;
            for (int a = 0; a < port_controls_action_count(); a++) {
                if (group < std::size(binding_groups) && binding_groups[group].first == a) {
                    words(RowKind::heading, binding_groups[group++].heading);
                }
                section.lines.push_back(Line{RowKind::binding, action_label(a), "", nullptr, nullptr, a});
            }
            break;
        }
        case Source::mods:
            own(mods_now);
            for (int i = 0; i < port_mods_count(); i++) {
                section.lines.push_back(Line{RowKind::toggle, "", port_mods_get(i).name, nullptr, nullptr, -1, i});
            }
            for (int i = 0; i < port_mods_count(); i++) {
                if (port_mods_setting_count(i) > 0) {
                    words(RowKind::heading, port_mods_get(i).name);
                }
                for (int s = 0; s < port_mods_setting_count(i); s++) {
                    const PortModSetting its = port_mods_setting_get(i, s);
                    section.lines.push_back(Line{kind_of(its.kind), "", its.label, nullptr, nullptr, -1, i, s});
                }
            }
            words(RowKind::heading, "Folder");
            own(open_mods_folder);
            break;
        case Source::updates:
            own(update_status);
            own(update_now);
            own(update_skip);
            own(update_how);
            break;
        case Source::report:
            words(RowKind::note, "Something wrong? A report helps us find and fix it.");
            own(make_report);
            own(include_quick);
            words(RowKind::note, "Reports are kept in the reports folder of Zeptar's data folder.");
            break;
        case Source::guide:
            for (int topic = 0; topic < guide_topic_count(); topic++) {
                section.lines.push_back(Line{RowKind::topic, guide_topic_title(topic), "", nullptr, nullptr, topic});
            }
            break;
        }
        sections_.push_back(std::move(section));
    }
}

const PlayerRows::Line &PlayerRows::line(int section, int row) const {
    static const Line none{RowKind::note, "", "", nullptr, nullptr, -1};
    // (a hidden section's rows too: the setup finds its rows wherever they are)
    if (section < 0 || size_t(section) >= sections_.size() || row < 0 ||
        size_t(row) >= sections_[size_t(section)].lines.size()) {
        return none;
    }
    return sections_[size_t(section)].lines[size_t(row)];
}

PlayerRows::Range PlayerRows::range_of(const Line &l) {
    if (l.mod_setting >= 0) {
        const PortModSetting its = port_mods_setting_get(l.mod, l.mod_setting);
        return {its.least, its.most, its.step};
    }
    return l.setting != nullptr ? Range{l.setting->min, l.setting->max, l.setting->step}
                                : Range{l.own->min, l.own->max, l.own->step};
}

int PlayerRows::number_of(const Line &l) {
    if (l.mod_setting >= 0) {
        return port_mods_setting_get(l.mod, l.mod_setting).value;
    }
    if (l.setting != nullptr) {
        return int_of(l.setting->key);
    }
    return l.own != nullptr && l.own->get != nullptr ? l.own->get() : 0;
}

void PlayerRows::set_number(const Line &l, int value) {
    if (l.mod_setting >= 0) {
        port_mods_set_setting(port_mods_get(l.mod).id, port_mods_setting_get(l.mod, l.mod_setting).key, value);
    } else if (l.setting != nullptr) {
        apply_int(*l.setting, value);
    } else {
        l.own->set(value);
    }
}

bool PlayerRows::toggle_on(const Line &l) {
    if (l.mod_setting >= 0) {
        return number_of(l) != 0;
    }
    if (l.mod >= 0) {
        return port_mods_get(l.mod).on != 0;
    }
    return (l.setting != nullptr ? int_of(l.setting->key) : l.own->get()) != 0;
}

void PlayerRows::set_toggle(const Line &l, bool on) {
    if (l.mod_setting >= 0) {
        set_number(l, on ? 1 : 0);
    } else if (l.mod >= 0) {
        const int written = port_mods_set_on(l.mod, on ? 1 : 0);
        port_log("[mods] %s: %s at the next start%s\n", port_mods_get(l.mod).id, on ? "on" : "off",
            written == 0 ? "" : " (mods.json could not be written)");
    } else if (l.setting != nullptr) {
        menu::menu_apply(l.setting->key, on ? "1" : "0");
    } else {
        l.own->set(on ? 1 : 0);
    }
}

bool PlayerRows::blocked(const Line &l) const {
    if (l.mod_setting >= 0) {
        return false;
    }
    if (l.mod >= 0) {
        return !port_mods_get(l.mod).can_use;
    }
    if (l.own != nullptr && l.own->enabled != nullptr) {
        return !l.own->enabled();
    }
    return l.setting != nullptr && menu::row_blocked(*l.setting, headless_) != nullptr;
}

bool PlayerRows::cheats_shown() {
    return int_of("cheats_shown") != 0;
}

int PlayerRows::section_count() const {
    return int(sections_.size()) - (cheats_shown() ? 0 : 1); // (Cheats, the last, hidden until unlocked)
}

std::string PlayerRows::cheat_rows_shown() const {
    std::string out;
    for (int s = 0; s < section_count(); s++) {
        for (const Line &l : sections_[size_t(s)].lines) {
            if (l.setting != nullptr && l.setting->key != nullptr && (l.setting->needs & menu::CHEAT)) {
                out += out.empty() ? "" : ", ";
                out += l.setting->label;
            }
        }
    }
    return out.empty() ? "none" : out;
}

bool PlayerRows::find(const char *id, const char *label, int &section, int &row) const {
    for (size_t s = 0; s < sections_.size(); s++) {
        if (std::strcmp(sections_[s].id, id) != 0) {
            continue;
        }
        for (size_t r = 0; r < sections_[s].lines.size(); r++) {
            const Line &l = sections_[s].lines[r];
            if (l.kind != RowKind::heading && l.kind != RowKind::note && std::strcmp(l.label, label) == 0) {
                section = int(s);
                row = int(r);
                return true;
            }
        }
    }
    return false;
}

std::string PlayerRows::value_of_row(int section, int row) const {
    const Line &l = line(section, row);
    if (l.setting != nullptr && l.setting->key != nullptr) {
        return value_of(l.setting->key);
    }
    if (l.own != nullptr && l.own->get != nullptr) {
        return std::to_string(l.own->get());
    }
    return "";
}

void PlayerRows::set_row_value(int section, int row, const std::string &value) {
    const Line &l = line(section, row);
    if (value.empty() || value == value_of_row(section, row)) {
        return;
    }
    if (l.setting != nullptr && l.setting->key != nullptr) {
        menu::menu_apply(l.setting->key, value.c_str());
    } else if (l.own != nullptr && l.own->set != nullptr) {
        l.own->set(std::atoi(value.c_str()));
    }
}

int PlayerRows::row_count(int section) const {
    return section >= 0 && size_t(section) < sections_.size() ? int(sections_[size_t(section)].lines.size()) : 0;
}

RowShape PlayerRows::shape(int section, int row) const {
    const Line &l = line(section, row);
    RowShape s;
    s.kind = l.kind;
    s.enabled = !blocked(l);
    if (l.kind == RowKind::choice && l.setting != nullptr) {
        s.choice_count = l.setting->choice_count;
        s.current = choice_index(*l.setting);
    } else if (l.kind == RowKind::choice && l.mod_setting >= 0) {
        s.choice_count = range_of(l).most + 1;
        s.current = number_of(l);
    } else if (l.kind == RowKind::toggle) {
        s.current = toggle_on(l) ? 1 : 0;
    } else if (l.kind == RowKind::binding) {
        s.choice_count = binding_slots;
    }
    return s;
}

void PlayerRows::choose(int section, int row, int choice) {
    const Line &l = line(section, row);
    if (blocked(l)) {
        return;
    }
    if (l.kind == RowKind::choice && l.setting != nullptr && choice >= 0 && choice < l.setting->choice_count) {
        menu::menu_apply(l.setting->key, l.setting->choices[choice].value);
    } else if (l.kind == RowKind::choice && l.mod_setting >= 0) {
        set_number(l, choice);
    } else if (l.kind == RowKind::toggle) {
        set_toggle(l, choice != 0);
    }
}

void PlayerRows::step(int section, int row, int delta) {
    const Line &l = line(section, row);
    if (l.kind != RowKind::number || blocked(l)) {
        return;
    }
    const auto [lo, hi, step] = range_of(l);
    const int by = step > 0 ? step : 1;
    const int now = number_of(l);
    // to the next whole step that way (a value off the grid, from the settings file, lands on it)
    int steps = (now - lo) / by + (delta > 0 ? 1 : ((now - lo) % by != 0 ? 0 : -1));
    int next = lo + steps * by;
    next = next < lo ? lo : next > hi ? hi : next;
    if (next != now) {
        set_number(l, next);
    }
}

int PlayerRows::number_now(int section, int row, const Line &l) const {
    if (section == drag_section_ && row == drag_row_) {
        return drag_value_;
    }
    return number_of(l);
}

bool PlayerRows::drag(int section, int row, float fraction) {
    const Line &l = line(section, row);
    if (l.kind != RowKind::number || blocked(l)) {
        return false;
    }
    const auto [lo, hi, step] = range_of(l);
    int now = number_now(section, row, l);
    if (section != drag_section_ || row != drag_row_) {
        drag_section_ = section;
        drag_row_ = row;
        drag_start_ = now;
        drag_applied_ = false;
    }
    int next = number_at(lo, hi, fraction);
    if (l.mod_setting >= 0) { // (on the steps its mod names)
        next = std::min(hi, lo + (next - lo + step / 2) / step * step);
    }
    drag_value_ = next;
    if (next == now) {
        return false;
    }
    // a live row applies while it moves (render_set_option: not saved); the others, and the player menu's own rows
    // (whose setters save), when let go
    if (l.setting != nullptr && l.setting->live) {
        char text[16];
        std::snprintf(text, sizeof text, "%d", next);
        render_set_option(l.setting->key, text);
        drag_applied_ = true;
    }
    return true;
}

void PlayerRows::drag_end(int section, int row) {
    if (section != drag_section_ || row != drag_row_) {
        return;
    }
    int value = drag_value_, start = drag_start_;
    drag_section_ = drag_row_ = -1;
    const Line &l = line(section, row);
    if (l.kind != RowKind::number || value == start) {
        if (l.setting != nullptr && drag_applied_ && value == start) {
            apply_int_quiet(*l.setting, start); // (a live row moved and brought back: as it was, nothing saved)
        }
        return;
    }
    set_number(l, value); // applied and saved once
}

void PlayerRows::activate(int section, int row) {
    const Line &l = line(section, row);
    if (l.kind == RowKind::action && l.own != nullptr && l.own->act != nullptr && !blocked(l)) {
        l.own->act();
    }
}

void PlayerRows::listen(int section, int row, int slot) {
    const Line &l = line(section, row);
    if (l.kind != RowKind::binding || slot < 0 || slot >= binding_slots) {
        return;
    }
    listen_action_ = l.action;
    listen_slot_ = slot;
    port_controls_listen_kind(l.action, slot, slot_is_pad(slot) ? PORT_LISTEN_PAD : PORT_LISTEN_KEYS);
}

void PlayerRows::clear(int section, int row, int slot) {
    const Line &l = line(section, row);
    if (l.kind == RowKind::binding && slot >= 0 && slot < binding_slots && port_controls_binding(l.action, slot)[0]) {
        port_controls_set_binding(l.action, slot, nullptr);
        port_log("[controls] %s slot %d emptied\n", port_controls_action_id(l.action), slot);
        saved();
    }
}

void PlayerRows::tick() {
    if (listen_action_ >= 0 && !port_controls_listening()) {
        listen_action_ = listen_slot_ = -1;
        saved(); // (the press came, or it was given up)
    }
}

const char *PlayerRows::section_id(int section) const {
    return section >= 0 && size_t(section) < sections_.size() ? sections_[size_t(section)].id : "";
}

const char *PlayerRows::section_title(int section) const {
    return section >= 0 && size_t(section) < sections_.size() ? sections_[size_t(section)].title : "";
}

int PlayerRows::section_of(const char *id) const {
    id = section_id_now(id);
    for (int i = 0; i < section_count(); i++) {
        if (std::strcmp(sections_[size_t(i)].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

std::string PlayerRows::label(int section, int row) const {
    const Line &l = line(section, row);
    if (l.own != nullptr && l.own->text_now != nullptr) {
        return l.own->text_now();
    }
    return l.text.empty() ? l.label : l.text;
}

bool PlayerRows::previews(int section, int row) const {
    const Line &l = line(section, row);
    return l.setting != nullptr && l.setting->key != nullptr && (l.setting->needs & menu::PREVIEW);
}

std::string PlayerRows::value_text(int section, int row) const {
    const Line &l = line(section, row);
    char text[64];
    switch (l.kind) {
    case RowKind::toggle:
        return shape(section, row).current ? "On" : "Off";
    case RowKind::choice: {
        if (l.mod_setting >= 0) {
            return port_mods_setting_choice(l.mod, l.mod_setting, number_of(l));
        }
        int i = choice_index(*l.setting);
        return i >= 0 ? l.setting->choices[i].label : value_of(l.setting->key) + " (Custom)";
    }
    case RowKind::number:
        if (l.setting != nullptr) {
            std::snprintf(text, sizeof text, l.setting->format, number_now(section, row, l));
        } else if (l.own != nullptr && l.own->describe != nullptr) {
            l.own->describe(number_now(section, row, l), text, sizeof text);
        } else {
            std::snprintf(text, sizeof text, "%d", number_now(section, row, l));
        }
        return text;
    case RowKind::heading:
    case RowKind::note:
    case RowKind::action:
    case RowKind::binding:
    case RowKind::topic:
        break;
    }
    return "";
}

int PlayerRows::guide_topic(int section, int row) const {
    const Line &l = line(section, row);
    return l.kind == RowKind::topic ? l.action : -1;
}

std::string PlayerRows::choice_label(int section, int row, int choice) const {
    const Line &l = line(section, row);
    if (l.kind == RowKind::choice && l.mod_setting >= 0) {
        return choice >= 0 && choice <= range_of(l).most ? port_mods_setting_choice(l.mod, l.mod_setting, choice) : "";
    }
    if (l.kind != RowKind::choice || l.setting == nullptr || choice < 0 || choice >= l.setting->choice_count) {
        return "";
    }
    return l.setting->choices[choice].label;
}

std::string PlayerRows::help(int section, int row) const {
    const Line &l = line(section, row);
    if (l.setting != nullptr) {
        return l.setting->help != nullptr ? l.setting->help : "";
    }
    if (l.mod_setting >= 0) {
        return port_mods_setting_get(l.mod, l.mod_setting).help;
    }
    if (l.mod >= 0) {
        return mod_about(port_mods_get(l.mod));
    }
    if (l.own == &update_now && !port_update_by_launcher()) {
        return "Opens the release page in your browser. Start Zeptar from the launcher to update automatically.";
    }
    if (l.own != nullptr) {
        return l.own->help;
    }
    if (l.kind == RowKind::binding) {
        return "Two keys or mouse buttons, then two controller buttons.";
    }
    return "";
}

std::string PlayerRows::help_note(int section, int row) const {
    const Line &l = line(section, row);
    if (l.setting != nullptr) {
        if (const char *why = menu::row_blocked(*l.setting, headless_)) {
            return why;
        }
        if (l.setting->needs & menu::NEEDS_RESTART) {
            return "Requires restart.";
        }
    }
    if (l.mod >= 0 && l.mod_setting < 0) {
        return mod_note(port_mods_get(l.mod));
    }
    if (l.own == &open_saves_folder) {
        char name[128], folder[1000];
        port_save_slot_name(port_save_slot(), name, sizeof name);
        port_save_slot_folder(folder, sizeof folder, nullptr, 0);
        return std::string("Current slot: ") + name + " (" + folder + "). Change slots from CONTINUE or LOAD DATA.";
    }
    if (l.own == &make_report) {
        return port_report_message();
    }
    if (l.own == &update_now || l.own == &update_skip) {
        if (port_update_message()[0] != 0) {
            return port_update_message();
        }
        return update_known() ? "" : "No update available.";
    }
    if (l.own == &run_setup) {
        std::string preset = value_of("preset");
        int p = port_preset_of(preset.c_str());
        return p >= 0 ? std::string("Last preset: ") + port_preset_title(p) + "." : "";
    }
    if (l.kind == RowKind::binding) {
        std::string also;
        for (int slot = 0; slot < binding_slots; slot++) {
            if (slot_shared(section, row, slot)) {
                also += also.empty() ? "" : ", ";
                also += port_controls_binding(l.action, slot);
            }
        }
        if (!also.empty()) {
            return also + " is also bound to another action.";
        }
    }
    return "";
}

bool PlayerRows::has_help(int section) const {
    const char *id = section_id(section);
    return std::strcmp(id, "bindings") != 0 && std::strcmp(id, "guide") != 0;
}

bool PlayerRows::is_guide(int section) const {
    return std::strcmp(section_id(section), "guide") == 0;
}

float PlayerRows::number_fraction(int section, int row) const {
    const Line &l = line(section, row);
    if (l.kind != RowKind::number) {
        return 0.0f;
    }
    const auto [lo, hi, step] = range_of(l);
    int now = number_now(section, row, l);
    float f = hi > lo ? float(now - lo) / float(hi - lo) : 0.0f;
    return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}

std::string PlayerRows::slot_name(int section, int row, int slot) const {
    const Line &l = line(section, row);
    if (l.kind != RowKind::binding || slot < 0 || slot >= binding_slots) {
        return "";
    }
    return port_controls_binding(l.action, slot);
}

bool PlayerRows::slot_is_pad(int slot) {
    return slot >= key_slots;
}

int PlayerRows::listen_left_ms() const {
    return listen_action_ >= 0 ? port_controls_listen_left_ms() : 0;
}

bool PlayerRows::slot_shared(int section, int row, int slot) const {
    const Line &l = line(section, row);
    if (l.kind != RowKind::binding) {
        return false;
    }
    const char *name = port_controls_binding(l.action, slot);
    if (name[0] == 0) {
        return false;
    }
    for (int a = 0; a < port_controls_action_count(); a++) {
        for (int s = 0; s < PORT_CONTROLS_MAX_BINDS && a != l.action; s++) {
            if (std::strcmp(port_controls_binding(a, s), name) == 0) {
                return true;
            }
        }
    }
    return false;
}

bool PlayerRows::listening(int section, int row, int slot) const {
    const Line &l = line(section, row);
    return l.kind == RowKind::binding && port_controls_listening() && l.action == listen_action_ &&
           slot == listen_slot_;
}

const char *player_section_ids() {
    return "display, graphics, framerate, audio, controls, bindings, gameplay, map, guide, updates, report, cheats (once "
           "shown)";
}

bool take_setup_request() {
    bool asked = setup_requested;
    setup_requested = false;
    return asked;
}

bool player_section_exists(const char *id) {
    id = section_id_now(id);
    for (const SectionSpec &spec : section_specs) {
        if (std::strcmp(spec.id, id) == 0) {
            return true;
        }
    }
    return false;
}

} // namespace player_menu
