# The Load and Save screens (docs/SAVE_STATES.md, "Save screens"): the port's take-over of the game's memory card
# screen (card_screen_run's KF_PORT_TAKE_OVER, game/st_saves.c), its manual saves as files in the current slot
# (saves/slotNN/saves/sNNNN.stsave, written through save_pack_data, read through save_unpack_data) and its quick
# saves' loads. Headless the screens run only with --saves or --saves-pick (tests); without them, and with --card,
# --input, --timing or --state-out, the game's own card screen runs as before.
#   1. a card save at area 1's save point (--card, tools/kbm/automap_card_save.txt): the card screen runs (no port
#      screen), and the log gives the vblank of its write
#   2. the same moment saved through the port's Save screen (--saves-pick VBLANK:new): s0001.stsave, its fog and
#      thumbnail beside it; its save data equals the card file's, byte for byte, but for the bytes save_pack_data
#      leaves as they were (the card's buffer is mem_alloc's, not cleared: padding and the unused ground items)
#   3. a new game loads that save from the pause menu's LOAD DATA (--saves-pick 600:s1): area 1 loads
#   4. a quick save (F2), loaded from the Load screen: its exact state when it pairs; without its .ststate, the quick
#      save's data (as F4 does)
#   5. the keyboard: the slot picker, Enter: the slot's saves; Delete, DELETE, Enter deletes the first save (the quick
#      save, files and all); Escape: the slots; R, "test", Enter renames the slot; Escape closes the screen
# ST_DATA_DIR is a folder of the test's own.
#
#   cmake -DEXE=zeptar -DDIR=out -DDISC=... -DKBM=tools/kbm -P save_screens.cmake
foreach(v EXE DIR DISC KBM)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "save_screens: ${v} is not set")
    endif()
endforeach()
file(REMOVE_RECURSE ${DIR})
file(MAKE_DIRECTORY ${DIR})
set(slot ${DIR}/data/saves/slot01)
set(common --disc ${DISC} --headless --no-audio --renderer oracle --render-settings none --skip-frontend --automap)

# run `name` with ST_DATA_DIR `data` and the arguments after it; its log in `log_${name}`
function(run name data)
    set(ENV{ST_DATA_DIR} ${data})
    execute_process(COMMAND ${EXE} ${common} ${ARGN} RESULT_VARIABLE r OUTPUT_VARIABLE out ERROR_VARIABLE out)
    string(REPLACE "\r" "" out "${out}")
    file(WRITE ${DIR}/${name}.log "${out}")
    set(log_${name} "${out}" PARENT_SCOPE)
endfunction()

function(want text step)
    foreach(w ${ARGN})
        string(FIND "${text}" "${w}" at)
        if(at LESS 0)
            message(FATAL_ERROR "save_screens (${step}): '${w}' is not in the log (${DIR}/${step}.log)")
        endif()
    endforeach()
endfunction()

function(want_not text step)
    foreach(w ${ARGN})
        string(FIND "${text}" "${w}" at)
        if(NOT at LESS 0)
            message(FATAL_ERROR "save_screens (${step}): '${w}' should not be in the log (${DIR}/${step}.log)")
        endif()
    endforeach()
endfunction()

# bytes [at, at + n) of a hex string blanked ("..") in `var`
function(blank var at n)
    math(EXPR c "${at} * 2")
    math(EXPR len "${n} * 2")
    string(SUBSTRING "${${var}}" 0 ${c} head)
    math(EXPR rest "${c} + ${len}")
    string(SUBSTRING "${${var}}" ${rest} -1 tail)
    string(REPEAT "." ${len} dots)
    set(${var} "${head}${dots}${tail}" PARENT_SCOPE)
endfunction()

# 1. the card save
run(card ${DIR}/card_data --teleport 1:1 --card ${DIR}/card.mcd --kbm-events ${KBM}/automap_card_save.txt
    --max-vblanks 1000)
want_not("${log_card}" card "[saves] the Save screen opens")
string(REGEX MATCH "\\[card\\] [A-Z0-9-]+_ST01 created \\(vblank ([0-9]+)\\)" m "${log_card}")
if(NOT m)
    message(FATAL_ERROR "save_screens (card): no card save in the log (${DIR}/card.log)")
endif()
set(vblank ${CMAKE_MATCH_1})

# 2. the same moment through the port's Save screen
run(save ${DIR}/data --teleport 1:1 --kbm-events ${KBM}/saves_save_open.txt --saves-pick ${vblank}:new
    --max-vblanks 1000)
want("${log_save}" save "[saves] the Save screen opens" "saves/slot01/saves/s0001.stsave (area 1)")
foreach(f s0001.stsave s0001.stamap s0001.stthumb)
    if(NOT EXISTS ${slot}/saves/${f})
        message(FATAL_ERROR "save_screens (save): no ${slot}/saves/${f}")
    endif()
endforeach()
# the thumbnail: "STTHUMB", its width and height (the oracle's picture: 4:3 in 256x144, 192x144), RGBA after
file(READ ${slot}/saves/s0001.stthumb thumb_head LIMIT 12 HEX)
file(SIZE ${slot}/saves/s0001.stthumb thumb_size)
math(EXPR thumb_want "16 + 192 * 144 * 4")
if(NOT thumb_head STREQUAL "53545448554d4200c0009000" OR NOT thumb_size EQUAL thumb_want)
    message(FATAL_ERROR "save_screens (save): the thumbnail is ${thumb_head}, ${thumb_size} bytes")
