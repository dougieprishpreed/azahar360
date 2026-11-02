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
option(AZAHAR360_BUILD_XBOX360
    "Build the Xbox 360 title (diagnostic or Azahar game variant)" OFF)
option(AZAHAR360_WITH_AZAHAR "Build the pinned Azahar libretro integration" OFF)
option(AZAHAR360_OFFLINE_NETWORK
    "Disable HTTP/TLS/NUS/Cemuhook transport in the console core" OFF)
option(AZAHAR360_WINDOWS_GL
    "Build the labelled Windows OpenGL iteration backend" OFF)
option(AZAHAR360_ENABLE_SANITIZERS "Enable host address and undefined sanitizers" OFF)
set(AZAHAR360_BUILD_ID "foundation-local" CACHE STRING "Diagnostic build identifier")
set(AZAHAR360_SDK_COMMIT "unknown" CACHE STRING "Pinned xSDK commit")
set(AZAHAR360_PATCH_QUEUE_SHA256 "unknown" CACHE STRING
    "Combined SHA-256 of the applied Azahar patch queue")

if(XSDK)
    set(AZAHAR360_OFFLINE_NETWORK ON CACHE BOOL
        "Disable HTTP/TLS/NUS/Cemuhook transport in the console core" FORCE)
endif()

if(AZAHAR360_WINDOWS_GL AND (NOT WIN32 OR NOT AZAHAR360_WITH_AZAHAR))
    message(FATAL_ERROR
        "AZAHAR360_WINDOWS_GL requires WIN32 and AZAHAR360_WITH_AZAHAR")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(azahar360_common STATIC
    src/app/runtime_config.cpp
    src/common/frame_input_script.cpp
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

if(AZAHAR360_BUILD_XBOX360 AND NOT AZAHAR360_WITH_AZAHAR)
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

if(AZAHAR360_WITH_AZAHAR)
    set(AZAHAR_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/azahar")
    if(NOT EXISTS "${AZAHAR_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "AZAHAR360_WITH_AZAHAR requires external/azahar")
    endif()

    set(ENABLE_LIBRETRO ON CACHE BOOL "" FORCE)
    set(ENABLE_GENERIC ON CACHE BOOL "" FORCE)
    set(ENABLE_SOFTWARE_RENDERER ON CACHE BOOL "" FORCE)
    if(AZAHAR360_WINDOWS_GL)
        set(ENABLE_OPENGL ON CACHE BOOL "" FORCE)
    else()
        set(ENABLE_OPENGL OFF CACHE BOOL "" FORCE)
    endif()
    set(ENABLE_VULKAN OFF CACHE BOOL "" FORCE)
    set(ENABLE_SSE42 OFF CACHE BOOL "" FORCE)
    set(ENABLE_LTO OFF CACHE BOOL "" FORCE)
    set(ENABLE_BUILTIN_KEYBLOB OFF CACHE BOOL "" FORCE)
    set(ENABLE_TESTS OFF CACHE BOOL "" FORCE)
    set(ENABLE_QT OFF CACHE BOOL "" FORCE)
    set(ENABLE_SDL2 OFF CACHE BOOL "" FORCE)
    set(ENABLE_WEB_SERVICE OFF CACHE BOOL "" FORCE)
    set(ENABLE_SCRIPTING OFF CACHE BOOL "" FORCE)
    set(ENABLE_GDBSTUB OFF CACHE BOOL "" FORCE)
    set(ENABLE_ROOM OFF CACHE BOOL "" FORCE)
    set(ENABLE_CUBEB OFF CACHE BOOL "" FORCE)
    set(ENABLE_OPENAL OFF CACHE BOOL "" FORCE)
    set(ENABLE_LIBUSB OFF CACHE BOOL "" FORCE)
    set(ENABLE_FFMPEG OFF CACHE BOOL "" FORCE)
    set(ENABLE_DISCORD_RPC OFF CACHE BOOL "" FORCE)
    set(CITRA_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
    set(CRYPTOPP_DISABLE_ASM ON CACHE BOOL "" FORCE)
    set(BOOST_ROOT "${AZAHAR_SOURCE_DIR}/externals/boost"
        CACHE STRING "" FORCE)
    set(Boost_INCLUDE_DIR "${AZAHAR_SOURCE_DIR}/externals/boost"
        CACHE STRING "" FORCE)

    # Dynarmic normally creates this target, but the interpreted build disables
    # Dynarmic while video_core still uses the pinned robin-map headers.
    add_library(azahar360_robin_map INTERFACE)
    target_include_directories(azahar360_robin_map INTERFACE
        "${AZAHAR_SOURCE_DIR}/externals/dynarmic/externals/robin-map/include"
    )
    add_library(tsl::robin_map ALIAS azahar360_robin_map)

    # Azahar's nested root-relative paths are corrected by the reviewed patch
    # queue; CMAKE_SOURCE_DIR itself is CMake-owned and cannot be overridden.
    function(azahar360_add_nested_azahar)
        add_subdirectory("${AZAHAR_SOURCE_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/azahar" EXCLUDE_FROM_ALL)
    endfunction()
    azahar360_add_nested_azahar()

    if(MSVC AND TARGET input_common)
        # Disabled SDL2/GCADAPTER branches leave these two locals unused.
        target_compile_options(input_common PRIVATE /wd4189)
    endif()

    add_library(azahar360_azahar_libretro STATIC
        "${AZAHAR_SOURCE_DIR}/src/citra_libretro/citra_libretro.cpp"
        $<TARGET_OBJECTS:citra_libretro_common>
    )
    set_target_properties(azahar360_azahar_libretro PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_include_directories(azahar360_azahar_libretro PRIVATE
        "${AZAHAR_SOURCE_DIR}/src"
        "${AZAHAR_SOURCE_DIR}/externals/libretro-common/libretro-common/include"
    )
    target_compile_definitions(azahar360_azahar_libretro PRIVATE
        HAVE_LIBRETRO CITRA_FORCE_GENERIC_ARCH
    )
    target_compile_definitions(azahar360_azahar_libretro PUBLIC
        ENABLE_SOFTWARE_RENDERER BOOST_ALL_NO_LIB
    )
    if(AZAHAR360_WINDOWS_GL)
        target_compile_definitions(azahar360_azahar_libretro PUBLIC
            ENABLE_OPENGL
            AZAHAR360_WINDOWS_GL=1
        )
        target_link_libraries(azahar360_azahar_libretro PUBLIC glad)
    endif()
    if(MSVC)
        target_compile_options(azahar360_azahar_libretro PRIVATE /W0)
    else()
        target_compile_options(azahar360_azahar_libretro PRIVATE -w)
    endif()
    target_link_libraries(azahar360_azahar_libretro PUBLIC
        citra_common
        citra_core
        Boost::boost
        dds-ktx
        libretro
        tsl::robin_map
    )
    if(WIN32)
        target_link_libraries(azahar360_azahar_libretro PUBLIC
            winmm ws2_32 psapi imm32 version crypt32
        )
    endif()

    add_library(azahar360_azahar STATIC
        src/cores/azahar/azahar_adapter.cpp
    )
    set_target_properties(azahar360_azahar PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_include_directories(azahar360_azahar PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${AZAHAR_SOURCE_DIR}/src"
    )
    target_compile_definitions(azahar360_azahar PRIVATE
        CITRA_FORCE_GENERIC_ARCH
    )
    target_link_libraries(azahar360_azahar PUBLIC azahar360_azahar_libretro)

    if(AZAHAR360_BUILD_TESTS)
        enable_testing()
        add_executable(azahar360_azahar_portability_tests
            tests/azahar_portability_tests.cpp
        )
        set_target_properties(azahar360_azahar_portability_tests PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
        target_include_directories(azahar360_azahar_portability_tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${AZAHAR_SOURCE_DIR}/src"
            "${CMAKE_CURRENT_BINARY_DIR}/azahar/src"
        )
        target_compile_definitions(azahar360_azahar_portability_tests PRIVATE
            CITRA_FORCE_GENERIC_ARCH BOOST_ALL_NO_LIB
            ENABLE_SOFTWARE_RENDERER HAVE_LIBRETRO
            MICROPROFILE_ENABLED=0
        )
        target_link_libraries(azahar360_azahar_portability_tests PRIVATE
            Boost::boost boost_serialization fmt libretro
        )
        add_test(NAME azahar-portability-byte-order
            COMMAND azahar360_azahar_portability_tests)
    endif()

    if(WIN32)
        set(AZAHAR360_WINDOWS_TARGET azahar360_windows)
        set(AZAHAR360_WINDOWS_SOURCES
            src/app/windows_main.cpp
            src/platform/windows/windows_platform.cpp
        )
        if(AZAHAR360_WINDOWS_GL)
            set(AZAHAR360_WINDOWS_TARGET azahar360_windows_gl)
            list(APPEND AZAHAR360_WINDOWS_SOURCES
                src/platform/windows/windows_gl.cpp
            )
        endif()
        add_executable(${AZAHAR360_WINDOWS_TARGET} ${AZAHAR360_WINDOWS_SOURCES})
        set_target_properties(${AZAHAR360_WINDOWS_TARGET} PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
        target_include_directories(${AZAHAR360_WINDOWS_TARGET} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${AZAHAR_SOURCE_DIR}/src"
        )
        target_compile_definitions(${AZAHAR360_WINDOWS_TARGET} PRIVATE
            CITRA_FORCE_GENERIC_ARCH
        )
        target_link_libraries(${AZAHAR360_WINDOWS_TARGET} PRIVATE
            azahar360_host
            azahar360_azahar
            xinput
        )
        if(AZAHAR360_WINDOWS_GL)
            target_link_libraries(${AZAHAR360_WINDOWS_TARGET} PRIVATE
                glad opengl32
            )
        endif()
        if(MSVC)
            target_link_options(${AZAHAR360_WINDOWS_TARGET} PRIVATE
                "/MAP:${CMAKE_CURRENT_BINARY_DIR}/bin/$<CONFIG>/${AZAHAR360_WINDOWS_TARGET}.map"
            )
        endif()
        set_target_properties(${AZAHAR360_WINDOWS_TARGET} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY
                "${CMAKE_CURRENT_BINARY_DIR}/bin/$<CONFIG>"
        )
    endif()

    if(XSDK AND AZAHAR360_BUILD_XBOX360)
        add_executable(default
            src/app/xbox360_main.cpp
            src/platform/xbox360/xbox360_platform.cpp
        )
        set_target_properties(default PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
        target_include_directories(default PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${AZAHAR_SOURCE_DIR}/src"
        )
        target_compile_definitions(default PRIVATE
            AZAHAR360_BUILD_ID="${AZAHAR360_BUILD_ID}"
            AZAHAR360_PATCH_QUEUE_SHA256="${AZAHAR360_PATCH_QUEUE_SHA256}"
            AZAHAR360_SDK_COMMIT="${AZAHAR360_SDK_COMMIT}"
            CITRA_FORCE_GENERIC_ARCH
            BOOST_ALL_NO_LIB
        )
        target_link_libraries(default PRIVATE
            azahar360_host
            azahar360_azahar
        )
        target_link_options(default PRIVATE
            "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/default.map"
        )
        xsdk_add_shaders(default
            src/platform/xbox360/present.vert
            src/platform/xbox360/present.frag
        )
        xsdk_add_xex(default
            TITLE_ID 0x415A4834
            NAME "Azahar360"
            VERSION 0.1.0.0
        )
    endif()

    if(NOT WIN32 AND NOT XSDK)
        add_executable(azahar360_headless
            src/app/headless_main.cpp
        )
        set_target_properties(azahar360_headless PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
        target_include_directories(azahar360_headless PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${AZAHAR_SOURCE_DIR}/src"
        )
        target_compile_definitions(azahar360_headless PRIVATE
            CITRA_FORCE_GENERIC_ARCH
            BOOST_ALL_NO_LIB
        )
        target_link_libraries(azahar360_headless PRIVATE
            azahar360_host
            azahar360_azahar
        )
    endif()
endif()
