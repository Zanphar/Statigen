cmake_minimum_required(VERSION 3.16)
project(statigen VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(STATIGEN_CORE
    src/common.cpp
    src/config.cpp
    src/markdown.cpp
    src/highlight.cpp
    src/template.cpp
    src/site.cpp
    src/server.cpp
    src/scaffold.cpp
    src/themes.cpp
)

# bin/ is the distribution folder: executables and documentation together.
set(STATIGEN_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bin")

# The icon and version information embedded in each executable.
set(STATIGEN_RES "")
set(STATIGEN_STUDIO_RES "")
if(WIN32)
    set(STATIGEN_RES "${CMAKE_CURRENT_SOURCE_DIR}/assets/statigen.rc")
    set(STATIGEN_STUDIO_RES "${CMAKE_CURRENT_SOURCE_DIR}/assets/statigen-studio.rc")
endif()

add_executable(statigen src/main.cpp ${STATIGEN_CORE} ${STATIGEN_RES})
target_include_directories(statigen PRIVATE src)
set_target_properties(statigen PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${STATIGEN_OUTPUT_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${STATIGEN_OUTPUT_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${STATIGEN_OUTPUT_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${STATIGEN_OUTPUT_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${STATIGEN_OUTPUT_DIR}")

if(WIN32)
    target_link_libraries(statigen PRIVATE ws2_32 shell32)
endif()

if(MSVC)
    target_compile_options(statigen PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(statigen PRIVATE -Wall -Wextra -Wpedantic)
    # Ship a single, dependency-free executable.
    target_link_options(statigen PRIVATE -static -static-libgcc -static-libstdc++)
endif()

# -------------------------------------------------------------- GUI front end
if(WIN32)
    add_executable(statigen-studio WIN32
        src/gui/main.cpp
        src/gui/window.cpp
        src/gui/controller.cpp
        src/gui/draw.cpp
        ${STATIGEN_CORE}
        ${STATIGEN_STUDIO_RES}
    )
    target_include_directories(statigen-studio PRIVATE src)
    set_target_properties(statigen-studio PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${STATIGEN_OUTPUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${STATIGEN_OUTPUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${STATIGEN_OUTPUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${STATIGEN_OUTPUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${STATIGEN_OUTPUT_DIR}")
    target_compile_definitions(statigen-studio PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0601)
    target_link_libraries(statigen-studio PRIVATE ws2_32 gdiplus comctl32 shell32 ole32)

    if(MSVC)
        target_compile_options(statigen-studio PRIVATE /W4 /utf-8 /permissive-)
    else()
        target_compile_options(statigen-studio PRIVATE -Wall -Wextra)
        target_link_options(statigen-studio PRIVATE -static -static-libgcc -static-libstdc++ -mwindows)
    endif()
endif()

# ------------------------------------------------------------------ tests
enable_testing()
add_executable(statigen_tests
    tests/test_core.cpp
    src/common.cpp
    src/config.cpp
    src/markdown.cpp
    src/highlight.cpp
    src/template.cpp
)
target_include_directories(statigen_tests PRIVATE src)
if(MSVC)
    target_compile_options(statigen_tests PRIVATE /W4 /utf-8)
else()
    target_compile_options(statigen_tests PRIVATE -Wall -Wextra)
    target_link_options(statigen_tests PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_test(NAME core COMMAND statigen_tests)

# README.md, CHANGES.md and LICENSE.md are the single sources; keep the shipped
# copies in bin/ identical to them on every build.
add_custom_target(sync-docs ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
            "${STATIGEN_OUTPUT_DIR}/README.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/CHANGES.md"
            "${STATIGEN_OUTPUT_DIR}/CHANGES.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.md"
            "${STATIGEN_OUTPUT_DIR}/LICENSE.md"
    COMMENT "Syncing README.md, CHANGES.md and LICENSE.md into bin/"
    VERBATIM)
