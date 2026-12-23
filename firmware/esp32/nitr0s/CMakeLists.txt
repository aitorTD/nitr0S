cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# La versión: el número de VERSION y el commit de git. Va en la descripción de la imagen,
# que es de donde la leen el servidor al publicarla y el aparato al comprobarla, y en las
# pantallas. La fecha del commit dice cuál es más nueva.
file(STRINGS ${CMAKE_CURRENT_LIST_DIR}/../../../VERSION NITR0S_NUMERO LIMIT_COUNT 1)
execute_process(COMMAND git log -1 --format=%h
                WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
                OUTPUT_VARIABLE NITR0S_GIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git log -1 --format=%ct
                WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
                OUTPUT_VARIABLE NITR0S_FECHA OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT NITR0S_FECHA)
    set(NITR0S_FECHA 0)
endif()
set(PROJECT_VER "${NITR0S_NUMERO}+${NITR0S_GIT}")

project(nitr0s)
