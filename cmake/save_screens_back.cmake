# Backing out of the Load and Save screens (docs/SAVE_STATES.md, "Save screens"), with the menus holding the game as
# they do with a window (--menu-pause-headless: the owner's freeze of 2026-12-12, a back that left the game held
# for ever). Each screen, with each back: Escape, the controller's Circle (Pad b) and the right mouse button.
#   pause: the pause menu's LOAD DATA, back: the pause menu again (E opens the Load screen a second time), back
#          again, CIRCLE closes the pause menu, and F2 saves in play
#   save:  area 1's save point, back: in play (F2 saves), nothing saved as a manual save
#   (the title's CONTINUE and NEW GAME: cmake/save_screens_title.cmake)
#   and the Save screen's other slots: C to a new slot and a save there (it becomes current), LB back to slot 1
#   picker: the Load screen's slot picker, Enter: a slot's saves, back: the picker, back: out (each input)
#   and a save (Save as new) and its load taken with the game held, the game going on after each
# A pause that never ends exits with 3 ("the menu's pause never ended"), not a hang. ST_DATA_DIR: the test's own.
#
#   cmake -DEXE=zeptar -DDIR=out -DDISC=... -P save_screens_back.cmake
foreach(v EXE DIR DISC)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "save_screens_back: ${v} is not set")
    endif()
endforeach()
file(REMOVE_RECURSE ${DIR})
file(MAKE_DIRECTORY ${DIR})
set(common --disc ${DISC} --headless --no-audio --renderer oracle --render-settings none --saves
    --menu-pause-headless)

function(want text step)
    foreach(w ${ARGN})
        string(FIND "${text}" "${w}" at)
        if(at LESS 0)
            message(FATAL_ERROR "save_screens_back (${step}): '${w}' is not in the log (${DIR}/${step}.log)")
        endif()
    endforeach()
endfunction()

# events: "VBLANK down|up" pairs as text lines for the back input `how`
function(back_lines out how at)
    math(EXPR up "${at} + 4")
    if(how STREQUAL "key")
        set(${out} "${at} key down Escape\n${up} key up Escape\n" PARENT_SCOPE)
    elseif(how STREQUAL "pad")
        set(${out} "${at} pad down Pad b\n${up} pad up Pad b\n" PARENT_SCOPE)
    else()
        set(${out} "${at} button down Mouse Right\n${up} button up Mouse Right\n" PARENT_SCOPE)
    endif()
endfunction()

