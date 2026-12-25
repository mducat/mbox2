# Videos drawn from the spectral analysis: feature track, software canvas,
# library of motifs, MP4 writer. No JUCE, no UI (same rule as core/).
add_library(mbox_video STATIC
    src/FeatureTrack.cpp
    src/Canvas.cpp
    src/Effects.cpp
    src/Parameters.cpp
    src/Lettering.cpp
    src/Motifs.cpp
    src/SpectrumMotifs.cpp
    src/ParticleMotifs.cpp
    src/Mp4WriterCommon.cpp
    src/Mp4WriterFfmpeg.cpp
    src/Mp4WriterMediaFoundation.cpp
    src/VideoRenderer.cpp
)
add_library(mbox::video ALIAS mbox_video)

target_include_directories(mbox_video PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mbox_video PUBLIC mbox::theory)

if(WIN32)
    # H.264 / AAC encoders of Windows itself: nothing to ship, no codec licence.
    # Delay-loaded so that the plugin still opens on the "N" editions of
    # Windows, which come without Media Foundation.
    target_link_libraries(mbox_video PUBLIC mfplat mfreadwrite mfuuid ole32)
    if(MSVC)
        target_link_libraries(mbox_video PUBLIC delayimp)
        target_link_options(mbox_video PUBLIC /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll)
    endif()
endif()

if(MSVC)
    target_compile_options(mbox_video PRIVATE /W4 /permissive-)
else()
    target_compile_options(mbox_video PRIVATE -Wall -Wextra -Wpedantic)
endif()
set_target_properties(mbox_video PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Command line renderer (WAV in, MP4 out): see tools/RenderVideo.cpp.
if(MBOX_BUILD_VIDEO_TOOL)
    add_executable(mbox_render_video tools/RenderVideo.cpp)
    target_link_libraries(mbox_render_video PRIVATE mbox::video)
endif()

if(MBOX_BUILD_TESTS)
    add_executable(mbox_video_tests tests/VideoTests.cpp)
    target_link_libraries(mbox_video_tests PRIVATE mbox::video Catch2::Catch2WithMain)
    include(Catch)
    catch_discover_tests(mbox_video_tests)
endif()
