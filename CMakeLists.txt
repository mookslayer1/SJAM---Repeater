cmake_minimum_required(VERSION 3.22)

# Universal binary on macOS (Apple Silicon + Intel). Must be set before project().
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(SJAMRepeater VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if given (-DSJAM_JUCE_PATH=/path/to/JUCE),
# otherwise download it automatically.
# ---------------------------------------------------------------------------
set(SJAM_JUCE_PATH "" CACHE PATH "Optional path to a local JUCE checkout")

if(SJAM_JUCE_PATH)
    add_subdirectory(${SJAM_JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(SJAM_FORMATS VST3 AU)
else()
    set(SJAM_FORMATS VST3)
endif()

juce_add_plugin(SJAMRepeater
    COMPANY_NAME                "SJAM Audio"
    COMPANY_WEBSITE             "https://github.com/mookslayer1"
    BUNDLE_ID                   "com.sjamaudio.repeater"
    PLUGIN_MANUFACTURER_CODE    Sjam
    PLUGIN_CODE                 Rptr
    PRODUCT_NAME                "SJAM Repeater"
    DESCRIPTION                 "Triple delay with drive, modulation, filters and ducking"
    FORMATS                     ${SJAM_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Delay
    AU_MAIN_TYPE                kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD     TRUE)

target_sources(SJAMRepeater PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp)

target_include_directories(SJAMRepeater PRIVATE Source)

target_compile_definitions(SJAMRepeater PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SJAMRepeater
    PRIVATE
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Optional offline DSP tests: cmake -DSJAM_BUILD_TESTS=ON ...
# ---------------------------------------------------------------------------
option(SJAM_BUILD_TESTS "Build the offline DSP test runner" OFF)

if(SJAM_BUILD_TESTS)
    juce_add_console_app(SJAMRepeaterTests PRODUCT_NAME "SJAMRepeaterTests")
    target_sources(SJAMRepeaterTests PRIVATE
        Tests/TestMain.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Parameters.cpp)
    target_include_directories(SJAMRepeaterTests PRIVATE Source)
    target_compile_definitions(SJAMRepeaterTests PRIVATE
        JucePlugin_Name="SJAM Repeater"
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(SJAMRepeaterTests PRIVATE
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_recommended_config_flags)
endif()