foreach(how key pad mouse)
    # pause: open the Load screen (Tab, Up, Up, E), back; E: open again; back; CIRCLE (Escape) closes the pause menu
    back_lines(b1 ${how} 640)
    back_lines(b2 ${how} 780)
    file(WRITE ${DIR}/pause_${how}.txt "400 key down Tab\n404 key up Tab\n494 key down Up\n498 key up Up\n"
        "510 key down Up\n514 key up Up\n544 key down E\n548 key up E\n${b1}700 key down E\n704 key up E\n${b2}"
        "860 key down Escape\n864 key up Escape\n")
    set(ENV{ST_DATA_DIR} ${DIR}/pause_${how})
    execute_process(COMMAND ${EXE} ${common} --skip-frontend --kbm-events ${DIR}/pause_${how}.txt --press 1000:F2
            --max-vblanks 1100 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
    file(WRITE ${DIR}/pause_${how}.log "${log}")
    string(REGEX MATCHALL "\\[saves\\] the screen is done: 0" backs "${log}")
    string(REGEX MATCHALL "\\[saves\\] the Load screen opens" opens "${log}")
    list(LENGTH backs n_backs)
    list(LENGTH opens n_opens)
    if(NOT r EQUAL 2 OR NOT n_backs EQUAL 2 OR NOT n_opens EQUAL 2)
        message(FATAL_ERROR "save_screens_back (pause_${how}): exit ${r}, ${n_opens} opens, ${n_backs} backs "
            "(${DIR}/pause_${how}.log)")
    endif()
    want("${log}" pause_${how} "[quick] saved:")

    # save: the save point (E), back, then F2 in play
    back_lines(b1 ${how} 540)
    file(WRITE ${DIR}/save_${how}.txt "480 key down E\n484 key up E\n${b1}")
    set(ENV{ST_DATA_DIR} ${DIR}/save_${how})
    execute_process(COMMAND ${EXE} ${common} --skip-frontend --teleport 1:1 --kbm-events ${DIR}/save_${how}.txt
            --press 800:F2 --max-vblanks 900 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
    file(WRITE ${DIR}/save_${how}.log "${log}")
    if(NOT r EQUAL 2)
        message(FATAL_ERROR "save_screens_back (save_${how}): exit ${r} (${DIR}/save_${how}.log)")
    endif()
    want("${log}" save_${how} "[saves] the Save screen opens" "[saves] the screen is done: 0" "[quick] saved:")
    if(EXISTS ${DIR}/save_${how}/saves/slot01/saves)
        message(FATAL_ERROR "save_screens_back (save_${how}): a manual save was written")
    endif()

endforeach()
# Start (the Modern layout) on a slot's saves in the pause menu's Load screen: out of it and of the menu with one press, F2
# saves in play; at a save point it does nothing (the screen closes only by a choice or Back)
file(WRITE ${DIR}/start_load.txt "400 key down Tab\n404 key up Tab\n494 key down Up\n498 key up Up\n"
    "510 key down Up\n514 key up Up\n544 key down E\n548 key up E\n600 key down Return\n604 key up Return\n"
    "660 pad down Pad start\n700 pad up Pad start\n")
set(ENV{ST_DATA_DIR} ${DIR}/start_load)
file(COPY ${DIR}/pause_key/saves DESTINATION ${DIR}/start_load)
execute_process(COMMAND ${EXE} ${common} --skip-frontend --kbm-events ${DIR}/start_load.txt --kbm-log --press 900:F2
        --max-vblanks 1000 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
file(WRITE ${DIR}/start_load.log "${log}")
if(NOT r EQUAL 2 OR NOT log MATCHES
        "back to the slots.*the screen is done: 0.*pad 2000 menu.*pad 0000 play.*.quick. saved:" OR
        log MATCHES "pad 0001 play.*pad 0001 play")
    message(FATAL_ERROR "save_screens_back (start_load): exit ${r} (${DIR}/start_load.log)")
endif()
file(WRITE ${DIR}/start_save.txt "480 key down E\n484 key up E\n540 pad down Pad start\n544 pad up Pad start\n")
set(ENV{ST_DATA_DIR} ${DIR}/start_save)
execute_process(COMMAND ${EXE} ${common} --skip-frontend --teleport 1:1 --kbm-events ${DIR}/start_save.txt
        --max-vblanks 800 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
file(WRITE ${DIR}/start_save.log "${log}")
want("${log}" start_save "[saves] the Save screen opens")
if(log MATCHES "the screen is done")
    message(FATAL_ERROR "save_screens_back (start_save): Start closed the save point's screen (${DIR}/start_save.log)")
endif()
# a choice with the game held as well: Enter on "Save as new" at the save point, then (after the picker's backs below)
# the slot and its first save (that save) from the pause menu; the game goes on after each (F2 saves)
file(WRITE ${DIR}/choose_save.txt "480 key down E\n484 key up E\n540 key down Return\n544 key up Return\n")
set(ENV{ST_DATA_DIR} ${DIR}/choose)
execute_process(COMMAND ${EXE} ${common} --skip-frontend --teleport 1:1 --kbm-events ${DIR}/choose_save.txt
        --max-vblanks 900 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
file(WRITE ${DIR}/choose_save.log "${log}")
if(NOT r EQUAL 2)
    message(FATAL_ERROR "save_screens_back (choose_save): exit ${r} (${DIR}/choose_save.log)")
endif()
want("${log}" choose_save "/saves/slot01/saves/s0001.stsave (area 1)" "[saves] the screen is done: 1")
# the Save screen's other slots: C (Next Page) to the new slot (slot 2), Save as new there: slot 2 is current, F2 saves in
# it; then LB (Previous Page) back to slot 1 and a save there: slot 1 is current again
file(COPY ${DIR}/choose/saves DESTINATION ${DIR}/other)
file(WRITE ${DIR}/other_new.txt "480 key down E\n484 key up E\n520 key down C\n524 key up C\n"
    "560 key down Return\n564 key up Return\n")
set(ENV{ST_DATA_DIR} ${DIR}/other)
execute_process(COMMAND ${EXE} ${common} --skip-frontend --teleport 1:1 --kbm-events ${DIR}/other_new.txt
        --press 800:F2 --max-vblanks 900 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
file(WRITE ${DIR}/other_new.log "${log}")
if(NOT r EQUAL 2)
    message(FATAL_ERROR "save_screens_back (other_new): exit ${r} (${DIR}/other_new.log)")
endif()
want("${log}" other_new "Save screen: slot 2, on the saves, row 0 (save as new)" "[saves] (in slot 2)"
    "/saves/slot02/saves/s0001.stsave (area 1)" "[saves] slot 2 is the current slot" "/saves/slot02/quick/q0.stquick")
file(WRITE ${DIR}/other_back.txt "480 key down E\n484 key up E\n520 pad down Pad leftshoulder\n"
    "524 pad up Pad leftshoulder\n560 pad down Pad a\n564 pad up Pad a\n")
execute_process(COMMAND ${EXE} ${common} --skip-frontend --teleport 1:1 --save-slot 2
        --kbm-events ${DIR}/other_back.txt --max-vblanks 900 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
file(WRITE ${DIR}/other_back.log "${log}")
if(NOT r EQUAL 2)
    message(FATAL_ERROR "save_screens_back (other_back): exit ${r} (${DIR}/other_back.log)")
endif()
want("${log}" other_back "Save screen: slot 1, on the saves, row 0 (save as new)"
    "/saves/slot01/saves/s0002.stsave (area 1)" "[saves] slot 1 is the current slot")
# the slot picker, Enter: the slot's saves, back: the picker, back: out of the screen (each back input), the pause
# menu again (CIRCLE closes it), F2 in play
foreach(how key pad mouse)
    back_lines(b1 ${how} 660)
    back_lines(b2 ${how} 720)
    file(WRITE ${DIR}/picker_${how}.txt "400 key down Tab\n404 key up Tab\n494 key down Up\n498 key up Up\n"
        "510 key down Up\n514 key up Up\n544 key down E\n548 key up E\n600 key down Return\n604 key up Return\n"
        "${b1}${b2}800 key down Escape\n804 key up Escape\n")
    set(ENV{ST_DATA_DIR} ${DIR}/choose)
    execute_process(COMMAND ${EXE} ${common} --skip-frontend --kbm-events ${DIR}/picker_${how}.txt --press 1000:F2
            --max-vblanks 1100 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
    file(WRITE ${DIR}/picker_${how}.log "${log}")
    if(NOT r EQUAL 2)
        message(FATAL_ERROR "save_screens_back (picker_${how}): exit ${r} (${DIR}/picker_${how}.log)")
    endif()
    want("${log}" picker_${how} "[saves] Load screen: slot 1" "[saves] back to the slots"
        "[saves] the screen is done: 0" "[quick] saved:")
endforeach()
file(REMOVE_RECURSE ${DIR}/choose/saves/slot01/quick) # (the F2s above: the Load screen's first save the manual one)
file(WRITE ${DIR}/choose_load.txt "400 key down Tab\n404 key up Tab\n494 key down Up\n498 key up Up\n"
    "510 key down Up\n514 key up Up\n544 key down E\n548 key up E\n600 key down Return\n604 key up Return\n"
    "640 key down Return\n644 key up Return\n")
execute_process(COMMAND ${EXE} ${common} --skip-frontend --kbm-events ${DIR}/choose_load.txt --press 1000:F2
        --max-vblanks 1100 RESULT_VARIABLE r OUTPUT_VARIABLE log ERROR_VARIABLE log)
file(WRITE ${DIR}/choose_load.log "${log}")
if(NOT r EQUAL 2)
    message(FATAL_ERROR "save_screens_back (choose_load): exit ${r} (${DIR}/choose_load.log)")
endif()
want("${log}" choose_load "/saves/slot01/saves/s0001.stsave (area 1" "[saves] the screen is done: 1"
    "FDAT_012.BIN (area 1) loaded" "[quick] saved:")
message(STATUS "save_screens_back: Escape, Circle and the right button back out of each screen, a save and a load "
    "are taken, the game goes on")
