cmake_minimum_required(VERSION 3.22)

# Single source of truth for the plugin version. JUCE takes this into the
# VST3/AU/CLAP bundle metadata. Bump it via the commit workflow in CLAUDE.md.
project(Aptum VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if present, otherwise fetch it.
# ---------------------------------------------------------------------------
set(JUCE_DIR "$ENV{HOME}/projects/audio/JUCE" CACHE PATH "Path to a JUCE checkout")

if(EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "Using local JUCE at ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    message(STATUS "Local JUCE not found, fetching JUCE 8.0.12")
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(Aptum
    COMPANY_NAME "Gargoyle"
    COMPANY_WEBSITE ""
    BUNDLE_ID com.gargoyle.aptum
    PLUGIN_MANUFACTURER_CODE Grgy
    PLUGIN_CODE Aptm
    FORMATS VST3 AU CLAP
    PRODUCT_NAME "Aptum"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Aptum PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/PresetManager.cpp
    Source/dsp/WavetableBank.cpp
    Source/dsp/AnalogBank.cpp
    Source/dsp/Osc1.cpp
    Source/dsp/MinBlep.cpp
    Source/dsp/SynthVoice.cpp
    Source/dsp/Filter.cpp
    Source/dsp/Lfo.cpp
    Source/dsp/ModMatrix.cpp
    Source/dsp/Arpeggiator.cpp
    Source/dsp/Effects.cpp
    Source/ui/AptumLookAndFeel.cpp
    Source/ui/Knob.cpp
    Source/ui/WaveCard.cpp
    Source/ui/SubCard.cpp
    Source/ui/NoisePanel.cpp
    Source/ui/VoicingPanel.cpp
    Source/ui/WaveDisplay.cpp
    Source/ui/EnvelopeDisplay.cpp
    Source/ui/OscPanel.cpp
    Source/ui/FilterCard.cpp
    Source/ui/LfoPanel.cpp
    Source/ui/ModUI.cpp
    Source/ui/ArpPanel.cpp
    Source/ui/FxPanel.cpp)

target_include_directories(Aptum PRIVATE Source)

target_compile_definitions(Aptum PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# Third-party (JUCE / VST3 SDK) deprecation noise on newest SDKs; not ours to fix
# (a separate interface lib linked after juce_recommended_warning_flags so it wins on order)
add_library(aptum_quiet INTERFACE)
if(APPLE)
    target_compile_options(aptum_quiet INTERFACE -Wno-deprecated-declarations)
endif()

if(APPLE AND TARGET Aptum_vst3_helper)
    target_compile_options(Aptum_vst3_helper PRIVATE -Wno-deprecated-declarations)
endif()

target_link_libraries(Aptum
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
        aptum_quiet)

# ---------------------------------------------------------------------------
# CLAP: JUCE has no native CLAP format, so the plugin is wrapped with
# clap-juce-extensions (fetched; it pulls in the CLAP SDK as a submodule).
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG main
    GIT_SHALLOW TRUE
    GIT_SUBMODULES_RECURSE TRUE)
FetchContent_MakeAvailable(clap_juce_extensions)

clap_juce_extensions_plugin(TARGET Aptum
    CLAP_ID "com.gargoyle.aptum"
    CLAP_FEATURES instrument synthesizer stereo)

# Factory patches -> user patch folder on every build (overwrites factory files, never deletes
# the user's own). See docs/PRESETS.md.
if(APPLE)
    set(APTUM_PRESET_DEST "$ENV{HOME}/Library/Audio/Presets/Gargoyle/Aptum")
elseif(WIN32)
    set(APTUM_PRESET_DEST "$ENV{USERPROFILE}/Documents/Gargoyle/Aptum/Presets")
else()
    set(APTUM_PRESET_DEST "$ENV{HOME}/.local/share/Gargoyle/Aptum/Presets")
endif()
add_custom_target(AptumPresets ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${APTUM_PRESET_DEST}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/Presets" "${APTUM_PRESET_DEST}"
    COMMENT "Installing factory patches to ${APTUM_PRESET_DEST}")
add_dependencies(Aptum AptumPresets)

# ---------------------------------------------------------------------------
# Offline tests (wavetables, render sanity, editor snapshot)
# ---------------------------------------------------------------------------
option(APTUM_BUILD_TESTS "Build the AptumTests console app" OFF)

if(APTUM_BUILD_TESTS)
    juce_add_console_app(AptumTests PRODUCT_NAME "AptumTests")
    get_target_property(APTUM_SOURCES Aptum SOURCES)
    target_sources(AptumTests PRIVATE Tests/AptumTests.cpp ${APTUM_SOURCES})
    target_include_directories(AptumTests PRIVATE Source)
    target_compile_definitions(AptumTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Aptum"
        APTUM_FACTORY_PRESETS="${CMAKE_CURRENT_SOURCE_DIR}/Presets")
    target_link_libraries(AptumTests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