endif()
# the save data: the .stsave's after its 104-byte header; the card file's after its 0x200-byte header, 127 bytes a
# 128-byte frame (the 128th: the frame's sum), in the file's first block
file(READ ${slot}/saves/s0001.stsave port OFFSET 104 LIMIT 7560 HEX)
file(READ ${DIR}/card.mcd dir LIMIT 2048 HEX)
set(head 0)
foreach(b RANGE 1 15)
    math(EXPR c "${b} * 256")
    string(SUBSTRING "${dir}" ${c} 2 state)
    if(state STREQUAL "51" AND head EQUAL 0)
        set(head ${b})
    endif()
endforeach()
if(head EQUAL 0)
    message(FATAL_ERROR "save_screens (card): no file on ${DIR}/card.mcd")
endif()
set(card "")
foreach(f RANGE 0 59)
    math(EXPR at "${head} * 8192 + 512 + ${f} * 128")
    file(READ ${DIR}/card.mcd frame OFFSET ${at} LIMIT 127 HEX)
    string(APPEND card "${frame}")
endforeach()
string(SUBSTRING "${card}" 0 15120 card)
# (StSaveData's bytes save_pack_data does not write: unk9, the ground items past their counts (24 bytes each, 16 a
# group, the counts at 0x14c8 and 0x14c9), unk18B3, unk18BA, versus.unk2DE and unk426, the 2 bytes at the end)
foreach(group 0 1)
    math(EXPR c "(0x14c8 + ${group}) * 2")
    string(SUBSTRING "${port}" ${c} 2 count_hex)
    math(EXPR count "0x${count_hex}")
    if(count LESS 16)
        math(EXPR at "0x14f0 + (${group} * 16 + ${count}) * 24")
        math(EXPR n "(16 - ${count}) * 24")
        blank(port ${at} ${n})
        blank(card ${at} ${n})
    endif()
endforeach()
foreach(range "9;3" "0x18b3;1" "0x18ba;2" "0x1b9a;2" "0x1ce2;2" "0x1d86;2")
    list(GET range 0 at)
    list(GET range 1 n)
    math(EXPR at "${at}")
    blank(port ${at} ${n})
    blank(card ${at} ${n})
endforeach()
if(NOT port STREQUAL card)
    foreach(i RANGE 0 7559)
        math(EXPR c "${i} * 2")
        string(SUBSTRING "${port}" ${c} 2 a)
        string(SUBSTRING "${card}" ${c} 2 b)
        if(NOT a STREQUAL b)
            message(FATAL_ERROR "save_screens (save): the save's data differs from the card's at byte ${i}: ${a}, "
                "the card's ${b}")
        endif()
    endforeach()
endif()

# 3. the manual save loaded in a new game, from the pause menu
run(load ${DIR}/data --kbm-events ${KBM}/saves_load_open.txt --saves-pick 600:s1 --max-vblanks 800)
want("${log_load}" load "[saves] the Load screen opens" "[saves] loaded: ${slot}/saves/s0001.stsave (area 1"
    "FDAT_012.BIN (area 1) loaded")

# 4. a quick save loaded from the Load screen: exactly; then, without its state, its data
run(quick ${DIR}/data --press 300:F2 --kbm-events ${KBM}/saves_load_open.txt --saves-pick 600:quick
    --max-vblanks 700)
want("${log_quick}" quick "[quick] saved: ${slot}/quick/q0.stquick" "[saves] loading the exact state"
    "[saves] a save state was loaded: the screen is done")
file(REMOVE ${slot}/quick/q0.ststate)
run(quick_data ${DIR}/data --kbm-events ${KBM}/saves_load_open.txt --saves-pick 600:quick --max-vblanks 700)
want("${log_quick_data}" quick_data "[saves] loaded: ${slot}/quick/q0.stquick")
want_not("${log_quick_data}" quick_data "[saves] loading the exact state")

# 5. delete and rename from the keyboard
run(keys ${DIR}/data --saves --kbm-events ${KBM}/saves_delete_rename.txt --max-vblanks 900)
want("${log_keys}" keys "[saves] the Load screen opens" "[saves] Load screen: slot 1" "[saves] back to the slots"
    "[saves] the screen is done: 0")
foreach(f q0.stquick q0.stamap q0.stthumb)
    if(EXISTS ${slot}/quick/${f})
        message(FATAL_ERROR "save_screens (keys): ${slot}/quick/${f} is still there")
    endif()
endforeach()
if(NOT EXISTS ${slot}/saves/s0001.stsave)
    message(FATAL_ERROR "save_screens (keys): the manual save went too")
endif()
file(READ ${slot}/slot.ini ini)
if(NOT ini MATCHES "name = test\n")
    message(FATAL_ERROR "save_screens (keys): the slot is not renamed: ${ini}")
endif()
message(STATUS "save_screens: the port's save at vblank ${vblank} equals the card's; loads, quick loads, delete "
    "and rename pass")
