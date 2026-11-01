cmake_minimum_required(VERSION 3.20)

if(DEFINED ENV{CMAKE_BUILD_PARALLEL_LEVEL})
    if(NOT "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^[12]$")
        message(FATAL_ERROR
            "Azahar360 permits at most two compiler jobs. "
            "Set CMAKE_BUILD_PARALLEL_LEVEL to 1 or 2.")
    endif()
endif()

project(azahar360 VERSION 0.1.0 LANGUAGES C CXX)

# Compiles and links share one pool, so a bare Ninja invocation cannot run
# three compile/link processes even when a link becomes ready.
if(CMAKE_GENERATOR MATCHES "^Ninja")
    set(CMAKE_JOB_POOLS build=2)
    set(CMAKE_JOB_POOL_COMPILE build)
    set(CMAKE_JOB_POOL_LINK build)
endif()

option(AZAHAR360_BUILD_TESTS "Build CTest executables" ON)
option(AZAHAR360_BUILD_XBOX360 "Build the diagnostic Xbox 360 title" OFF)
option(AZAHAR360_ENABLE_SANITIZERS "Enable host address and undefined sanitizers" OFF)
set(AZAHAR360_BUILD_ID "foundation-local" CACHE STRING "Diagnostic build identifier")
set(AZAHAR360_SDK_COMMIT "unknown" CACHE STRING "Pinned xSDK commit")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(azahar360_common STATIC
    src/common/ini.cpp
    src/common/input_mapping.cpp
    src/common/layout.cpp
    src/common/paths.cpp
    src/common/video.cpp
)
target_include_directories(azahar360_common PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libretro"
)
target_compile_features(azahar360_common PUBLIC cxx_std_17)

add_library(azahar360_host STATIC
    src/libretro_host/frontend.cpp
    src/platform/host/host_platform.cpp
)
target_link_libraries(azahar360_host PUBLIC azahar360_common)
target_compile_features(azahar360_host PUBLIC cxx_std_17)

add_library(azahar360_test_core STATIC
    src/cores/test_core/test_core.cpp
)
target_link_libraries(azahar360_test_core PUBLIC azahar360_common)

add_library(azahar360_tests STATIC
    tests/portable_tests.cpp
    tests/integration_tests.cpp
)
target_include_directories(azahar360_tests PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/tests")
target_link_libraries(azahar360_tests PUBLIC
    azahar360_host
    azahar360_test_core
)

if(MSVC)
    foreach(target azahar360_common azahar360_host azahar360_test_core azahar360_tests)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    endforeach()
else()
    foreach(target azahar360_common azahar360_host azahar360_test_core azahar360_tests)
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion)
    endforeach()
endif()

if(AZAHAR360_ENABLE_SANITIZERS AND NOT MSVC)
    foreach(target azahar360_common azahar360_host azahar360_test_core azahar360_tests)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined -fno-omit-frame-pointer)
    endforeach()
endif()

if(AZAHAR360_BUILD_TESTS)
    enable_testing()

    add_executable(azahar360_unit_tests tests/test_main.cpp)
    target_link_libraries(azahar360_unit_tests PRIVATE azahar360_tests)

    add_executable(azahar360_integration tests/integration_main.cpp)
    target_link_libraries(azahar360_integration PRIVATE azahar360_tests)

    if(AZAHAR360_ENABLE_SANITIZERS AND NOT MSVC)
        foreach(target azahar360_unit_tests azahar360_integration)
            target_compile_options(${target} PRIVATE
                -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        endforeach()
    endif()

    add_test(NAME portable-unit-tests COMMAND azahar360_unit_tests)
    add_test(NAME synthetic-core-integration
        COMMAND azahar360_integration "${CMAKE_CURRENT_BINARY_DIR}/runtime")
endif()

if(AZAHAR360_BUILD_XBOX360)
    if(NOT XSDK)
        message(FATAL_ERROR "AZAHAR360_BUILD_XBOX360 requires xSDK's CMake toolchain")
    endif()

    add_executable(default src/platform/xbox360/diagnostic.cpp)
    target_link_libraries(default PRIVATE azahar360_tests)
    set_target_properties(default PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_compile_definitions(default PRIVATE
        AZAHAR360_BUILD_ID="${AZAHAR360_BUILD_ID}"
        AZAHAR360_SDK_COMMIT="${AZAHAR360_SDK_COMMIT}"
    )
    target_compile_options(default PRIVATE -Wall -Wextra -Werror)
    xsdk_add_xex(default
        TITLE_ID 0x415A4833
        NAME "Azahar360 diagnostic"
        VERSION 0.1.0.0
    )
endif()
