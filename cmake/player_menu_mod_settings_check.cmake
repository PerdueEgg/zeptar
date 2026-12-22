# player_menu_mod_settings: what the menu changed of a mod's settings is in mods.json, and nothing else is
file(REMOVE_RECURSE ${DIR})
file(MAKE_DIRECTORY ${DIR})
execute_process(COMMAND ${CMAKE_COMMAND} -E env ST_DATA_DIR=${DIR} ${EXE} --disc ${DISC} --headless --no-audio --skip-frontend
        --mods ${MODS} --max-vblanks 560 --renderer native --window 1280x720 --render-settings none --ui-open mods
        --kbm-events ${EVENTS}
    OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE code)
if(NOT code EQUAL 2) # (--max-vblanks was reached)
    message(FATAL_ERROR "the run ended with ${code}\n${out}")
endif()
if(NOT EXISTS ${DIR}/mods.json)
    message(FATAL_ERROR "nothing was kept\n${out}")
endif()
file(READ ${DIR}/mods.json kept)
string(REGEX REPLACE "[ \t\r\n]" "" kept "${kept}")
if(NOT kept STREQUAL "{\"plain\":{\"settings\":{\"size\":0,\"speed\":4}}}")
    message(FATAL_ERROR "mods.json has ${kept}")
endif()
