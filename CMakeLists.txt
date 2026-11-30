cmake_minimum_required(VERSION 3.22)
project(RyvenwaySynth VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE : soit un dossier local (-DJUCE_PATH=...), soit téléchargé automatiquement
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(RYVENWAY_FORMATS VST3 Standalone CACHE STRING "Formats du plugin")

juce_add_plugin(RyvenwaySynth
    COMPANY_NAME "Ryvenway"
    COMPANY_WEBSITE ""
    PLUGIN_MANUFACTURER_CODE Ryvw
    PLUGIN_CODE RvSy
    FORMATS ${RYVENWAY_FORMATS}
    PRODUCT_NAME "Ryvenway Synth"
    DESCRIPTION "Synthetiseur hybride multi-synthese"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

target_sources(RyvenwaySynth PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/Presets.cpp
    Source/dsp/SynthEngine.cpp)

target_compile_definitions(RyvenwaySynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_options(RyvenwaySynth PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /MP>)

target_link_libraries(RyvenwaySynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ------------------------------------------------------------ tests (optionnels)
option(RYVENWAY_BUILD_TESTS "Construire les tests" OFF)
if(RYVENWAY_BUILD_TESTS)
    juce_add_console_app(RyvenwayTests PRODUCT_NAME "RyvenwayTests")
    target_sources(RyvenwayTests PRIVATE
        tests/PluginTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Parameters.cpp
        Source/Presets.cpp
        Source/dsp/SynthEngine.cpp)
    target_compile_definitions(RyvenwayTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1 JucePlugin_Name="Ryvenway Synth")
    target_link_libraries(RyvenwayTests PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
