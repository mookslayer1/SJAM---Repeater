#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Params
{
    constexpr int numDelays = 3;

    // Master
    inline const juce::String routing  { "routing" };   // Serial / Parallel
    inline const juce::String mix      { "mix" };
    inline const juce::String output   { "output" };

    // Pre-overdrive
    inline const juce::String driveOn   { "drive_on" };
    inline const juce::String drive     { "drive" };
    inline const juce::String driveTone { "drive_tone" };
    inline const juce::String driveOut  { "drive_out" };
    inline const juce::String driveType { "drive_type" };

    // Delay lines: "d1_time", "d2_feedback", ...
    inline juce::String delay (int index, const char* name) { return "d" + juce::String (index + 1) + "_" + name; }

    // Modulation (delay-time modulation: chorus / wow / flutter)
    inline const juce::String modOn     { "mod_on" };
    inline const juce::String modRate   { "mod_rate" };
    inline const juce::String modDepth  { "mod_depth" };
    inline const juce::String modSpread { "mod_spread" };
    inline const juce::String modShape  { "mod_shape" };

    // Filters (static HPF / LPF)
    inline const juce::String hpf       { "hpf" };
    inline const juce::String lpf       { "lpf" };
    inline const juce::String filterQ   { "filter_q" };
    inline const juce::String filterPos { "filter_pos" };   // In feedback loop / On wet output

    // Dynamic delay (ducker)
    inline const juce::String duckOn      { "duck_on" };
    inline const juce::String duckThresh  { "duck_threshold" };
    inline const juce::String duckRatio   { "duck_ratio" };
    inline const juce::String duckKnee    { "duck_knee" };
    inline const juce::String duckAttack  { "duck_attack" };
    inline const juce::String duckHold    { "duck_hold" };
    inline const juce::String duckRelease { "duck_release" };
    inline const juce::String duckMakeup  { "duck_makeup" };
    inline const juce::String duckSource  { "duck_source" };  // Input / External sidechain

    constexpr float hpfOffHz = 20.0f;
    constexpr float lpfOffHz = 20000.0f;
    constexpr float maxDelayMs = 4000.0f;
    constexpr float maxModDepthMs = 10.0f;

    // Tempo-sync divisions, expressed in quarter-note beats.
    struct Division { const char* name; float beats; };
    inline constexpr Division divisions[] = {
        { "1/32",  0.125f },  { "1/16T", 1.0f / 6.0f }, { "1/32D", 0.1875f },
        { "1/16",  0.25f },   { "1/8T",  1.0f / 3.0f }, { "1/16D", 0.375f },
        { "1/8",   0.5f },    { "1/4T",  2.0f / 3.0f }, { "1/8D",  0.75f },
        { "1/4",   1.0f },    { "1/2T",  4.0f / 3.0f }, { "1/4D",  1.5f },
        { "1/2",   2.0f },    { "1/1T",  8.0f / 3.0f }, { "1/2D",  3.0f },
        { "1/1",   4.0f },
    };
    constexpr int numDivisions = (int) (sizeof (divisions) / sizeof (divisions[0]));

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
