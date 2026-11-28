# Mbed CE build for the Remora FlexiHAL firmware.
#
# Sources are taken unchanged from ../Remora-OS5 (the Mbed Studio project), so both
# builds stay in sync. Only the target definition (custom_targets/) and the Mbed
# configuration (mbed_app.json5) live here.
#
#   ./build.sh                      (or see build.sh for the raw cmake commands)
#   docker build -t remora-ce docker && docker run --rm -v "$PWD/../../..":/work remora-ce
#
cmake_minimum_required(VERSION 3.19)
cmake_policy(VERSION 3.19...3.22)

option(FLEXIHAL_UF2 "Link at 0x08010000 (after the UF2 bootloader) instead of 0x08000000" OFF)
if(FLEXIHAL_UF2)
    set(MBED_APP_JSON_PATH mbed_app_uf2.json5)
else()
    set(MBED_APP_JSON_PATH mbed_app.json5)
endif()
set(CUSTOM_TARGETS_JSON_PATH custom_targets/custom_targets.json5)
if(NOT MBED_TARGET)
    set(MBED_TARGET FLEXIHAL CACHE STRING "Mbed target")
endif()
set(UPLOAD_METHOD_DEFAULT NONE)

include(mbed-os/tools/cmake/mbed_toolchain_setup.cmake)
project(RemoraFlexiHAL LANGUAGES C CXX ASM)
include(mbed_project_setup)

# Strip the checkout path from __FILE__ strings so builds are byte-identical
# wherever the repo is cloned (local, container, CI).
get_filename_component(REMORA_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
add_compile_options("-ffile-prefix-map=${REMORA_REPO_ROOT}/=")

add_subdirectory(custom_targets)
add_subdirectory(mbed-os)

set(REMORA_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../Remora-OS5)

file(GLOB_RECURSE REMORA_SOURCES CONFIGURE_DEPENDS
    ${REMORA_SRC}/*.cpp
    ${REMORA_SRC}/*.c
)
# Things the Mbed Studio build only picks up for other boards, or that the
# custom target here provides in Mbed CE form instead.
list(FILTER REMORA_SOURCES EXCLUDE REGEX "/TARGET_FLEXIHAL/")              # pins + clock come from custom_targets/ and Mbed CE
list(FILTER REMORA_SOURCES EXCLUDE REGEX "/TARGET_STM32F4/drivers/SDIO/")   # SDIO boards only (FlexiHAL uses SPI SD)
list(FILTER REMORA_SOURCES EXCLUDE REGEX "/lib/ArduinoJson6/")              # header-only
list(FILTER REMORA_SOURCES EXCLUDE REGEX "/mbed-os/")
list(FILTER REMORA_SOURCES EXCLUDE REGEX "/BUILD/")

# Mbed Studio puts every source directory on the include path, so the code
# uses bare includes ("pin.h", "pruThread.h", ...). Do the same here.
file(GLOB_RECURSE REMORA_HEADERS CONFIGURE_DEPENDS ${REMORA_SRC}/*.h)
list(FILTER REMORA_HEADERS EXCLUDE REGEX "/TARGET_FLEXIHAL/|/mbed-os/|/BUILD/|/lib/ArduinoJson6/ArduinoJson/")
# Mbed Studio also puts each TARGET_<label> directory on the path, so
# "drivers/pin/pin.h" resolves inside TARGET_STM32F446RE etc.
set(REMORA_INCLUDE_DIRS ${REMORA_SRC} ${REMORA_SRC}/TARGET_STM32F446RE ${REMORA_SRC}/TARGET_STM32F4)
foreach(h ${REMORA_HEADERS})
    get_filename_component(d ${h} DIRECTORY)
    list(APPEND REMORA_INCLUDE_DIRS ${d})
endforeach()
list(REMOVE_DUPLICATES REMORA_INCLUDE_DIRS)

# board_config.h lives next to the Mbed 5 PinNames.h in TARGET_FLEXIHAL; copy it
# out so that directory never ends up on the include path.
configure_file(${REMORA_SRC}/TARGET_FLEXIHAL/board_config.h ${CMAKE_CURRENT_BINARY_DIR}/flexihal/board_config.h COPYONLY)

add_executable(firmware ${REMORA_SOURCES})
# -iquote, not -I: these dirs are only for #include "..." (all the firmware uses).
# With -I, modules/debug/debug.h would shadow libstdc++'s <debug/debug.h>.
list(PREPEND REMORA_INCLUDE_DIRS ${CMAKE_CURRENT_BINARY_DIR}/flexihal)
foreach(d ${REMORA_INCLUDE_DIRS})
    target_compile_options(firmware PRIVATE "SHELL:-iquote ${d}")
endforeach()

# Shims for Mbed OS 5 APIs removed in Mbed CE (wait(), wait_ms())
target_compile_options(firmware PRIVATE "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/compat/mbed_os5_compat.h")

# Optimisation for the Remora sources only (Mbed CE itself stays at its Release
# profile's -Os). Set per source file so it lands after Mbed's -Os on the
# command line and wins. -Os matches Mbed's profile; -O2 trades some flash for
# speed in the base-thread ISR path.
set(REMORA_OPT "-Os" CACHE STRING "Optimisation flag for Remora sources (-Os, -O2, -O3)")
if(REMORA_OPT)
    set_source_files_properties(${REMORA_SOURCES} PROPERTIES COMPILE_OPTIONS "${REMORA_OPT}")
endif()

# Optional build-time overrides for the step pulse timing (see configuration.h)
set(STEP_LEN_TICKS "" CACHE STRING "Base periods STEP is held high (default from configuration.h)")
set(STEP_SPACE_TICKS "" CACHE STRING "Min base periods STEP is low (default from configuration.h)")
foreach(opt STEP_LEN_TICKS STEP_SPACE_TICKS)
    if(NOT "${${opt}}" STREQUAL "")
        if(NOT "${${opt}}" MATCHES "^[1-9][0-9]*$")
            message(FATAL_ERROR "${opt} must be a positive integer, got '${${opt}}'")
        endif()
        target_compile_definitions(firmware PRIVATE ${opt}=${${opt}})
    endif()
endforeach()

target_link_libraries(firmware
    mbed-baremetal
    mbed-storage-sd
    mbed-storage-fat
)

mbed_set_post_build(firmware)
