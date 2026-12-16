# Name:        pandory.cmake
# Description: the build for the Pandory DX (Rockchip RK3128, Cortex-A7, Mali-400, SDL 2.0.7): TMNT and TMNT Arcade
#              as the folder tmnt with a launcher each, as ports/anbernic/anbernic.cmake's handheld games
# Version:     0.1.0
# Created:     13-11-2026
#
# Included by CMakeLists.txt with TMNT_PANDORY (and the toolchain ports/pandory/linaro_armhf.cmake). Both games are
# the handheld's builds (TMNT_HANDHELD, TMNT_HANDHELD_KEYS: the whole screen, no VIDEO nor CONTROLS menus), compiled
# through upstream's SDL 2 layer (ports/sdl/sdl2_layer.h) with SDL 2.0.7's headers (TMNT_SDL2_INCLUDE, by default
# build/downloads/sdl2/SDL2-2.0.7/include) and linked with the device's own libSDL2 (TMNT_PANDORY_LIBS, the repository's
# libraries_from_pandoradx): the link itself shows that each SDL function the games call is in that library.

set(TMNT_PANDORY_VOLUME 4 CACHE STRING "TMNT's volume as it starts, 0 to 10 (5: the game's own; OPTIONS > VOLUME keeps the player's)")
target_compile_definitions(tmnt_console_game PUBLIC TMNT_HANDHELD TMNT_HANDHELD_KEYS
	TMNT_DEFAULT_VOLUME=${TMNT_PANDORY_VOLUME})

set(TMNT_SDL2_INCLUDE "" CACHE PATH "SDL 2.0.7's headers (the folder with SDL.h)")
if(NOT TMNT_SDL2_INCLUDE)
	file(GLOB TMNT_SDL2_INCLUDES ${CMAKE_SOURCE_DIR}/build/downloads/sdl2/SDL2-*/include)
	list(GET TMNT_SDL2_INCLUDES 0 TMNT_SDL2_INCLUDE)
endif()
if(NOT EXISTS "${TMNT_SDL2_INCLUDE}/SDL.h")
	message(FATAL_ERROR "No SDL.h in TMNT_SDL2_INCLUDE (${TMNT_SDL2_INCLUDE}): SDL 2.0.7's source, release-2.0.7 "
		"of github.com/libsdl-org/SDL, unpacked in build/downloads/sdl2/SDL2-2.0.7")
endif()

# TMNT_PANDORY_TEST: the same games for the PC, with its SDL2 and the test hook (ports/pandory/test/): never shipped
option(TMNT_PANDORY_TEST "A PC build of the Pandory DX's games for ports/pandory/test" OFF)
set(TMNT_PANDORY_LIBS ${TMNT_PANDORY_SDK}/libraries_from_pandoradx CACHE PATH "The device's libraries")
if(NOT TMNT_PANDORY_TEST AND NOT EXISTS "${TMNT_PANDORY_LIBS}/libSDL2-2.0.so.0")
	message(FATAL_ERROR "No libSDL2-2.0.so.0 in TMNT_PANDORY_LIBS (${TMNT_PANDORY_LIBS}): the pandorydx-toolchain's "
		"libraries_from_pandoradx (TMNT_PANDORY_SDK is its checkout)")
endif()

set(TMNT_PANDORY_OUT ${TMNT_BIN_DIR}/pandory)
set(TMNT_PANDORY_MENU_BUTTON 8 CACHE STRING "The joystick button that leaves the game (the firmware's MENU)")

# A game of the device: its executable in the folder tmnt ('name', the window port's main.c and 'sources' besides)
function(tmnt_pandory_game target name program)
	add_executable(${target} ports/sdl/main.c ${ARGN})
	target_include_directories(${target} PRIVATE ${TMNT_SDL2_INCLUDE})
	target_link_libraries(${target} PRIVATE ${program} tmnt_extract m pthread)
	if(TMNT_PANDORY_TEST)
		target_link_libraries(${target} PRIVATE SDL2)
		target_compile_definitions(${target} PRIVATE TMNT_PANDORY_TEST)
	else()
		target_link_libraries(${target} PRIVATE ${TMNT_PANDORY_LIBS}/libSDL2-2.0.so.0)
		target_link_options(${target} PRIVATE -Wl,-rpath-link,${TMNT_PANDORY_LIBS} -Wl,--allow-shlib-undefined -s)
	endif()
	# (the device's libraries are glibc 2.26's, the toolchain's own is older: --allow-shlib-undefined leaves the
	# checking of what is between the device's libraries (libdl's GLIBC_PRIVATE ones) to the device; the games' own
	# references to SDL are still all checked)
	target_compile_definitions(${target} PRIVATE TMNT_HANDHELD TMNT_HANDHELD_KEYS TMNT_PANDORY_KEYS
		TMNT_PANDORY_VOLUME=${TMNT_PANDORY_VOLUME} TMNT_SDL2_LAYER HANDHELD_MENU_BUTTON=${TMNT_PANDORY_MENU_BUTTON})
	set_target_properties(${target} PROPERTIES OUTPUT_NAME ${name} RUNTIME_OUTPUT_DIRECTORY ${TMNT_PANDORY_OUT}/tmnt
		SKIP_BUILD_RPATH ON)    # (no path of this computer's in it: the device's loader finds its SDL2)
	foreach(config IN ITEMS _DEBUG _RELEASE _RELWITHDEBINFO _MINSIZEREL)
		set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY${config} ${TMNT_PANDORY_OUT}/tmnt)
	endforeach()
endfunction()

tmnt_pandory_game(tmnt_pandory "TMNT" tmnt_console_game ports/sdl/controls.c)
tmnt_pandory_game(tmnt_arcade_pandory "TMNT Arcade" ${TMNT_WINDOW_PROGRAM})

# the launchers beside the folder; in it the pictures the games draw with (the letters', CONTROLS' buttons')
add_custom_target(tmnt_pandory_games ALL
	COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/pandory/tmnt.sh
		${CMAKE_SOURCE_DIR}/ports/pandory/tmnt_arcade.sh ${TMNT_PANDORY_OUT}
	COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp
		${CMAKE_SOURCE_DIR}/ports/sdl/prompts/input_prompts.bmp ${CMAKE_SOURCE_DIR}/console/art/chevimanports.bmp
		${TMNT_PANDORY_OUT}/tmnt
	DEPENDS tmnt_pandory tmnt_arcade_pandory
	COMMENT "TMNT's and TMNT Arcade's files for the Pandory DX: build/bin/pandory"
	VERBATIM)
