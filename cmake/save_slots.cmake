# The save slots (docs/SAVE_STATES.md, "Save slots"): F2 and F4 save and load in the current slot's folder,
# <data>/saves/slotNN/; the settings file remembers the slot (current_slot, through settings_write); --save-slot N
# chooses it. F6, the slot key until 2026-12-12, does nothing.
#   1. an older build's file (save_slot = 0, its comment) loads, in slot 1 (the default); save_slot is not "ignored"
#   2. --save-slot 3: current_slot = 3 written with its comment, save_slot and its comment gone, the file's other
#      lines stay; F2 writes into saves/slot03 (quick/q0 and slot.ini, "Slot 3"), nothing into slot01
#   3. a new run without the option reads it back: slot 3, and F4 loads slot 3's quick save
#   4. --save-slot 1 (the default): the line and its comment leave the file
#   5. F6 and Shift+F6 do nothing: no message, the file as it was, F2 still into slot 1
#   6. current_slot = 0 or abc is ignored (slot 1); --save-slot 0 is refused
# ST_DATA_DIR is a folder of the test's own.
#
#   cmake -DEXE=zeptar -DDIR=out -DDISC=... -P save_slots.cmake
foreach(v EXE DIR DISC)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "save_slots: ${v} is not set")
    endif()
endforeach()
file(REMOVE_RECURSE ${DIR})
file(MAKE_DIRECTORY ${DIR}/data)
set(ENV{ST_DATA_DIR} ${DIR}/data)
set(ini ${DIR}/settings.ini)
set(saves ${DIR}/data/saves)
string(CONCAT old_file "# an older build's file\nsettings_version = 2\nmsaa = 4\n# the slot of the save states (F5 / F7) and quick "
    "saves (F2 / F4), 0..9; F6 / Shift+F6 and the F1\n# menu choose it, and the next session starts in it\nsave_slot = 0\n"
    "volume = 70\n\n[controls]\nforward = W, Up\n")

function(run step out_var)
    execute_process(COMMAND ${EXE} --disc ${DISC} --headless --no-audio --renderer oracle --skip-frontend
            --render-settings ${ini} ${ARGN}
        RESULT_VARIABLE r OUTPUT_VARIABLE out ERROR_VARIABLE out)
    string(REPLACE "\r" "" out "${out}")
    file(WRITE ${DIR}/save_slots_${step}.log "${out}")
    set(${out_var} "${out}" PARENT_SCOPE)
    set(rc ${r} PARENT_SCOPE)
endfunction()

function(want text step)
    foreach(w ${ARGN})
        string(FIND "${text}" "${w}" at)
        if(at LESS 0)
            message(FATAL_ERROR "save_slots (${step}): '${w}' is not in:\n${text}")
        endif()
    endforeach()
endfunction()

function(want_not text step)
    foreach(w ${ARGN})
        string(FIND "${text}" "${w}" at)
        if(NOT at LESS 0)
            message(FATAL_ERROR "save_slots (${step}): '${w}' should not be in:\n${text}")
        endif()
    endforeach()
endfunction()

function(read_ini out_var)
    file(READ ${ini} text)
    string(REPLACE "\r" "" text "${text}")
    set(${out_var} "${text}" PARENT_SCOPE)
endfunction()

# 1. an older build's file loads, in the default slot
file(WRITE ${ini} "${old_file}")
run(1 out --max-vblanks 30 --print-settings 1)
want("${out}" "old file" "[settings] current_slot = 1\n" "[slots] slot 1: ${saves}/slot01")
want_not("${out}" "old file" "ignoring save_slot")

# 2. --save-slot 3: remembered; F2 into slot 3
run(2 out --max-vblanks 1060 --save-slot 3 --press 1000:F2)
want("${out}" "--save-slot 3" "[slots] slot 3: ${saves}/slot03" "F2 writes q0" "Saved\n"
    "wrote ${saves}/slot03/quick/q0.ststate")
read_ini(text)
want("${text}" "--save-slot 3's file" "\ncurrent_slot = 3\n" "# the save slot played" "# an older build's file"
    "\nmsaa = 4\n" "\nvolume = 70\n" "\nforward = W, Up\n")
want_not("${text}" "--save-slot 3's file" "save_slot" "F5 / F7")
string(FIND "${text}" "\ncurrent_slot = 3\n" slot_at)
string(FIND "${text}" "[controls]" controls_at)
if(slot_at GREATER controls_at)
    message(FATAL_ERROR "save_slots: current_slot is not before [controls]:\n${text}")
endif()
foreach(f quick/q0.stquick quick/q0.ststate slot.ini)
    if(NOT EXISTS ${saves}/slot03/${f})
        message(FATAL_ERROR "save_slots: no ${saves}/slot03/${f}")
    endif()
endforeach()
if(EXISTS ${saves}/slot01)
    message(FATAL_ERROR "save_slots: F2 in slot 3 made ${saves}/slot01")
endif()
file(READ ${saves}/slot03/slot.ini slot_ini)
want("${slot_ini}" "slot.ini" "name = Slot 3\n" "created = " "last_played = ")

# 3. remembered: a new run is in slot 3 and loads its quick save
run(3 out --max-vblanks 1300 --print-settings 1 --press 20:F4)
want("${out}" "read back" "[settings] current_slot = 3\n" "[slots] slot 3:" "the newest quick save is q0" "Loaded\n")

# 4. back to the default: the line and its comment leave the file, the rest stays
run(4 out --max-vblanks 30 --save-slot 1)
read_ini(text)
want("${text}" "--save-slot 1" "# an older build's file" "\nmsaa = 4\n" "\nvolume = 70\n" "\nforward = W, Up\n")
want_not("${text}" "--save-slot 1" "current_slot" "# the save slot played")

# 5. F6 and Shift+F6 do nothing
file(READ ${ini} before)
run(5 out --max-vblanks 1160 --press 100:F6,110:S-F6,1000:F6,1010:S-F6,1100:F2)
want("${out}" "F6" "[keys] F6 at vblank 100" "[keys] F6 (shift) at vblank 1010" "wrote ${saves}/slot01/quick/q0.ststate")
want_not("${out}" "F6" "Slot " "save_slot =")
file(READ ${ini} after)
if(NOT before STREQUAL after)
    message(FATAL_ERROR "save_slots: F6 changed the settings file:\n${after}")
endif()

# 6. not a slot: ignored, or refused on the command line
foreach(value 0 abc)
    file(WRITE ${ini} "settings_version = 2\ncurrent_slot = ${value}\n")
    run(6 out --max-vblanks 30 --print-settings 1)
    want("${out}" "current_slot = ${value}" "ignoring current_slot = ${value}" "[settings] current_slot = 1\n")
endforeach()
run(6b out --max-vblanks 30 --save-slot 0)
want("${out}" "--save-slot 0" "--save-slot wants a slot 1..")
if(rc EQUAL 0)
    message(FATAL_ERROR "save_slots: --save-slot 0 was taken")
endif()
message("save_slots: the slot is chosen, remembered and used; F6 does nothing")
