cmake_minimum_required(VERSION 3.22)

project(Sandveil VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# -----------------------------------------------------------------------------
# JUCE 8
#
# By default this fetches the pinned upstream source on first configure. For an
# offline build (or to use your own patched/checkout copy), pass a local JUCE
# root with -DSANDVEIL_JUCE_DIR=C:/path/to/JUCE.
# -----------------------------------------------------------------------------
set(SANDVEIL_JUCE_DIR "" CACHE PATH "Local JUCE 8 source tree (empty = fetch JUCE 8.0.10)")

if(SANDVEIL_JUCE_DIR)
    get_filename_component(SANDVEIL_JUCE_DIR_ABS "${SANDVEIL_JUCE_DIR}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    if(NOT EXISTS "${SANDVEIL_JUCE_DIR_ABS}/CMakeLists.txt")
        message(FATAL_ERROR "SANDVEIL_JUCE_DIR does not point to a JUCE source tree: ${SANDVEIL_JUCE_DIR_ABS}")
    endif()
    add_subdirectory("${SANDVEIL_JUCE_DIR_ABS}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE
        GIT_PROGRESS TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# -----------------------------------------------------------------------------
# The only shipped target: the Windows VST3 effect.
# -----------------------------------------------------------------------------
juce_add_plugin(SandveilVST
    COMPANY_NAME "Sandveil Audio"
    BUNDLE_ID "studio.sandveil.reconstructor"
    PLUGIN_MANUFACTURER_CODE Sdvl
    PLUGIN_CODE Sv01
    PRODUCT_NAME "Sandveil"
    DESCRIPTION "Sandveil - spectral air reconstructor: phase-coherent harmonic core, white-STFT stochastic breath, controllable full-band fast loudness envelopes, synthetic grain shaping, independent harmonic/air tilt EQs and a block-held side-HF mosaic. Traditional DSP only."
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx
)

target_sources(SandveilVST PRIVATE
    Source/SandveilEngine.cpp
    Source/SandveilEngine.h
    Source/SandveilBands.h
    Source/SandveilParameters.cpp
    Source/SandveilParameters.h
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
)

target_include_directories(SandveilVST PRIVATE Source)
target_compile_definitions(SandveilVST PRIVATE
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_STANDALONE_APPLICATION=0
    NOMINMAX
    JUCE_VST3_CAN_REPLACE_VST2=0
    SANDVEIL_VERSION="1.2.0"
)
target_link_libraries(SandveilVST PRIVATE
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
)

if(MSVC)
    target_compile_options(SandveilVST PRIVATE /utf-8 /W3)
endif()
