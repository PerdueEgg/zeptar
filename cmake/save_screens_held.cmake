# A held press does not act twice (the owner's report of 2026-12-13, docs/SAVE_STATES.md "Save screens"): with a real
# controller SDL's gamepad state is ahead of its event, so the game (or the title) saw CROSS held and opened a save
# screen, and then the same press's event reached the screen as a new press and chose in it. --kbm-events' `padlead`
# lines give that order (the state at once, the event a vblank later), each press held 8 vblanks as a person holds
# a button. (Since 2026-12-19 the game's buttons come from the events too, so neither is ahead of the other.) Each hand-over: the new screen stays as it opened until a second press.
#   title_new:      NEW GAME (picker; a leak chose New slot), the saved slot (the question; a leak answered it),
#                   DELETE, yes: slot 1 cleared
#   title_continue: CONTINUE (picker; a leak showed the slot's saves), the slot (its saves; a leak loaded one), back,
#                   back: the title's menu
#   pause_load:     the pause menu's LOAD DATA (picker), back: nothing loaded, F2 in play
#   save_point:     the save point (Save screen; a leak saved as new), back: nothing saved
#   overwrite:      the Save screen, a save (the question; a leak cancelled it), WRITE OVER, yes: written over
#
#   cmake -DEXE=zeptar -DDIR=out -DDISC=... -P save_screens_held.cmake
foreach(v EXE DIR DISC)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "save_screens_held: ${v} is not set")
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
            message(FATAL_ERROR "save_screens_held (${step}): '${w}' is not in the log (${DIR}/${step}.log)")
        endif()
    endforeach()
endfunction()

function(refuse text step)
    foreach(w ${ARGN})
        string(FIND "${text}" "${w}" at)
        if(NOT at LESS 0)
            message(FATAL_ERROR "save_screens_held (${step}): '${w}' is in the log (${DIR}/${step}.log)")
        endif()
    endforeach()
endfunction()

# events in ${DIR}/${step}.txt, data in ${DIR}/${step} (a copy of the seed's with `seeded`); the log in `log`
function(run step expect)
    set(ENV{ST_DATA_DIR} ${DIR}/${step})
    execute_process(COMMAND ${EXE} ${common} --kbm-events ${DIR}/${step}.txt ${ARGN}
            RESULT_VARIABLE r OUTPUT_VARIABLE out ERROR_VARIABLE out)
    file(WRITE ${DIR}/${step}.log "${out}")
    if(NOT r EQUAL ${expect})
        message(FATAL_ERROR "save_screens_held (${step}): exit ${r} (${DIR}/${step}.log)")
    endif()
    set(log "${out}" PARENT_SCOPE)
endfunction()

# a controller press held 8 vblanks, its state ahead of its event
function(held out at button)
    math(EXPR up "${at} + 8")
    set(${out} "${at} padlead down ${button}\n${up} padlead up ${button}\n" PARENT_SCOPE)
endfunction()
function(tap out at button)
    math(EXPR up "${at} + 4")
    set(${out} "${at} pad down ${button}\n${up} pad up ${button}\n" PARENT_SCOPE)
endfunction()

# the seed: slot 1 with a manual save (area 1's save point, Save as new) and a quick save (F2)
file(WRITE ${DIR}/seed.txt "450 key down E\n454 key up E\n540 key down Return\n544 key up Return\n")
run(seed 2 --skip-frontend --teleport 1:1 --press 800:F2 --max-vblanks 900)
want("${log}" seed "/saves/slot01/saves/s0001.stsave (area 1)" "[quick] saved:")

# title_new
held(a 360 "Pad a")
tap(d 440 "Pad dpdown")
held(b 480 "Pad a")
tap(l 560 "Pad dpleft")
held(c 600 "Pad a")
file(WRITE ${DIR}/title_new.txt "300 key down E\n304 key up E\n${a}${d}${b}${l}${c}")
file(COPY ${DIR}/seed/saves DESTINATION ${DIR}/title_new)
run(title_new 0 --start title --until-program optxt --max-vblanks 1400)
want("${log}" title_new "[saves] the title's NEW GAME: the slot picker opens"
    "asking to clear the slot for the new game" "[saves] slot 1 cleared for the new game")
refuse("${log}" title_new "[saves] new game: slot 2")

# title_continue
held(a 400 "Pad a")
held(b 480 "Pad a")
tap(c 560 "Pad b")
tap(d 620 "Pad b")
file(WRITE ${DIR}/title_continue.txt "300 key down E\n304 key up E\n340 key down Down\n344 key up Down\n${a}${b}${c}${d}")
file(COPY ${DIR}/seed/saves DESTINATION ${DIR}/title_continue)
run(title_continue 2 --start title --max-vblanks 900)
want("${log}" title_continue "[saves] the title's CONTINUE: the slot picker opens"
    "[saves] Load screen: slot 1" "[saves] back to the slots" "[saves] the title's picker is done: back")
refuse("${log}" title_continue "[saves] load (the title's CONTINUE)")

# pause_load: the pause menu (Tab), LOAD DATA (Up, Up, CROSS held), back, CIRCLE closes the pause menu, F2
held(a 544 "Pad a")
tap(b 640 "Pad b")
file(WRITE ${DIR}/pause_load.txt "400 key down Tab\n404 key up Tab\n494 key down Up\n498 key up Up\n"
    "510 key down Up\n514 key up Up\n${a}${b}800 key down Escape\n804 key up Escape\n")
file(COPY ${DIR}/seed/saves DESTINATION ${DIR}/pause_load)
run(pause_load 2 --skip-frontend --press 1000:F2 --max-vblanks 1100)
want("${log}" pause_load "[saves] the Load screen opens" "[saves] the screen is done: 0" "[quick] saved:")
refuse("${log}" pause_load "[saves] Load screen: slot" "[saves] load:")

# save_point: CROSS held at the save point, back
held(a 450 "Pad a")
tap(b 540 "Pad b")
file(WRITE ${DIR}/save_point.txt "${a}${b}")
file(COPY ${DIR}/seed/saves DESTINATION ${DIR}/save_point)
run(save_point 2 --skip-frontend --teleport 1:1 --max-vblanks 800)
want("${log}" save_point "[saves] the Save screen opens" "[saves] the screen is done: 0")
refuse("${log}" save_point "[saves] save as new" "[saves] saved:")

# overwrite: the Save screen, Down to SAVE 1, CROSS held (the question), Left (WRITE OVER), CROSS held: written over
held(a 450 "Pad a")
tap(d 500 "Pad dpdown")
held(b 540 "Pad a")
tap(l 600 "Pad dpleft")
held(c 640 "Pad a")
file(WRITE ${DIR}/overwrite.txt "${a}${d}${b}${l}${c}")
file(COPY ${DIR}/seed/saves DESTINATION ${DIR}/overwrite)
run(overwrite 2 --skip-frontend --teleport 1:1 --max-vblanks 900)
want("${log}" overwrite "asking to write over" "/saves/slot01/saves/s0001.stsave (area 1)" "[saves] the screen is done: 1")
refuse("${log}" overwrite "[saves] save as new" "s0002.stsave")
message(STATUS "save_screens_held: a held controller press opens each save screen and question only, the next "
    "press chooses")
