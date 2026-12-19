# A controller's analog sticks, headless (docs/CONTROLS.md, "The sticks"): tools/kbm/sticks_events.txt's synthetic axes
# from area 0's start with one layout (LAYOUT: tank or twin); the view and the position as player_update_look leaves them
# (--kbm-log) must be exactly these, and the main menu opened with the stick pushed must not move its cursor until the
# stick is let go and pushed again. The tick after a push or a release is the first that has it.
#
#   cmake -DEXE=zeptar -DDISC=... -DDIR=out -DEVENTS=tools/kbm/sticks_events.txt -DLAYOUT=twin -P sticks_check.cmake
foreach(v EXE DISC DIR EVENTS LAYOUT)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "sticks_check: ${v} is not set")
    endif()
endforeach()
file(MAKE_DIRECTORY ${DIR})
set(log ${DIR}/sticks_${LAYOUT}.log)
execute_process(COMMAND ${EXE} --disc ${DISC} --headless --no-audio --renderer oracle --skip-frontend --max-vblanks 880
    --render-settings none --kbm-events ${EVENTS} --kbm-log --stick-controls ${LAYOUT}
    OUTPUT_FILE ${log} ERROR_FILE ${log} RESULT_VARIABLE r)
file(READ ${log} text)
if(NOT text MATCHES "vblank 833 screen main")
    message(FATAL_ERROR "the run ended early (${r}): ${log}")
endif()

set(expect
    # full ahead: the game's top speed, 192 a tick, from the first tick; let go, the game's own slowing
    "vblank 302 look yaw 3072 pitch 0 pos 262144 267712 258048"
    "vblank 305 look yaw 3072 pitch 0 pos 262336 267712 258048"
    "vblank 341 look yaw 3072 pitch 0 pos 264640 267712 258048"
    "vblank 365 look yaw 3072 pitch 0 pos 265504 267712 258048"
    # the menu: the stick still pushed back leaves the cursor, pushed again it moves it
    "vblank 715 screen main cursor 0"
    "vblank 833 screen main cursor 1")
if(LAYOUT STREQUAL "twin")
    list(APPEND expect
        # half back: 80 a tick ((0.5 - 0.15) / 0.85 of 192)
        "vblank 374 look yaw 3072 pitch 0 pos 265424 267712 258048"
        "vblank 377 look yaw 3072 pitch 0 pos 265344 267712 258048"
        # full left: a sidestep, no turn
        "vblank 404 look yaw 3072 pitch 0 pos 265009 267712 258240"
        # ahead and right: 135 each way, 192 together
        "vblank 455 look yaw 3072 pitch 0 pos 265144 267712 258777"
        "vblank 467 look yaw 3072 pitch 0 pos 265684 267712 258237"
        # the right stick: 40 a tick from the first tick, stopped as it is let go; half left 12
        "vblank 500 look yaw 3032 pitch 0 pos"
        "vblank 512 look yaw 2872 pitch 0 pos"
        "vblank 527 look yaw 2872 pitch 0 pos"
        "vblank 530 look yaw 2884 pitch 0 pos"
        "vblank 548 look yaw 2932 pitch 0 pos"
        # up, 32 a tick, to the game's limit; down
        "vblank 560 look yaw 2932 pitch -32 pos"
        "vblank 638 look yaw 2932 pitch -700 pos"
        "vblank 662 look yaw 2932 pitch -668 pos")
else()
    list(APPEND expect
        # half back: 55 a tick ((0.5 - 0.3) / 0.7 of 192)
        "vblank 374 look yaw 3072 pitch 0 pos 265448 267712 258048"
        # left: a turn, eased in by 10, no step
        "vblank 401 look yaw 3082 pitch 0 pos 265185 267712 258048"
        # ahead and right: walking and turning
        "vblank 464 look yaw 3028 pitch 0 pos 265625 267712 258038"
        # the right stick: sideways nothing; up eased in (3, 6, ... a tick) to the game's limit
        "vblank 548 look yaw 3027 pitch 0 pos 265934 267712 258017"
        "vblank 563 look yaw 3027 pitch -9 pos"
        "vblank 638 look yaw 3027 pitch -700 pos")
endif()
foreach(e IN LISTS expect)
    string(FIND "${text}" "${e}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "missing in ${log}: ${e}")
    endif()
endforeach()
message(STATUS "sticks: ${LAYOUT}, every expected line")
