# Name:        linaro_armhf.cmake
# Description: CMake's toolchain for the Pandory DX (Rockchip RK3128, Cortex-A7, hard-float ARM Linux, glibc 2.26):
#              the Linaro GCC 6.3.1 of the pandorydx-toolchain repository (existing_toolchain_gcc_6.3.1_linaro)
# Version:     0.1.0
# Created:     13-11-2026
#
# Usage: cmake -S . -B build/pandory -G Ninja -DCMAKE_TOOLCHAIN_FILE=ports/pandory/linaro_armhf.cmake
#        -DTMNT_PANDORY=ON -DTMNT_PANDORY_SDK=/path/to/pandorydx-toolchain [-DCMAKE_BUILD_TYPE=Release]
# TMNT_PANDORY_SDK is the checkout of https://github.com/Poligraf/pandorydx-toolchain: its compiler, and the
# device's own libraries (libraries_from_pandoradx) the games are linked against.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

if(NOT TMNT_PANDORY_SDK)
	set(TMNT_PANDORY_SDK $ENV{TMNT_PANDORY_SDK})
endif()
if(NOT TMNT_PANDORY_SDK)
	set(TMNT_PANDORY_SDK /opt/pandorydx)
endif()
get_filename_component(TMNT_PANDORY_SDK ${TMNT_PANDORY_SDK} ABSOLUTE)
set(TMNT_PANDORY_SDK ${TMNT_PANDORY_SDK} CACHE PATH "pandorydx-toolchain's checkout")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES TMNT_PANDORY_SDK)

set(TMNT_PANDORY_GCC ${TMNT_PANDORY_SDK}/existing_toolchain_gcc_6.3.1_linaro)
set(CMAKE_C_COMPILER ${TMNT_PANDORY_GCC}/bin/arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER ${TMNT_PANDORY_GCC}/bin/arm-linux-gnueabihf-g++)
set(CMAKE_AR ${TMNT_PANDORY_GCC}/bin/arm-linux-gnueabihf-gcc-ar CACHE FILEPATH "")
set(CMAKE_RANLIB ${TMNT_PANDORY_GCC}/bin/arm-linux-gnueabihf-gcc-ranlib CACHE FILEPATH "")
set(CMAKE_STRIP ${TMNT_PANDORY_GCC}/bin/arm-linux-gnueabihf-strip CACHE FILEPATH "")
set(CMAKE_FIND_ROOT_PATH ${TMNT_PANDORY_GCC}/arm-linux-gnueabihf/libc)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# the RK3128: four Cortex-A7 with NEON and VFPv4 (the toolchain's own default is an A9's VFPv3-D16)
# -DTMNT_PANDORY_NEON=OFF: -mfpu=vfpv4, the same hardware floating point without NEON (the compiler then uses no NEON
# and the video's NEON tile rows are not built; the games' float maths, the sound's, is VFP either way)
if(DEFINED TMNT_PANDORY_NEON AND NOT TMNT_PANDORY_NEON)
	set(TMNT_PANDORY_FPU vfpv4)
else()
	set(TMNT_PANDORY_FPU neon-vfpv4)
endif()
set(TMNT_PANDORY_CPU "-mcpu=cortex-a7 -mfpu=${TMNT_PANDORY_FPU} -mfloat-abi=hard")
set(CMAKE_C_FLAGS_INIT "${TMNT_PANDORY_CPU}")
set(CMAKE_CXX_FLAGS_INIT "${TMNT_PANDORY_CPU}")
# -O3 (CMake's own Release): measured under qemu on the video, sprite and YM2151 code, 25 to 30 percent fewer
# instructions than -O2; -marm (ARM instead of the toolchain's Thumb-2) and -funroll-loops did not help. With
# -mfpu=neon-vfpv4 -O3 also turns loops into NEON code where it can
set(CMAKE_C_FLAGS_RELEASE "-O3 -DNDEBUG" CACHE STRING "")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG" CACHE STRING "")
