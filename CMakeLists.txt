cmake_minimum_required(VERSION 3.22)

project(MusicBox2
    VERSION 0.2.0
    DESCRIPTION "Music theory & geometric composition aid (VST3 / Standalone)"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MBOX_BUILD_PLUGIN "Build the JUCE plugin (VST3 + Standalone)" ON)
option(MBOX_BUILD_TESTS  "Build the music theory unit tests" ON)
option(MBOX_BUILD_BENCHMARK "Build the chord recognition benchmark tool" ON)
option(MBOX_BUILD_VIDEO_TOOL "Build the command line video renderer" ON)
option(MBOX_LTO "Link-time optimisation of the plugin in Release: slow links, on for the published releases" OFF)
option(MBOX_BUILD_CLAP   "Also build a CLAP version (clap-juce-extensions)" OFF)

# Static MSVC runtime so the VST3 does not depend on the VC++ redistributable.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# The sources are in UTF-8, and so are the texts of the program.
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Visual Studio compiles the files of a target one by one without this.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/MP>")
endif()

# Pure C++ music theory library: no JUCE, no UI.
add_subdirectory(core)

if(MBOX_BUILD_BENCHMARK)
    add_subdirectory(benchmark)
endif()

if(MBOX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(core/tests)

    # Every text of the sources has its translations.
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME translations COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_translations.py)
    endif()
endif()

# After the tests of the core, which fetch Catch2.
if(MBOX_BUILD_TESTS)
    list(APPEND CMAKE_MODULE_PATH ${CMAKE_BINARY_DIR}/_deps/catch2-src/extras)
endif()
add_subdirectory(video)

if(MBOX_BUILD_PLUGIN)
    add_subdirectory(plugin)
endif()
