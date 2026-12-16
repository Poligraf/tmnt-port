# Name:        CMakeLists.txt
# Description: build of the TMNT runtime and its development tools
# Version:     0.2.0
# Created:     29-10-2026
# Modified:    04-11-2026
# Author:      Sebastian Toyos
cmake_minimum_required(VERSION 3.20)
project(tmnt VERSION 1.1.4 LANGUAGES C CXX)    # (the port's release: TMNT's OPTIONS shows it)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 10)
	set(CMAKE_CXX_STANDARD 14)    # (the Pandory DX's GCC 6.3 has no C++20; arcade-lan builds as C++14)
else()
	set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Every executable lands in build/bin (TMNT_BIN_DIR, a relative one in the source folder), whatever the generator
# or configuration
set(TMNT_BIN_DIR ${CMAKE_SOURCE_DIR}/build/bin CACHE PATH "Where the executables go")
get_filename_component(TMNT_BIN_DIR ${TMNT_BIN_DIR} ABSOLUTE BASE_DIR ${CMAKE_SOURCE_DIR})
foreach(config IN ITEMS "" _DEBUG _RELEASE _RELWITHDEBINFO _MINSIZEREL)
	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY${config} ${TMNT_BIN_DIR})
endforeach()

# SDL: the window port is written for SDL 3, one version on every platform that has it (Sebas, 19-11-2026: "pasarlo a
# sdl3 o el mas reciente que sirva con todo"; ports/PLAN.md says what each platform takes): its release's source
# archive by its hash, the one already in build/downloads/sdl3-source where it is there
set(TMNT_SDL_VERSION 3.4.20)
set(TMNT_SDL_SHA256 f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f)
set(TMNT_SDL_ARCHIVE SDL3-${TMNT_SDL_VERSION}.tar.gz)
set(TMNT_SDL_URL
	https://github.com/libsdl-org/SDL/releases/download/release-${TMNT_SDL_VERSION}/${TMNT_SDL_ARCHIVE})
if(EXISTS ${CMAKE_SOURCE_DIR}/build/downloads/sdl3-source/${TMNT_SDL_ARCHIVE})
	set(TMNT_SDL_URL ${CMAKE_SOURCE_DIR}/build/downloads/sdl3-source/${TMNT_SDL_ARCHIVE})
endif()
# The packages a player downloads (.github/workflows/build.yml) carry SDL inside the window port, built from its
# own source: the package is the executable alone, no library beside it
option(TMNT_STATIC_SDL "Build SDL from its source into the executables" OFF)

# The devices (ports/PLAN.md): the Nintendo Switch with devkitPro's toolchain (aarch64-none-elf-cmake). A device
# builds the games alone, from the assets pack its package carries (no first run, no tools, no headless runs)
if(NINTENDO_SWITCH OR CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
	set(TMNT_SWITCH ON)
	set(TMNT_DEVICE ON)
elseif(ANDROID)    # (the NDK's toolchain: ports/android/android.cmake)
	set(TMNT_ANDROID ON)
	set(TMNT_DEVICE ON)
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")    # (Xcode's, through CMake's Xcode generator: ports/ios/ios.cmake)
	set(TMNT_IOS ON)
	set(TMNT_DEVICE ON)
endif()
# Anbernic's H700 handhelds on their stock firmware (with the toolchain ports/anbernic/zig_aarch64.cmake)
option(TMNT_ANBERNIC "Build for Anbernic's H700 handhelds (ports/anbernic/anbernic.cmake)" OFF)
if(TMNT_ANBERNIC)
	set(TMNT_DEVICE ON)
endif()
# The Pandory DX (Rockchip RK3128: Cortex-A7, Mali-400, SDL 2.0.7), with the Linaro GCC 6.3 of its toolchain
# (ports/pandory/linaro_armhf.cmake, ports/pandory/README.md)
option(TMNT_PANDORY "Build for the Pandory DX (ports/pandory/pandory.cmake)" OFF)
if(TMNT_PANDORY)
	set(TMNT_DEVICE ON)
endif()

if(MSVC)
	add_compile_options(/W3 /utf-8)
	add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
	# with TMNT_STATIC_SDL the C runtime goes inside the executables too: they need no Visual C++ redistributable
	# on the player's machine
	if(TMNT_STATIC_SDL)
		set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
		set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)    # (SDL's targets too)
	endif()
endif()

find_package(Python3 COMPONENTS Interpreter)

# The board as the program sees it, its video and sound chips, and the assets' loader
add_library(tmnt_runtime STATIC
	runtime/src/machine.c
	runtime/src/sound.c
	runtime/src/script.c
	runtime/src/game_data.c
	runtime/src/inflate.c
	runtime/src/video.c
	runtime/src/ym2151.c
	runtime/src/sound_chips.c
	runtime/src/assets.c
	runtime/src/music.c
	runtime/src/png.c
)
target_include_directories(tmnt_runtime PUBLIC runtime/include PRIVATE runtime/src)

# The reader of the player's ROM set: for the tools that run the original code, and for the game's first run,
# which takes the assets out of it once (the game never runs on it)
add_library(tmnt_rom_set STATIC runtime/src/rom_set.c)
target_link_libraries(tmnt_rom_set PUBLIC tmnt_runtime)
target_include_directories(tmnt_rom_set PRIVATE runtime/src)

# The game's first run: its assets out of the player's ROM set in C (runtime/src/extract.c), the files
# tools/extract_assets.py writes, byte for byte; what the analysis works out (the pieces, their names and formats,
# the sheets' codes and palettes) as runtime/src/extract_layout.c has it, which tools/extract_layout.py writes with
# positions, names and codes only, no byte of the ROM. The PNGs packed as zlib's level 9 packs them (deflate.c)
add_library(tmnt_extract STATIC runtime/src/extract.c runtime/src/extract_graphics.c runtime/src/extract_samples.c
	runtime/src/extract_music.c runtime/src/extract_layout.c runtime/src/deflate.c)
target_include_directories(tmnt_extract PUBLIC runtime/include PRIVATE runtime/src)
target_link_libraries(tmnt_extract PUBLIC tmnt_rom_set)
if(NOT MSVC)
	target_link_libraries(tmnt_extract PUBLIC m)
endif()

# The game's own sound board: the decompiled sound program (src/sound/, tools/decompile_sound.py) on the Z80's
# timing model, with the board's own chips and the program's data from the assets (runtime/src/sound_cpu.c,
# sound_board.c). Nothing of MAME's goes into it; kref compares it with MAME's (--sound-board-check)
file(GLOB TMNT_SOUND_PROGRAM CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/sound/*.c)
if(TMNT_SOUND_PROGRAM)
	add_library(tmnt_sound STATIC runtime/src/sound_cpu.c runtime/src/sound_board.c ${TMNT_SOUND_PROGRAM})
	target_include_directories(tmnt_sound PUBLIC runtime/include PRIVATE runtime/src src/sound)
	target_link_libraries(tmnt_sound PUBLIC tmnt_runtime)
	if(MSVC)
		target_compile_options(tmnt_sound PRIVATE /wd4244)
	endif()
	set(K_GAME_SOUND tmnt_sound)
endif()

# The game: the decompiled 68000 program (src/, tools/decompile.py; TMNT_DECOMPILED_DIR picks another copy) on its
# runtime (runtime/src/game_program.c: the frame, the interrupts, the tables it reads by name from the assets), the
# board's code in place of the boot's ROM test (runtime/src/board_game.c), and the sound board. It opens no ROM:
# its data is the assets'
set(TMNT_DECOMPILED_DIR ${CMAKE_SOURCE_DIR}/src CACHE PATH "The game's C (tools/decompile.py)")
file(GLOB TMNT_DECOMPILED CONFIGURE_DEPENDS ${TMNT_DECOMPILED_DIR}/*.c ${TMNT_DECOMPILED_DIR}/*/*.c)
list(FILTER TMNT_DECOMPILED EXCLUDE REGEX "/sound/[^/]*\.c$")    # (the sound program's: tmnt_sound)
if(TMNT_DECOMPILED AND TMNT_SOUND_PROGRAM)
	add_library(tmnt_game STATIC runtime/src/game_program.c runtime/src/tasks.c runtime/src/board_game.c
		runtime/src/game.c runtime/src/assets_pack.c ${TMNT_DECOMPILED})
	target_include_directories(tmnt_game PUBLIC runtime/include ${TMNT_DECOMPILED_DIR})
	target_link_libraries(tmnt_game PUBLIC tmnt_runtime tmnt_sound)
	if(MSVC)
		target_compile_options(tmnt_game PRIVATE /bigobj /wd4244 /wd4146)
	else()
		target_compile_options(tmnt_game PRIVATE -fno-strict-aliasing)
	endif()

	if(NOT TMNT_DEVICE)
		add_executable(tmnt_game_headless ports/headless/main.c)
		target_link_libraries(tmnt_game_headless PRIVATE tmnt_game)
	endif()
	set(TMNT_WINDOW_PROGRAM tmnt_game)

	# The console version (TMNT, console/PLAN.md): the same game with the console's own versions of the functions
	# console/replaced.txt lists (console/*.c, TMNT_CONSOLE: their originals are the decompiled C's
	# CONSOLE_ORIGINAL definitions), and a headless build of it for scripted checks (its menus' actions and its
	# frames as pictures). It writes its menus with Kenney Mini, font.bmp beside it, and shows the ChevimanPorts
	# splash after its Konami presentation, chevimanports.bmp beside it too (console/art, sunset-port's)
	file(GLOB TMNT_CONSOLE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/console/*.c)
	add_library(tmnt_console_game STATIC runtime/src/game_program.c runtime/src/tasks.c runtime/src/board_game.c
		runtime/src/game.c runtime/src/assets_pack.c ${TMNT_DECOMPILED} ${TMNT_CONSOLE_SOURCES})
	target_include_directories(tmnt_console_game PUBLIC runtime/include ${TMNT_DECOMPILED_DIR} console)
	# (TMNT's OPTIONS shows it: the CI's testing branch adds -TEST<its run>, TMNT_VERSION_SUFFIX in the environment)
	target_compile_definitions(tmnt_console_game PUBLIC TMNT_CONSOLE
		TMNT_VERSION="${PROJECT_VERSION}$ENV{TMNT_VERSION_SUFFIX}")
	target_link_libraries(tmnt_console_game PUBLIC tmnt_runtime tmnt_sound)
	# The LAN game (guideline 20): arcade-lan, a repository of its own (lan/, or ARCADE_LAN_DIR where it is): without
	# it the menu has no LAN
	set(ARCADE_LAN_DIR ${CMAKE_SOURCE_DIR}/lan CACHE PATH "arcade-lan's sources, for TMNT's LAN game")
	if(EXISTS ${ARCADE_LAN_DIR}/CMakeLists.txt)
		# (iOS refuses broadcasts to an app without Apple's multicast entitlement: the rooms there are found by the
		# library's SEEKs and sweeps, ARCADE_LAN_NO_BROADCAST, in the arcade-lan that has it)
		if(TMNT_IOS)
			set(ARCADE_LAN_NO_BROADCAST ON CACHE BOOL "" FORCE)
		endif()
		add_subdirectory(${ARCADE_LAN_DIR} ${CMAKE_BINARY_DIR}/arcade_lan)
		target_link_libraries(tmnt_console_game PUBLIC arcade_lan)
		target_compile_definitions(tmnt_console_game PUBLIC TMNT_LAN)
	endif()
	if(MSVC)
		target_compile_options(tmnt_console_game PRIVATE /bigobj /wd4244 /wd4146)
	else()
		target_compile_options(tmnt_console_game PRIVATE -fno-strict-aliasing)
	endif()

	if(NOT TMNT_DEVICE)
		add_executable(tmnt_console_headless ports/headless/main.c)
		target_link_libraries(tmnt_console_headless PRIVATE tmnt_console_game)
		add_custom_command(TARGET tmnt_console_headless POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp
				${CMAKE_SOURCE_DIR}/console/art/chevimanports.bmp $<TARGET_FILE_DIR:tmnt_console_headless>)
	endif()
endif()

# The translation scaffold: the 68000 runtime plus the C tools/recompile.py writes from the user's ROM into
# build/generated, an instruction at a time (the program running natively before the decompiler exists).
# Its data is the assets' (runtime/src/game.c): it opens no ROM; nothing of MAME's goes into it
option(TMNT_SCAFFOLD "Build the 68000 translation scaffold (tmnt_headless)" OFF)
file(GLOB TMNT_GENERATED CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/build/generated/*.c)
if(TMNT_SCAFFOLD AND TMNT_GENERATED AND TMNT_SOUND_PROGRAM)
	add_library(tmnt_program STATIC runtime/src/m68000.c runtime/src/tasks.c runtime/src/board_code.c
		runtime/src/game.c runtime/src/assets_pack.c ${TMNT_GENERATED})
	target_compile_definitions(tmnt_program PRIVATE TMNT_TRANSLATION_SCAFFOLD)
	target_include_directories(tmnt_program PUBLIC runtime/include ${CMAKE_SOURCE_DIR}/build/generated)
	target_link_libraries(tmnt_program PUBLIC tmnt_runtime tmnt_sound)
	if(MSVC)
		target_compile_options(tmnt_program PRIVATE /bigobj)
	endif()

	add_executable(tmnt_headless ports/headless/main.c)
	target_link_libraries(tmnt_headless PRIVATE tmnt_program)
	if(NOT TMNT_WINDOW_PROGRAM)
		set(TMNT_WINDOW_PROGRAM tmnt_program)
	endif()
elseif(TMNT_SCAFFOLD)
	message(STATUS "No generated program in build/generated (tools/recompile.py) or no sound program in src/sound: no scaffold")
endif()

# SDL_GameControllerDB (ports/sdl/controllerdb, zlib License): the community's mappings of game controllers, this
# platform's lines built into the window port's games on the computers and Android (a player's report: an Nvidia
# Shield's PS4 and Xbox controllers); the Switch and the Anbernic keep their own controls. TMNT_CONTROLLER_DB to
# whatever links it: main.c gives SDL the mappings as it starts
if(TMNT_WINDOW_PROGRAM AND NOT TMNT_SWITCH AND NOT TMNT_ANBERNIC AND NOT TMNT_PANDORY)
	if(TMNT_ANDROID)
		set(TMNT_CONTROLLER_PLATFORM "Android")
	elseif(TMNT_IOS)
		set(TMNT_CONTROLLER_PLATFORM "iOS")
	elseif(APPLE)
		set(TMNT_CONTROLLER_PLATFORM "Mac OS X")
	elseif(WIN32)
		set(TMNT_CONTROLLER_PLATFORM "Windows")
	else()
		set(TMNT_CONTROLLER_PLATFORM "Linux")
	endif()
	set(TMNT_CONTROLLER_DB_C ${CMAKE_BINARY_DIR}/controller_db.c)
	add_custom_command(OUTPUT ${TMNT_CONTROLLER_DB_C}
		COMMAND ${CMAKE_COMMAND} -DDB=${CMAKE_SOURCE_DIR}/ports/sdl/controllerdb/gamecontrollerdb.txt
			"-DPLATFORM=${TMNT_CONTROLLER_PLATFORM}" -DOUT=${TMNT_CONTROLLER_DB_C}
			-P ${CMAKE_SOURCE_DIR}/ports/sdl/controllerdb/embed.cmake
		DEPENDS ${CMAKE_SOURCE_DIR}/ports/sdl/controllerdb/gamecontrollerdb.txt
			${CMAKE_SOURCE_DIR}/ports/sdl/controllerdb/embed.cmake
		COMMENT "SDL_GameControllerDB's mappings for ${TMNT_CONTROLLER_PLATFORM}"
		VERBATIM)
	add_library(tmnt_controller_db STATIC ${TMNT_CONTROLLER_DB_C})
	set_target_properties(tmnt_controller_db PROPERTIES POSITION_INDEPENDENT_CODE ON)
	target_compile_definitions(tmnt_controller_db INTERFACE TMNT_CONTROLLER_DB)
endif()

# The game in a window (ports/sdl): the decompiled game, or the scaffold where there is none yet. SDL 3 from the
# system, or on Windows its development package for Visual C++ unpacked in build/downloads/sdl3, a library beside
# the executable; or, with TMNT_STATIC_SDL, SDL built from its own source into the executable
if(TMNT_WINDOW_PROGRAM AND TMNT_SWITCH)
	include(ports/switch/switch.cmake)
elseif(TMNT_WINDOW_PROGRAM AND TMNT_ANDROID)
	include(ports/android/android.cmake)
elseif(TMNT_WINDOW_PROGRAM AND TMNT_ANBERNIC)
	include(ports/anbernic/anbernic.cmake)
elseif(TMNT_WINDOW_PROGRAM AND TMNT_PANDORY)
	include(ports/pandory/pandory.cmake)
elseif(TMNT_WINDOW_PROGRAM AND TMNT_IOS)
	include(ports/ios/ios.cmake)
elseif(TMNT_WINDOW_PROGRAM)
	if(TMNT_STATIC_SDL)
		include(FetchContent)
		FetchContent_Declare(SDL3 URL ${TMNT_SDL_URL} URL_HASH SHA256=${TMNT_SDL_SHA256})
		set(SDL_SHARED OFF CACHE BOOL "" FORCE)
		set(SDL_STATIC ON CACHE BOOL "" FORCE)
		set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
		# (MSVC: the C runtime inside, as the game's, by CMAKE_MSVC_RUNTIME_LIBRARY above)
		FetchContent_MakeAvailable(SDL3)
		set(TMNT_SDL SDL3::SDL3-static)
		set(SDL3_FOUND TRUE)
	else()
		set(TMNT_SDL_UNPACKED "")
		if(WIN32)
			file(GLOB TMNT_SDL_UNPACKED ${CMAKE_SOURCE_DIR}/build/downloads/sdl3/SDL3-*/cmake)
		endif()
		find_package(SDL3 CONFIG QUIET HINTS ${TMNT_SDL_UNPACKED})
		set(TMNT_SDL SDL3::SDL3)
	endif()
	if(SDL3_FOUND)
		# the arcade game, "TMNT Arcade" its executable and its window. Its first run takes the assets out of the
		# player's ROM set (ports/sdl/first_run.c, tmnt_extract), its window written with Kenney Mini (CC0,
		# ports/sdl/font), a picture beside the executable
		add_executable(tmnt WIN32 MACOSX_BUNDLE ports/sdl/main.c ports/sdl/first_run.c ports/sdl/letters.c
			ports/sdl/font/font.bmp)
		target_link_libraries(tmnt PRIVATE ${TMNT_WINDOW_PROGRAM} tmnt_extract tmnt_controller_db ${TMNT_SDL})
		set_target_properties(tmnt PROPERTIES OUTPUT_NAME "TMNT Arcade"
			MACOSX_BUNDLE_BUNDLE_NAME "TMNT Arcade" MACOSX_BUNDLE_GUI_IDENTIFIER io.github.cheviman.tmnt-arcade
			MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION} MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION})
		# (its pictures beside it; in the .app's Resources on macOS, where SDL_GetBasePath finds them)
		set_source_files_properties(ports/sdl/font/font.bmp ports/sdl/prompts/input_prompts.bmp
			console/art/chevimanports.bmp ports/sdl/icon/tmnt.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
		if(NOT APPLE)
			add_custom_command(TARGET tmnt POST_BUILD
				COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp
					$<TARGET_FILE_DIR:tmnt>)
		endif()
		if(WIN32 AND NOT TMNT_STATIC_SDL)
			add_custom_command(TARGET tmnt POST_BUILD
				COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:tmnt>)
		endif()

		# the executable's icon on Windows (tools/make_icon.py, ports/sdl/icon): a resource, which SDL gives the
		# window too. A picture of the player's own in its place where this computer has one (TMNT_PC_ICON, else
		# local/icon_pc.png: local/ holds the player's own pictures, never committed), made an .ico here. (The
		# icon's .png goes beside the Linux executables, its .icns in the macOS .apps)
		set(TMNT_PC_ICON "" CACHE FILEPATH "The executable's icon on Windows: a picture of the player's own")
		set(TMNT_PC_PICTURE ${TMNT_PC_ICON})
		if(NOT TMNT_PC_PICTURE AND EXISTS ${CMAKE_SOURCE_DIR}/local/icon_pc.png)
			set(TMNT_PC_PICTURE ${CMAKE_SOURCE_DIR}/local/icon_pc.png)
		endif()
		set(TMNT_ICON_RC ${CMAKE_SOURCE_DIR}/ports/sdl/icon/tmnt.rc)
		if(WIN32 AND TMNT_PC_PICTURE AND Python3_FOUND)
			# (made as CMake configures: again when the picture changes. A name of its own, so its compiled resource
			# is not the project's icon's: going from one to the other links the other)
			set(TMNT_OWN_ICON ${CMAKE_BINARY_DIR}/icon)
			execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/make_icon.py --ico
				${TMNT_PC_PICTURE} ${TMNT_OWN_ICON}/own_icon.ico RESULT_VARIABLE TMNT_OWN_ICON_MADE)
			set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${TMNT_PC_PICTURE})
			if(TMNT_OWN_ICON_MADE EQUAL 0)
				file(WRITE ${TMNT_OWN_ICON}/own_icon.rc
					"// the player's own picture (CMakeLists.txt)\n1 ICON \"own_icon.ico\"\n")
				set(TMNT_ICON_RC ${TMNT_OWN_ICON}/own_icon.rc)
				message(STATUS "The executable's icon: ${TMNT_PC_PICTURE}")
			else()
				message(WARNING "${TMNT_PC_PICTURE} could not be made an icon (tools/make_icon.py): the project's is used")
			endif()
		endif()
		if(WIN32)
			target_sources(tmnt PRIVATE ${TMNT_ICON_RC})
		elseif(APPLE)
			target_sources(tmnt PRIVATE ports/sdl/icon/tmnt.icns)
			set_target_properties(tmnt PROPERTIES MACOSX_BUNDLE_ICON_FILE tmnt.icns)
			# (first_run.c's app_folder: the folder a translocated .app was put in, CoreFoundation's URLs)
			target_link_libraries(tmnt PRIVATE "-framework CoreFoundation")
		else()
			add_custom_command(TARGET tmnt POST_BUILD    # (Linux: the window's icon, tmnt.png beside it)
				COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/sdl/icon/tmnt.png
					$<TARGET_FILE_DIR:tmnt>)
		endif()

		# the console version beside it, "TMNT" its executable and its window (console/PLAN.md): the same window
		# port with the console's menus, its settings in tmnt.ini and its controls in controls.ini beside it
		# (ports/sdl/controls.c), OPTIONS > CONTROLS drawing the keys and buttons with Kenney's Input Prompts Pixel
		# (CC0, ports/sdl/prompts), and the ChevimanPorts splash after the presentation (console/art), pictures beside
		# the executable
		if(TARGET tmnt_console_game)
			add_executable(tmnt_console WIN32 MACOSX_BUNDLE ports/sdl/main.c ports/sdl/first_run.c
				ports/sdl/letters.c ports/sdl/controls.c ports/sdl/font/font.bmp ports/sdl/prompts/input_prompts.bmp
				console/art/chevimanports.bmp)
			target_link_libraries(tmnt_console PRIVATE tmnt_console_game tmnt_extract tmnt_controller_db ${TMNT_SDL})
			set_target_properties(tmnt_console PROPERTIES OUTPUT_NAME "TMNT"
				MACOSX_BUNDLE_BUNDLE_NAME "TMNT" MACOSX_BUNDLE_GUI_IDENTIFIER io.github.cheviman.tmnt
				MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION} MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION})
			if(NOT APPLE)
				add_custom_command(TARGET tmnt_console POST_BUILD
					COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp
						${CMAKE_SOURCE_DIR}/ports/sdl/prompts/input_prompts.bmp ${CMAKE_SOURCE_DIR}/console/art/chevimanports.bmp
						$<TARGET_FILE_DIR:tmnt_console>)
			endif()
			if(WIN32 AND NOT TMNT_STATIC_SDL)
				add_custom_command(TARGET tmnt_console POST_BUILD
					COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:tmnt_console>)
			endif()
			if(WIN32)
				target_sources(tmnt_console PRIVATE ${TMNT_ICON_RC})
			elseif(APPLE)
				target_sources(tmnt_console PRIVATE ports/sdl/icon/tmnt.icns)
				set_target_properties(tmnt_console PROPERTIES MACOSX_BUNDLE_ICON_FILE tmnt.icns)
				# (main.c's mac_full_screen: the window's NSWindow asked by Objective-C's runtime, libobjc)
				target_link_libraries(tmnt_console PRIVATE "-framework CoreFoundation" objc)
			else()
				add_custom_command(TARGET tmnt_console POST_BUILD
					COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/sdl/icon/tmnt.png
						$<TARGET_FILE_DIR:tmnt_console>)
			endif()
		endif()

		# TMNT NSP (ports/switch/nsp, outrunners-port's): on the player's computer, TMNT's and TMNT Arcade's .nsps out of
		# the Switch builds' pieces (the folder switch beside it), the player's ROM set (its assets pack, as the first
		# run makes it: the game's own extraction and pack) and the player's console keys. Its window when it is
		# started with nothing (SDL with a main of its own: a console program), its letters (font.bmp) beside it; the
		# folder dialog COM's on Windows
		add_executable(tmnt_nsp ports/switch/nsp/main.c ports/switch/nsp/make_nsp.c ports/switch/nsp/crypto.c
			ports/switch/nsp/formats.c ports/switch/nsp/rom_pack.c ports/switch/nsp/window.c
			ports/switch/nsp/folder_dialog.c ports/sdl/letters.c)
		target_include_directories(tmnt_nsp PRIVATE ports/sdl)
		target_compile_definitions(tmnt_nsp PRIVATE TMNT_NSP_WINDOW)
		target_link_libraries(tmnt_nsp PRIVATE ${TMNT_WINDOW_PROGRAM} tmnt_extract ${TMNT_SDL})
		set_target_properties(tmnt_nsp PROPERTIES OUTPUT_NAME "TMNT NSP")
		if(WIN32)
			target_link_libraries(tmnt_nsp PRIVATE ole32 shell32 uuid)
		endif()
		add_custom_command(TARGET tmnt_nsp POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp
				$<TARGET_FILE_DIR:tmnt_nsp>)

		# TMNT APK (ports/android/apk, outrunners-port's): on the player's computer, TMNT's and TMNT Arcade's APKs out of
		# the Android builds (android/tmnt-base.apk and tmnt-arcade-base.apk beside it) with the assets pack of the
		# player's ROM set (TMNT NSP's rom_pack.c) and the player's icon, signed with a key of the player's own made
		# once (v2's signature, no Java nor Android SDK on the player's computer). Its window as TMNT NSP's
		add_executable(tmnt_apk_maker ports/android/apk/main.c ports/android/apk/make_apk.c ports/android/apk/zip.c
			ports/android/apk/sign.c ports/android/apk/key.c ports/android/apk/ecdsa.c ports/switch/nsp/crypto.c
			ports/switch/nsp/rom_pack.c ports/android/apk/window.c ports/switch/nsp/folder_dialog.c ports/sdl/letters.c)
		target_include_directories(tmnt_apk_maker PRIVATE ports/switch/nsp ports/sdl)
		target_compile_definitions(tmnt_apk_maker PRIVATE TMNT_APK_WINDOW
			[[FOLDER_TITLE="The folder for TMNT.apk and TMNT Arcade.apk"]])
		target_link_libraries(tmnt_apk_maker PRIVATE ${TMNT_WINDOW_PROGRAM} tmnt_extract ${TMNT_SDL})
		set_target_properties(tmnt_apk_maker PROPERTIES OUTPUT_NAME "TMNT APK")
		if(WIN32)
			target_link_libraries(tmnt_apk_maker PRIVATE bcrypt ole32 shell32 uuid)    # (BCryptGenRandom: the key)
		endif()

		# TMNT Anbernic (ports/anbernic/maker, outrunners-port's): on the player's computer, the folder PORTS for an
		# Anbernic H700 handheld's card out of the games' Anbernic build (the folder anbernic beside it) and the assets
		# pack of the player's ROM set (TMNT NSP's rom_pack.c). Its window as TMNT NSP's
		add_executable(tmnt_anbernic_maker ports/anbernic/maker/main.c ports/anbernic/maker/make_ports.c
			ports/switch/nsp/rom_pack.c ports/anbernic/maker/window.c ports/switch/nsp/folder_dialog.c ports/sdl/letters.c)
		target_include_directories(tmnt_anbernic_maker PRIVATE ports/switch/nsp ports/sdl)
		target_compile_definitions(tmnt_anbernic_maker PRIVATE TMNT_ANBERNIC_WINDOW
			[[FOLDER_TITLE="The folder for PORTS (the card's Roms)"]])
		target_link_libraries(tmnt_anbernic_maker PRIVATE ${TMNT_WINDOW_PROGRAM} tmnt_extract ${TMNT_SDL})
		set_target_properties(tmnt_anbernic_maker PROPERTIES OUTPUT_NAME "TMNT Anbernic")
		if(WIN32)
			target_link_libraries(tmnt_anbernic_maker PRIVATE ole32 shell32 uuid)
		endif()

		# The Windows package (tmnt_package): what a player downloads, build/package/tmnt-windows-x64.zip, a folder
		# tmnt with TMNT Arcade.exe and TMNT.exe, the console version (SDL and the C runtime inside them), and the
		# font.bmp they write with, the keys' and buttons' pictures of TMNT's CONTROLS (input_prompts.bmp), TMNT's
		# ChevimanPorts splash (chevimanports.bmp), the package's README.txt and recomplauncher.json (docs/package: how
		# RecompLauncher sets TMNT up, starts it and shows its settings), the project's LICENSE.txt, and licenses/ with the terms of what is in
		# it or what it follows: MAME's and ymfm's (the board's video and sound), arcade-lan's (TMNT's LAN game),
		# SDL's, SDL_GameControllerDB's and Kenney's. The two games alone (Sebas, 09-11-2026: the devices in
		# packages of their own, with their makers: the CI's devices job, ports/pack_devices.py). Nothing of the ROM
		# set: the game takes its assets out of the player's on its first run
		if(WIN32 AND TMNT_STATIC_SDL AND TARGET tmnt_console)
			set(TMNT_PACKAGE_DIR ${CMAKE_SOURCE_DIR}/build/package)
			set(TMNT_PACKAGE_NAME tmnt-windows-x64)
			set(TMNT_PACKED ${TMNT_PACKAGE_DIR}/tmnt)
			set(TMNT_PACKED_LAN "")    # (arcade-lan's terms, where TMNT has its LAN game)
			if(TARGET arcade_lan)
				set(TMNT_PACKED_LAN COMMAND ${CMAKE_COMMAND} -E copy ${ARCADE_LAN_DIR}/LICENSE
					${TMNT_PACKED}/licenses/arcade-lan.txt)
			endif()
			file(MAKE_DIRECTORY ${TMNT_PACKAGE_DIR})
			add_custom_target(tmnt_package
				COMMAND ${CMAKE_COMMAND} -E rm -rf ${TMNT_PACKED} ${TMNT_PACKAGE_DIR}/${TMNT_PACKAGE_NAME}.zip
				COMMAND ${CMAKE_COMMAND} -E make_directory ${TMNT_PACKED}/licenses
				COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:tmnt> $<TARGET_FILE:tmnt_console>
					${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp ${CMAKE_SOURCE_DIR}/ports/sdl/prompts/input_prompts.bmp
					${CMAKE_SOURCE_DIR}/console/art/chevimanports.bmp ${TMNT_PACKED}
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/docs/package/README.txt ${TMNT_PACKED}/README.txt
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/docs/package/recomplauncher.json
					${TMNT_PACKED}/recomplauncher.json
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/LICENSE ${TMNT_PACKED}/LICENSE.txt
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/docs/package/licenses/MAME.txt
					${TMNT_PACKED}/licenses/MAME.txt
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/tools/core/konami/reference/ymfm/LICENSE
					${TMNT_PACKED}/licenses/ymfm.txt
				${TMNT_PACKED_LAN}
				COMMAND ${CMAKE_COMMAND} -E copy ${sdl3_SOURCE_DIR}/LICENSE.txt ${TMNT_PACKED}/licenses/SDL3.txt
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/ports/sdl/controllerdb/LICENSE
					${TMNT_PACKED}/licenses/SDL_GameControllerDB.txt
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/ports/sdl/font/License.txt
					${TMNT_PACKED}/licenses/Kenney-Mini.txt
				COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/ports/sdl/prompts/License.txt
					${TMNT_PACKED}/licenses/Kenney-Input-Prompts.txt
				COMMAND ${CMAKE_COMMAND} -E tar cf ${TMNT_PACKAGE_NAME}.zip --format=zip tmnt
				WORKING_DIRECTORY ${TMNT_PACKAGE_DIR}
				DEPENDS tmnt tmnt_console
				COMMENT "Packing TMNT Arcade and TMNT: build/package/${TMNT_PACKAGE_NAME}.zip"
				VERBATIM)
		endif()
	else()
		# (a warning, not a status line: a player's report, the five executables a build with no SDL leaves were
		# taken for the games)
		message(WARNING "No SDL 3: the games (TMNT Arcade and TMNT) are not built, only the development tools "
			"(tmnt_game_headless and tmnt_console_headless run the game with no window for the checks, and close). "
			"-DTMNT_STATIC_SDL=ON builds SDL ${TMNT_SDL_VERSION} from its source into the games, as the releases do; "
			"or SDL 3 from the system, on Windows its development package for Visual C++ unpacked in "
			"build/downloads/sdl3 (build/downloads/sdl3/SDL3-3.x.y/cmake)")
	endif()
endif()

# The reference tools: the original program on MAME's cores (tools/core/konami/reference)
if(TMNT_PANDORY)
	set(TMNT_REFERENCE_TOOLS_DEFAULT OFF)    # (a development tool: the Pandory DX's build has none)
else()
	set(TMNT_REFERENCE_TOOLS_DEFAULT ON)
endif()
option(TMNT_REFERENCE_TOOLS "Build the MAME-based reference tools" ${TMNT_REFERENCE_TOOLS_DEFAULT})
if(TMNT_REFERENCE_TOOLS)
	if(NOT Python3_FOUND)
		message(FATAL_ERROR "The reference tools need Python 3 (MAME's 68000 core is written by m68000gen.py)")
	endif()
	set(K_GAME_RUNTIME tmnt_rom_set)
	include(${CMAKE_SOURCE_DIR}/tools/core/konami/reference/reference.cmake)

	# the first run's check (ports/headless/assets_check.c): the assets the C takes out of a ROM set compared file
	# by file with extract_assets.py's. A development tool, as the reference: the game's executables do not carry it
	add_executable(tmnt_assets_check ports/headless/assets_check.c)
	target_link_libraries(tmnt_assets_check PRIVATE tmnt_extract)
endif()
