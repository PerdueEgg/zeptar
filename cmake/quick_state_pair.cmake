# F2 and F4 (docs/SAVE_STATES.md, "Keys and files"): F2 writes the quick save and the exact state beside it, tied by
# a shared stamp, into the current save slot's ring of three (saves/slot01/quick/q0..q2: an empty member, else the
# oldest); F4 loads the newest: its state when it is this build's and this quick save's, else its quick save's image,
# and says why. All through the keys' own path (--press), in a data folder of the test's own.
#
#   1. F2 in play at vblank 1150, in a first run: its state kept as the "earlier save", its quick save removed
#   2. a second run (two seconds later): F2 at 1000, 1050, 1100, 1150 writes q0, q1, q2, then q0 again (the oldest)
#   3. F4 in the boot movie loads the newest, q0 (1150), from its exact state
#   4. F4 falls back to q0's quick save when its state is another build's, missing, damaged, or the first run's
#      (an earlier F2's at the same vblank, left beside the newer quick save)
#   5. per member: q0 gone, F4 loads q2 (the newest left) from its own state, and falls back to q2's quick save when
#      that state is another build's; F2 then fills the empty q0
#   6. F4 in an empty slot (--save-slot 5) says there is nothing, and leaves the game as it is
#
#   cmake -DEXE=zeptar -DTOOL=st_state_tool -DDIR=out -DDISC=... -P quick_state_pair.cmake
foreach(v EXE TOOL DIR DISC)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "quick_state_pair: ${v} is not set")
    endif()
endforeach()
file(REMOVE_RECURSE ${DIR})
file(MAKE_DIRECTORY ${DIR})
set(ENV{ST_DATA_DIR} ${DIR}/data)
set(q ${DIR}/data/saves/slot01/quick)
set(common --disc ${DISC} --headless --no-audio --renderer oracle --skip-frontend)

function(run step out)
    execute_process(COMMAND ${EXE} ${common} ${ARGN} OUTPUT_VARIABLE text ERROR_VARIABLE text)
    string(REPLACE "\r" "" text "${text}")
    file(WRITE ${DIR}/${step}.log "${text}")
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

function(want text step)
    foreach(w ${ARGN})
        if(NOT text MATCHES "${w}")
            message(FATAL_ERROR "quick_state_pair (${step}): '${w}' is not in ${DIR}/${step}.log")
        endif()
    endforeach()
endfunction()

function(state_vblank file out)
    execute_process(COMMAND ${TOOL} info ${file} OUTPUT_VARIABLE info RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0 OR NOT info MATCHES "vblank ([0-9]+)")
        message(FATAL_ERROR "quick_state_pair: st_state_tool info ${file} failed:\n${info}")
    endif()
    set(${out} ${CMAKE_MATCH_1} PARENT_SCOPE)
endfunction()

# 1. the earlier save
run(save1 out --max-vblanks 1210 --press 1150:F2)
want("${out}" save1 "F2 writes q0" "\\[state\\] Saved\n" "the quick save's state: ${q}/q0.ststate" "wrote [^\n]*q0.ststate")
if(NOT EXISTS ${q}/q0.stquick OR NOT EXISTS ${q}/q0.ststate)
    message(FATAL_ERROR "quick_state_pair: F2 did not write both files")
endif()
file(RENAME ${q}/q0.ststate ${DIR}/earlier.ststate)
file(REMOVE ${q}/q0.stquick)
execute_process(COMMAND ${CMAKE_COMMAND} -E sleep 2)

# 2. the ring: q0, q1, q2, then the oldest (q0) again
run(save2 out --max-vblanks 1210 --press 1000:F2,1050:F2,1100:F2,1150:F2)
want("${out}" save2 "F2 writes q0.*F2 writes q1.*F2 writes q2.*F2 writes q0")
foreach(f q0.stquick q0.ststate q1.stquick q1.ststate q2.stquick q2.ststate)
    if(NOT EXISTS ${q}/${f})
        message(FATAL_ERROR "quick_state_pair: F2 did not write ${f}")
    endif()
