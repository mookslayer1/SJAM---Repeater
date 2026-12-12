cmake_minimum_required(VERSION 3.22)

# Universal binary on macOS (Apple Silicon + Intel). Must be set before project().
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(GrimRepeater VERSION 3.1.0 LANGUAGES C CXX)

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

juce_add_binary_data(GrimRepeaterData
    SOURCES Resources/Fonts/PirataOne-Regular.ttf)

juce_add_plugin(GrimRepeater
    COMPANY_NAME                "SJAM Audio"
    COMPANY_WEBSITE             "https://github.com/mookslayer1"
    BUNDLE_ID                   "com.sjamaudio.grimrepeater"
    PLUGIN_MANUFACTURER_CODE    Sjam
    PLUGIN_CODE                 Grim
    PRODUCT_NAME                "Grim Repeater v3.1"
    DESCRIPTION                 "Triple delay with per-delay drive, modulation and filters, plus ducking"
    FORMATS                     ${SJAM_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Delay
    AU_MAIN_TYPE                kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD     TRUE)

target_sources(GrimRepeater PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp)

target_include_directories(GrimRepeater PRIVATE Source)

target_compile_definitions(GrimRepeater PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(GrimRepeater
    PRIVATE
        GrimRepeaterData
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
    juce_add_console_app(GrimRepeaterTests PRODUCT_NAME "GrimRepeaterTests")
    target_sources(GrimRepeaterTests PRIVATE
        Tests/TestMain.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Parameters.cpp)
    target_include_directories(GrimRepeaterTests PRIVATE Source)
    target_compile_definitions(GrimRepeaterTests PRIVATE
        JucePlugin_Name="Grim Repeater" JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(GrimRepeaterTests PRIVATE
        GrimRepeaterData
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_recommended_config_flags)
endif()
