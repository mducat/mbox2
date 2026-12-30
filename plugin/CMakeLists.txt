include(FetchContent)

# ---------------------------------------------------------------------------
# JUCE (fetched at configure time). To use a local checkout instead, pass
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/path/to/JUCE
# ---------------------------------------------------------------------------
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MusicBox2
    PRODUCT_NAME                "Music Box 2"
    COMPANY_NAME                "mducat"
    BUNDLE_ID                   "com.mducat.musicbox2"
    PLUGIN_MANUFACTURER_CODE    Mduc
    PLUGIN_CODE                 Mbx2
    VERSION                     ${PROJECT_VERSION}

    # App icon ("boîte à musique": isometric cube). Source: Resources/icon/icon.svg.
    # JUCE builds the Windows .ico and macOS .icns from these PNGs.
    ICON_BIG                    ${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon/icon-1024.png
    ICON_SMALL                  ${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon/icon-256.png

    FORMATS                     VST3 Standalone

    # Declared as an instrument with MIDI in/out: this is what FL Studio expects
    # for a MIDI-generating plugin (route its MIDI out with the wrapper's MIDI
    # output port). The audio output stays silent.
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE

    VST3_CATEGORIES             Instrument Tools
    COPY_PLUGIN_AFTER_BUILD     FALSE)

# Every .cpp under Source/ (widgets included) is compiled: adding a widget
# needs no CMake change. Re-run CMake after adding a file if your generator
# does not pick it up (CONFIGURE_DEPENDS handles it for Ninja / VS).
file(GLOB_RECURSE MBOX_PLUGIN_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h)
target_sources(MusicBox2 PRIVATE ${MBOX_PLUGIN_SOURCES})

# Bravura music font (SMuFL, SIL Open Font License 1.1: Resources/fonts/Bravura-OFL.txt)
juce_add_binary_data(MusicBox2Data SOURCES Resources/fonts/Bravura.otf)

target_compile_definitions(MusicBox2 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# ---------------------------------------------------------------------------
# MTS-ESP (ODDSound, 0BSD-style licence): the plugin can be the session's
# tuning master. Only the small master API is compiled in; it loads the
# libMTS system library at run time, when the user has installed it.
# ---------------------------------------------------------------------------
option(MBOX_WITH_MTS_ESP "Act as an MTS-ESP tuning master (fetches the MTS-ESP SDK)" ON)
if(MBOX_WITH_MTS_ESP)
    # The repository has no CMakeLists.txt: MakeAvailable only downloads it.
    FetchContent_Declare(mtsesp
        GIT_REPOSITORY https://github.com/ODDSound/MTS-ESP.git
        GIT_TAG        f214739b8832e7f297cb9970d0c0efbf783f1462)
    FetchContent_MakeAvailable(mtsesp)
    target_sources(MusicBox2 PRIVATE ${mtsesp_SOURCE_DIR}/Master/libMTSMaster.cpp)
    # Third-party code: not held to JUCE's recommended warnings.
    if(NOT MSVC)
        set_source_files_properties(${mtsesp_SOURCE_DIR}/Master/libMTSMaster.cpp PROPERTIES COMPILE_OPTIONS "-w")
    endif()
    target_include_directories(MusicBox2 PRIVATE ${mtsesp_SOURCE_DIR}/Master)
    target_compile_definitions(MusicBox2 PRIVATE MBOX_WITH_MTS_ESP=1)
    if(UNIX AND NOT APPLE)
        target_link_libraries(MusicBox2 PRIVATE ${CMAKE_DL_LIBS})
    endif()
else()
    target_compile_definitions(MusicBox2 PRIVATE MBOX_WITH_MTS_ESP=0)
endif()

target_link_libraries(MusicBox2
    PRIVATE
        mbox::theory
        mbox::video
        MusicBox2Data
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Off by default: each link would optimise the whole program again (over a
# minute on Windows, for each format and for the tests). tools/release.ps1 turns it on.
if(MBOX_LTO)
    target_link_libraries(MusicBox2 PUBLIC juce::juce_recommended_lto_flags)
endif()

# ---------------------------------------------------------------------------
# Optional CLAP build (-DMBOX_BUILD_CLAP=ON)
# ---------------------------------------------------------------------------
if(MBOX_BUILD_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        main
        GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(clap-juce-extensions)

    clap_juce_extensions_plugin(TARGET MusicBox2
        CLAP_ID "com.mducat.musicbox2"
        CLAP_FEATURES instrument note-effect utility)
endif()

# ---------------------------------------------------------------------------
# Tests of what needs the plugin itself: the projects saved by older versions, the pieces of the library.
# ---------------------------------------------------------------------------
if(MBOX_BUILD_TESTS)
    add_executable(mbox_plugin_tests tests/PieceLibraryTests.cpp tests/PiecePickerTests.cpp tests/PracticePieceTests.cpp tests/SavedStateTests.cpp tests/SectionTempoTests.cpp)
    target_link_libraries(mbox_plugin_tests PRIVATE MusicBox2 mbox::theory mbox::video Catch2::Catch2WithMain)
    # The plugin keeps its JUCE modules private: their headers and options, without compiling them again.
    target_include_directories(mbox_plugin_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Source $<TARGET_PROPERTY:MusicBox2,INCLUDE_DIRECTORIES>)
    target_compile_definitions(mbox_plugin_tests PRIVATE
        $<TARGET_PROPERTY:MusicBox2,COMPILE_DEFINITIONS>
        MBOX_SAVES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/saves")
    include(Catch)
    catch_discover_tests(mbox_plugin_tests)
endif()
