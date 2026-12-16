# Name:        android.cmake
# Description: the Android build (the NDK's toolchain): TMNT and TMNT Arcade, each its libmain.so beside SDL's, both
#              from their source, and the APKs around them: each game's for TMNT APK, and this computer's own
# Version:     0.2.0
# Created:     06-11-2026
# Modified:    07-11-2026
# Author:      Sebastian Toyos
#
# Included by CMakeLists.txt when the toolchain is the NDK's (build/cmake/android.toolchain.cmake, with ANDROID_ABI and
# ANDROID_PLATFORM), as outrunners-port's. Both games are the computers' builds with their picture fixed (TMNT's WIDE
# as the phone's screen is: TMNT_SCREEN_WIDE), no EXIT in TMNT's menu (TMNT_SYSTEM_EXIT: Android's home leaves it) and
# the touch screen's controls (TMNT_TOUCH, ports/sdl/touch.c), each in a libmain.so, which SDL's activity starts (its
# Java, from SDL's source). The APKs are put together without Gradle, by the SDK's own tools: javac and d8 (the Java),
# aapt2 (the manifest, the icon, the assets), aapt (the libraries and the Java in), zipalign and apksigner. Android
# makes nothing from the ROM set: an APK carries the assets pack taken out of the player's ROM set on a computer, so it
# is its player's alone and never shared. Of each game, two:
#   build/bin/android/<game>-base.apk    the game without a pack or a signature: TMNT APK (ports/android/apk) makes the
#                                        player's APK of it, on their computer
#   build/bin/android/<Game>-debug.apk   this computer's own, with its pack (build/bin/tmnt.assets), signed with the
#                                        debug key of its Android tools (~/.android/debug.keystore, which keytool
#                                        makes when there is none; the same key each time, so a new APK installs over
#                                        the last one and keeps what the game wrote)
# Each APK has the libraries of two ABIs, and Android installs the one its device runs: this build's (ANDROID_ABI,
# arm64-v8a: the phones, the tablets, the Shield) and 32-bit ARM's (armeabi-v7a: the Chromecast with Google TV, whose
# Android is 32-bit on a 64-bit chip, and older phones), built by a build of its own of the same source (the NDK builds
# one ABI at a time) in build/<this>/abi/armeabi-v7a, with TMNT_ANDROID_LIBRARIES_ONLY: its libraries alone.

target_compile_definitions(tmnt_console_game PUBLIC TMNT_HANDHELD TMNT_SYSTEM_EXIT TMNT_SCREEN_WIDE TMNT_TOUCH)

