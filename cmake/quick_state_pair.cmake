# F2 and F4 (docs/SAVE_STATES.md, "Keys and files"): F2 writes the quick save and the exact state beside it, tied by
# a shared stamp; F4 loads the state when it is this build's and this quick save's, else falls back to the quick
# save's image and says why. All through the keys' own path (--press), in a data folder of the test's own.
#
#   1. F2 in play (slot 1), in a first run: kept as the "earlier save"
#   2. a second run (two seconds later, the same vblanks): F2 into slot 1, F6, F2 into slot 2
#   3. F4 in the boot movie loads slot 1's exact state; after F6, slot 2's
#   4. F4 falls back to the quick save when slot 1's state is another build's, missing, damaged, or the first run's
#      (an earlier F2's, left beside the newer quick save)
#   5. F4 on an empty slot says there is nothing, and leaves the game as it is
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
set(q ${DIR}/data/quicksaves)
set(common --disc ${DISC} --headless --no-audio --renderer oracle --skip-frontend)

function(run step out)
    execute_process(COMMAND ${EXE} ${common} ${ARGN} OUTPUT_VARIABLE text ERROR_VARIABLE text)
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
run(save1 out --max-vblanks 1060 --press 1000:F2)
want("${out}" save1 "Saved: slot 1" "the quick save's state: ${q}/quick1.ststate" "wrote [^\n]*quick1.ststate")
if(NOT EXISTS ${q}/quick1.stquick OR NOT EXISTS ${q}/quick1.ststate)
    message(FATAL_ERROR "quick_state_pair: F2 did not write both files")
endif()
file(RENAME ${q}/quick1.ststate ${DIR}/earlier.ststate)
execute_process(COMMAND ${CMAKE_COMMAND} -E sleep 2)

# 2. slot 1 again (the same vblank, a later second), then slot 2
run(save2 out --max-vblanks 1160 --press 1000:F2,1050:F6,1100:F2)
want("${out}" save2 "Saved: slot 1.*Slot 2.*Saved: slot 2")
foreach(f quick1.stquick quick1.ststate quick2.stquick quick2.ststate)
    if(NOT EXISTS ${q}/${f})
        message(FATAL_ERROR "quick_state_pair: F2 did not write ${f}")
    endif()
endforeach()
file(COPY_FILE ${q}/quick1.ststate ${DIR}/good.ststate)
state_vblank(${DIR}/earlier.ststate earlier_vblank)
state_vblank(${DIR}/good.ststate good_vblank)
if(NOT earlier_vblank EQUAL good_vblank)
    message(FATAL_ERROR "quick_state_pair: the two runs' F2 came at vblanks ${earlier_vblank} and ${good_vblank}: "
        "the earlier-save case would not test the stamp")
endif()

# 3. the exact states
run(load_exact out --max-vblanks 1300 --press 20:F4)
want("${out}" load_exact "Loaded: slot 1")
if(out MATCHES "Loaded quick save")
    message(FATAL_ERROR "quick_state_pair (load_exact): the quick save was loaded, not the state")
endif()
run(load_slot2 out --max-vblanks 1300 --press 10:F6,20:F4)
want("${out}" load_slot2 "Slot 2.*Loaded: slot 2")

# 4. the fallbacks: the quick save's image, in play where it was saved (F4 in the boot movie, or in play)
function(fallback step why at)
    run(${step} out --max-vblanks 1500 --press ${at}:F4)
    want("${out}" ${step} "Loaded quick save: slot 1 [(]${why}[)]" "loaded: slot 1 [(]area 0, HP")
    if(out MATCHES "Loaded: slot")
        message(FATAL_ERROR "quick_state_pair (${step}): the state was loaded")
    endif()
endfunction()
execute_process(COMMAND ${TOOL} spoil ${q}/quick1.ststate build RESULT_VARIABLE rc)
fallback(load_other_build "state from another build" 20)
file(REMOVE ${q}/quick1.ststate)
fallback(load_missing "no state" 20)
file(COPY_FILE ${DIR}/good.ststate ${q}/quick1.ststate)
execute_process(COMMAND ${TOOL} spoil ${q}/quick1.ststate body RESULT_VARIABLE rc)
fallback(load_damaged "state damaged" 1100) # (in play)
file(READ ${DIR}/load_damaged.log out) # (it went through the state's load, which found the damage)
want("${out}" load_damaged "cannot load [^\n]*quick1.ststate: the file is")
file(COPY_FILE ${DIR}/earlier.ststate ${q}/quick1.ststate)
fallback(load_earlier "state from an earlier save" 1100)

# 5. an empty slot
run(load_empty out --max-vblanks 300 --press 10:F6,12:F6,20:F4)
want("${out}" load_empty "Load: nothing saved in slot 3")
if(out MATCHES "reset to its boot state")
    message(FATAL_ERROR "quick_state_pair (load_empty): F4 on an empty slot reset the game")
endif()
message("quick_state_pair: F2 wrote both; F4 loaded the states and fell back for another build, missing, damaged, "
    "earlier")