endforeach()
if(EXISTS ${q}/q3.stquick)
    message(FATAL_ERROR "quick_state_pair: the ring has more than three members")
endif()
file(COPY_FILE ${q}/q0.ststate ${DIR}/good.ststate)
file(COPY_FILE ${q}/q2.ststate ${DIR}/q2.ststate)
state_vblank(${DIR}/earlier.ststate earlier_vblank)
state_vblank(${DIR}/good.ststate good_vblank)
state_vblank(${DIR}/q2.ststate q2_vblank)
if(NOT earlier_vblank EQUAL good_vblank)
    message(FATAL_ERROR "quick_state_pair: the two runs' F2 came at vblanks ${earlier_vblank} and ${good_vblank}: "
        "the earlier-save case would not test the stamp")
endif()
if(NOT q2_vblank LESS good_vblank)
    message(FATAL_ERROR "quick_state_pair: q2 (vblank ${q2_vblank}) is not older than q0 (${good_vblank})")
endif()

# 3. the newest's exact state
run(load_exact out --max-vblanks 1300 --press 20:F4)
want("${out}" load_exact "the newest quick save is q0" "loading [^\n]*q0.ststate" "\\[state\\] Loaded\n")
if(out MATCHES "Loaded quick save")
    message(FATAL_ERROR "quick_state_pair (load_exact): the quick save was loaded, not the state")
endif()

# 4. the fallbacks: the quick save's image, in play where it was saved (F4 in the boot movie, or in play)
function(fallback step member why at)
    run(${step} out --max-vblanks 1500 --press ${at}:F4)
    want("${out}" ${step} "the newest quick save is ${member}" "Loaded quick save [(]${why}[)]"
        "loaded: [^\n]*${member}.stquick [(]area 0, HP")
    if(out MATCHES "\\[state\\] Loaded\n")
        message(FATAL_ERROR "quick_state_pair (${step}): the state was loaded")
    endif()
endfunction()
execute_process(COMMAND ${TOOL} spoil ${q}/q0.ststate build RESULT_VARIABLE rc)
fallback(load_other_build q0 "state from another build" 20)
file(REMOVE ${q}/q0.ststate)
fallback(load_missing q0 "no state" 20)
file(COPY_FILE ${DIR}/good.ststate ${q}/q0.ststate)
execute_process(COMMAND ${TOOL} spoil ${q}/q0.ststate body RESULT_VARIABLE rc)
fallback(load_damaged q0 "state damaged" 1100) # (in play)
file(READ ${DIR}/load_damaged.log out) # (it went through the state's load, which found the damage)
want("${out}" load_damaged "cannot load [^\n]*q0.ststate: the file is")
file(COPY_FILE ${DIR}/earlier.ststate ${q}/q0.ststate)
fallback(load_earlier q0 "state from an earlier save" 1100)

# 5. per member: the newest left is q2, with its own state
file(REMOVE ${q}/q0.stquick ${q}/q0.ststate)
run(load_q2 out --max-vblanks 1300 --press 20:F4)
want("${out}" load_q2 "the newest quick save is q2" "loading [^\n]*q2.ststate" "\\[state\\] Loaded\n")
execute_process(COMMAND ${TOOL} spoil ${q}/q2.ststate build RESULT_VARIABLE rc)
fallback(load_q2_other_build q2 "state from another build" 20)
run(refill out --max-vblanks 1060 --press 1000:F2)
want("${out}" refill "F2 writes q0" "wrote [^\n]*q0.ststate")

# 6. an empty slot
run(load_empty out --max-vblanks 300 --save-slot 5 --press 20:F4)
want("${out}" load_empty "Load: nothing saved yet")
if(out MATCHES "reset to its boot state")
    message(FATAL_ERROR "quick_state_pair (load_empty): F4 in an empty slot reset the game")
endif()
if(EXISTS ${DIR}/data/saves/slot05)
    message(FATAL_ERROR "quick_state_pair (load_empty): F4 made the empty slot's folder")
endif()
message("quick_state_pair: F2 filled and turned the ring; F4 loaded the newest's state and fell back for another "
    "build, missing, damaged, earlier, per member")