set(TMNT_ANDROID_VERSION ${PROJECT_VERSION})
math(EXPR TMNT_ANDROID_VERSION_CODE    # (major * 10000 + minor * 100 + patch)
	"${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
set(TMNT_ANDROID_TARGET_SDK 35)
set(TMNT_ANDROID_MIN_SDK 24)    # (Android 7: the APK's signature is v2's alone, as TMNT APK signs it)
string(REGEX MATCH "[0-9]+" TMNT_ANDROID_PLATFORM_LEVEL "${ANDROID_PLATFORM}")
if(TMNT_ANDROID_PLATFORM_LEVEL GREATER TMNT_ANDROID_MIN_SDK)
	set(TMNT_ANDROID_MIN_SDK ${TMNT_ANDROID_PLATFORM_LEVEL})
endif()
set(TMNT_ANDROID_ICON "" CACHE FILEPATH
	"The launcher's icon: a square picture of the player's own (JPEG or PNG), instead of the project's")
set(TMNT_ANDROID_KEYSTORE "" CACHE FILEPATH "The key the APKs are signed with (by default the debug one)")
if(NOT TMNT_ANDROID_ICON AND EXISTS ${CMAKE_SOURCE_DIR}/local/icon_android.png)
	set(TMNT_ANDROID_ICON ${CMAKE_SOURCE_DIR}/local/icon_android.png)    # (local/: the player's own pictures, never in
endif()                                                                  #  the repository)

# SDL from its source, the computers' version (CMakeLists.txt's TMNT_SDL_VERSION; FETCHCONTENT_SOURCE_DIR_SDL3 picks a
# copy already here): its library, libSDL3.so, and its Java
include(FetchContent)
FetchContent_Declare(SDL3 URL ${TMNT_SDL_URL} URL_HASH SHA256=${TMNT_SDL_SHA256})
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(SDL3)

# A game's libmain.so: 'target', the window port's main.c and the sources after 'program' besides, on 'program'
function(tmnt_android_library target program)
	add_library(${target} SHARED ports/sdl/main.c ports/sdl/letters.c ports/sdl/touch.c ${ARGN})
	# (tmnt_extract: the assets out of the player's tmnt.zip in the app's folder, for a release's APK, which carries
	# no pack: main.c's device_assets)
	target_link_libraries(${target} PRIVATE ${program} tmnt_extract tmnt_controller_db SDL3::SDL3)
	target_compile_definitions(${target} PRIVATE TMNT_HANDHELD TMNT_SYSTEM_EXIT TMNT_TOUCH)
	target_include_directories(${target} PRIVATE ports/sdl)
	set_target_properties(${target} PROPERTIES OUTPUT_NAME main LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${target})
endfunction()

# The build of one more ABI's libraries, for the APKs of the build that starts it (below): the games' libraries alone,
# no SDK, no Java, no APK
option(TMNT_ANDROID_LIBRARIES_ONLY "Build the games' libraries alone: one more ABI for another build's APKs" OFF)
if(TMNT_ANDROID_LIBRARIES_ONLY)
	tmnt_android_library(tmnt_android tmnt_console_game ports/sdl/controls.c)
	tmnt_android_library(tmnt_arcade_android ${TMNT_WINDOW_PROGRAM})
	return()
endif()

# The SDK around the NDK (sdk/ndk/<version>), else ANDROID_HOME: the platform's android.jar, the newest build-tools
if(DEFINED ENV{ANDROID_HOME})
	set(TMNT_ANDROID_SDK $ENV{ANDROID_HOME})
else()
	get_filename_component(TMNT_ANDROID_SDK ${ANDROID_NDK}/../.. ABSOLUTE)
endif()
set(TMNT_ANDROID_JAR ${TMNT_ANDROID_SDK}/platforms/android-${TMNT_ANDROID_TARGET_SDK}/android.jar)
if(NOT EXISTS ${TMNT_ANDROID_JAR})
	message(FATAL_ERROR "No android.jar of Android ${TMNT_ANDROID_TARGET_SDK} in the SDK (${TMNT_ANDROID_SDK})")
endif()
file(GLOB TMNT_BUILD_TOOLS LIST_DIRECTORIES true ${TMNT_ANDROID_SDK}/build-tools/*)
list(SORT TMNT_BUILD_TOOLS COMPARE NATURAL)
list(POP_BACK TMNT_BUILD_TOOLS TMNT_BUILD_TOOLS_DIR)
foreach(tool IN ITEMS aapt2 aapt zipalign d8 apksigner)
	string(TOUPPER ${tool} name)
	find_program(TMNT_${name} NAMES ${tool} ${tool}.bat HINTS ${TMNT_BUILD_TOOLS_DIR} NO_DEFAULT_PATH REQUIRED)
endforeach()

# Java 17 (JAVA_HOME): javac and jar for SDL's Java, keytool for the debug key; d8 and apksigner run with it
find_package(Java 17 COMPONENTS Development REQUIRED)
get_filename_component(TMNT_JAVA_BIN ${Java_JAVAC_EXECUTABLE} REALPATH)
get_filename_component(TMNT_JAVA_BIN ${TMNT_JAVA_BIN} DIRECTORY)
get_filename_component(TMNT_JAVA_HOME ${TMNT_JAVA_BIN} DIRECTORY)
find_program(TMNT_KEYTOOL keytool HINTS ${TMNT_JAVA_BIN} REQUIRED)
set(TMNT_WITH_JAVA ${CMAKE_COMMAND} -E env JAVA_HOME=${TMNT_JAVA_HOME})

set(TMNT_APK_WORK ${CMAKE_BINARY_DIR}/apk)

# SDL's Java, the activity that starts libmain.so: classes.dex, the same in both games
file(GLOB TMNT_SDL_JAVA ${sdl3_SOURCE_DIR}/android-project/app/src/main/java/org/libsdl/app/*.java)
add_custom_command(OUTPUT ${TMNT_APK_WORK}/dex/classes.dex
	COMMAND ${CMAKE_COMMAND} -E rm -rf ${TMNT_APK_WORK}/classes ${TMNT_APK_WORK}/dex
	COMMAND ${CMAKE_COMMAND} -E make_directory ${TMNT_APK_WORK}/classes ${TMNT_APK_WORK}/dex
	COMMAND ${Java_JAVAC_EXECUTABLE} -source 8 -target 8 -Xlint:-options -nowarn -encoding UTF-8
		-bootclasspath ${TMNT_ANDROID_JAR} -classpath ${TMNT_BUILD_TOOLS_DIR}/core-lambda-stubs.jar
		-d ${TMNT_APK_WORK}/classes ${TMNT_SDL_JAVA}    # (the stubs: the lambdas' LambdaMetafactory)
	COMMAND ${Java_JAR_EXECUTABLE} cf ${TMNT_APK_WORK}/classes.jar -C ${TMNT_APK_WORK}/classes .
	COMMAND ${TMNT_WITH_JAVA} ${TMNT_D8} --release --min-api ${TMNT_ANDROID_MIN_SDK} --lib ${TMNT_ANDROID_JAR}
		--output ${TMNT_APK_WORK}/dex ${TMNT_APK_WORK}/classes.jar
	DEPENDS ${TMNT_SDL_JAVA}
	COMMENT "SDL's Java: classes.dex"
	VERBATIM)

file(GLOB_RECURSE TMNT_ANDROID_RES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/ports/android/res/*)

# The ABIs in the APKs: this build's and TMNT_ANDROID_MORE_ABIS', each of those a build of its own (ExternalProject,
# its libraries alone), always run: its own build tells what changed
set(TMNT_ANDROID_MORE_ABIS armeabi-v7a CACHE STRING "The ABIs whose libraries go into the APKs beside this build's")
set(TMNT_MORE_ABIS ${TMNT_ANDROID_MORE_ABIS})
list(REMOVE_ITEM TMNT_MORE_ABIS ${ANDROID_ABI})
set(TMNT_APK_LIBRARIES "")    # (as the APK has them: lib/<ABI>/<library>)
foreach(abi IN LISTS ANDROID_ABI TMNT_MORE_ABIS)
	list(APPEND TMNT_APK_LIBRARIES lib/${abi}/libmain.so lib/${abi}/libSDL3.so)
endforeach()
include(ExternalProject)
foreach(abi IN LISTS TMNT_MORE_ABIS)
	set(dir ${CMAKE_BINARY_DIR}/abi/${abi})
	ExternalProject_Add(tmnt_android_${abi}
		SOURCE_DIR ${CMAKE_SOURCE_DIR}
		BINARY_DIR ${dir}
		CMAKE_GENERATOR ${CMAKE_GENERATOR}
		CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DANDROID_ABI=${abi} -DANDROID_PLATFORM=${ANDROID_PLATFORM}
			-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM} -DTMNT_REFERENCE_TOOLS=OFF
			-DTMNT_ANDROID_LIBRARIES_ONLY=ON -DTMNT_BIN_DIR=${dir}/bin -DFETCHCONTENT_SOURCE_DIR_SDL3=${sdl3_SOURCE_DIR}
			-DARCADE_LAN_DIR=${ARCADE_LAN_DIR}
		BUILD_COMMAND ${CMAKE_COMMAND} --build ${dir} --target tmnt_android tmnt_arcade_android
		INSTALL_COMMAND ""
		BUILD_ALWAYS TRUE
		BUILD_BYPRODUCTS ${dir}/tmnt_android/libmain.so ${dir}/tmnt_arcade_android/libmain.so
			${dir}/_deps/sdl3-build/libSDL3.so)
endforeach()

# The key this computer's APKs are signed with: the debug key of its Android tools (made once)
if(TMNT_ANDROID_KEYSTORE)
	set(TMNT_KEYSTORE ${TMNT_ANDROID_KEYSTORE})
elseif(CMAKE_HOST_WIN32)
	file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.android/debug.keystore" TMNT_KEYSTORE)
else()
	set(TMNT_KEYSTORE $ENV{HOME}/.android/debug.keystore)
endif()
get_filename_component(TMNT_KEYSTORE_DIR ${TMNT_KEYSTORE} DIRECTORY)
set(TMNT_KEYSTORE_MADE "")
if(NOT EXISTS ${TMNT_KEYSTORE})    # (one this computer's Android tools made already is kept as it is)
	add_custom_command(OUTPUT ${TMNT_KEYSTORE}
		COMMAND ${CMAKE_COMMAND} -E make_directory ${TMNT_KEYSTORE_DIR}
		COMMAND ${TMNT_KEYTOOL} -genkeypair -keystore ${TMNT_KEYSTORE} -storepass android -alias androiddebugkey
			-keypass android -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
		COMMENT "The debug key: ${TMNT_KEYSTORE}"
		VERBATIM)
	set(TMNT_KEYSTORE_MADE ${TMNT_KEYSTORE})
endif()

set(TMNT_ANDROID_PACK ${TMNT_BIN_DIR}/tmnt.assets)
if(NOT EXISTS ${TMNT_ANDROID_PACK})
	message(STATUS "No assets pack at ${TMNT_ANDROID_PACK}: this computer's APKs get the games alone")
endif()
set(TMNT_ANDROID_OUTPUTS "")

# An APK's manifest, icon and assets, as aapt2 links them from the folder 'stage' (its res/ and assets/, which
# 'commands' fill; font.bmp and 'pictures' in assets/), then the game's files (in 'files') in and aligned: 'apk'
function(tmnt_apk apk stage manifest files pictures commands depends)
	add_custom_command(OUTPUT ${apk}
		COMMAND ${CMAKE_COMMAND} -E rm -rf ${stage}
		COMMAND ${CMAKE_COMMAND} -E make_directory ${stage}/assets
		COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/ports/android/res ${stage}/res
		COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp ${pictures} ${stage}/assets
		${commands}
		COMMAND ${TMNT_AAPT2} compile --dir ${stage}/res -o ${stage}/res.zip
		COMMAND ${TMNT_AAPT2} link -o ${stage}/linked.apk -I ${TMNT_ANDROID_JAR} --manifest ${manifest}
			--min-sdk-version ${TMNT_ANDROID_MIN_SDK} --target-sdk-version ${TMNT_ANDROID_TARGET_SDK}
			--version-code ${TMNT_ANDROID_VERSION_CODE} --version-name ${TMNT_ANDROID_VERSION}
			-A ${stage}/assets -0 assets ${stage}/res.zip    # (the pack stored: read in place, never unpacked)
		COMMAND ${CMAKE_COMMAND} -E chdir ${files} ${TMNT_AAPT} add ${stage}/linked.apk classes.dex ${TMNT_APK_LIBRARIES}
		COMMAND ${TMNT_ZIPALIGN} -p -f 4 ${stage}/linked.apk ${apk}
		DEPENDS ${manifest} ${TMNT_ANDROID_RES} ${CMAKE_SOURCE_DIR}/ports/sdl/font/font.bmp ${pictures} ${files}/classes.dex
			${TMNT_APK_LIBRARIES_IN_FILES} ${depends}
		COMMENT "The APK: ${apk}"
		VERBATIM)
endfunction()

# A game of Android: its libmain.so ('target', the window port's main.c and 'sources' besides), its manifest
# ('package', 'label'), its base APK (build/bin/android/'base'-base.apk) and this computer's ('debug'-debug.apk),
# both with 'pictures' in their assets (the console version's splash)
function(tmnt_android_game target program base debug package label pictures)
	tmnt_android_library(${target} ${program} ${ARGN})

	set(TMNT_ANDROID_PACKAGE ${package})
	set(TMNT_ANDROID_LABEL ${label})
	set(manifest ${TMNT_APK_WORK}/${base}/AndroidManifest.xml)
	configure_file(${CMAKE_SOURCE_DIR}/ports/android/AndroidManifest.xml.in ${manifest} @ONLY)

	# the game's files in its APKs: the libraries of every ABI (without their symbols: llvm-strip takes any) and the
	# Java, named as the APK has them
	set(files ${TMNT_APK_WORK}/${base}/files)
	set(this_abi ${files}/lib/${ANDROID_ABI})
	set(more_libraries "")
	set(more_depends "")
	foreach(abi IN LISTS TMNT_MORE_ABIS)
		set(dir ${CMAKE_BINARY_DIR}/abi/${abi})
		list(APPEND more_libraries
			COMMAND ${CMAKE_COMMAND} -E make_directory ${files}/lib/${abi}
			COMMAND ${CMAKE_STRIP} --strip-unneeded -o ${files}/lib/${abi}/libmain.so ${dir}/${target}/libmain.so
			COMMAND ${CMAKE_STRIP} --strip-unneeded -o ${files}/lib/${abi}/libSDL3.so ${dir}/_deps/sdl3-build/libSDL3.so)
		list(APPEND more_depends tmnt_android_${abi} ${dir}/${target}/libmain.so ${dir}/_deps/sdl3-build/libSDL3.so)
	endforeach()
	list(TRANSFORM TMNT_APK_LIBRARIES PREPEND ${files}/ OUTPUT_VARIABLE TMNT_APK_LIBRARIES_IN_FILES)
	add_custom_command(OUTPUT ${files}/classes.dex ${TMNT_APK_LIBRARIES_IN_FILES}
		COMMAND ${CMAKE_COMMAND} -E rm -rf ${files}
		COMMAND ${CMAKE_COMMAND} -E make_directory ${this_abi}
		COMMAND ${CMAKE_STRIP} --strip-unneeded -o ${this_abi}/libmain.so $<TARGET_FILE:${target}>
		COMMAND ${CMAKE_STRIP} --strip-unneeded -o ${this_abi}/libSDL3.so $<TARGET_FILE:SDL3::SDL3>
		${more_libraries}
		COMMAND ${CMAKE_COMMAND} -E copy ${TMNT_APK_WORK}/dex/classes.dex ${files}
		DEPENDS ${target} SDL3-shared ${TMNT_APK_WORK}/dex/classes.dex ${more_depends}
		COMMENT "${label}'s libraries (${ANDROID_ABI} ${TMNT_MORE_ABIS}) and Java"
		VERBATIM)

	# its base APK, for TMNT APK (ports/android/apk), which puts the player's assets pack in it (and their icon,
	# ic_launcher_own.xml and the picture in ic_launcher_art's place), and signs it: no pack, no signature
	set(base_apk ${TMNT_BIN_DIR}/android/${base}-base.apk)
	tmnt_apk(${base_apk} ${TMNT_APK_WORK}/${base}/base ${manifest} ${files} "${pictures}" "" "")

	# this computer's own: its assets pack, its icon (TMNT_ANDROID_ICON, as TMNT APK puts it) and the debug key
	set(stage ${TMNT_APK_WORK}/${base}/player)
	set(extra "")
	set(extra_files "")
	if(EXISTS ${TMNT_ANDROID_PACK})
		list(APPEND extra COMMAND ${CMAKE_COMMAND} -E copy ${TMNT_ANDROID_PACK} ${stage}/assets)
		list(APPEND extra_files ${TMNT_ANDROID_PACK})
	endif()
	if(TMNT_ANDROID_ICON)
		get_filename_component(type ${TMNT_ANDROID_ICON} LAST_EXT)
		string(TOLOWER ${type} type)
		set(mipmap ${stage}/res/mipmap-xxxhdpi)
		list(APPEND extra
			COMMAND ${CMAKE_COMMAND} -E rm -f ${mipmap}/ic_launcher.png ${mipmap}/ic_launcher_art.png
			COMMAND ${CMAKE_COMMAND} -E copy ${TMNT_ANDROID_ICON} ${mipmap}/ic_launcher${type}
			COMMAND ${CMAKE_COMMAND} -E copy ${TMNT_ANDROID_ICON} ${mipmap}/ic_launcher_art${type}
			COMMAND ${CMAKE_COMMAND} -E copy ${stage}/res/mipmap-anydpi-v26/ic_launcher_own.xml
				${stage}/res/mipmap-anydpi-v26/ic_launcher.xml)
		list(APPEND extra_files ${TMNT_ANDROID_ICON})
	endif()
	tmnt_apk(${TMNT_APK_WORK}/${base}/player.apk ${stage} ${manifest} ${files} "${pictures}" "${extra}" "${extra_files}")
	set(debug_apk ${TMNT_BIN_DIR}/android/${debug}-debug.apk)    # (not TMNT APK's own)
	add_custom_command(OUTPUT ${debug_apk}
		COMMAND ${TMNT_WITH_JAVA} ${TMNT_APKSIGNER} sign --ks ${TMNT_KEYSTORE} --ks-pass pass:android
			--ks-key-alias androiddebugkey --key-pass pass:android --out ${debug_apk} ${TMNT_APK_WORK}/${base}/player.apk
		DEPENDS ${TMNT_APK_WORK}/${base}/player.apk ${TMNT_KEYSTORE_MADE}
		COMMENT "This computer's ${label}, signed: ${debug_apk}"
		VERBATIM)
	set(TMNT_ANDROID_OUTPUTS ${TMNT_ANDROID_OUTPUTS} ${base_apk} ${debug_apk} PARENT_SCOPE)
endfunction()

tmnt_android_game(tmnt_android tmnt_console_game tmnt TMNT io.github.cheviman.tmnt "TMNT"
	${CMAKE_SOURCE_DIR}/console/art/chevimanports.bmp ports/sdl/controls.c)
tmnt_android_game(tmnt_arcade_android ${TMNT_WINDOW_PROGRAM} tmnt-arcade TMNT-Arcade io.github.cheviman.tmnt.arcade
	"TMNT Arcade" "")
add_custom_target(tmnt_apks ALL DEPENDS ${TMNT_ANDROID_OUTPUTS})
