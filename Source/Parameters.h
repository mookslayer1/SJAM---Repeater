#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Params
{
    constexpr int numDelays = 3;

    // Master
    inline const juce::String routing  { "routing" };   // Serial / Parallel
    inline const juce::String mix      { "mix" };
    inline const juce::String output   { "output" };

    /** Per-delay parameter ID, e.g. delay (0, "time") -> "d1_time". */
    inline juce::String delay (int index, const char* name) { return "d" + juce::String (index + 1) + "_" + name; }

    // Per-delay parameter names (use with delay()):
    //   mode (Off / On / Link), time, sync, division, feedback, level, pan, pingpong
    //   drive_on, drive, drive_tone, drive_out, drive_pos (Pre / Post)
    //   mod_on, mod_rate, mod_depth, mod_spread, mod_shape
    //   hpf, lpf, filter_q, filter_pos (Feedback / Output)
    enum Mode { modeOff = 0, modeOn = 1, modeLink = 2 };

    // Dynamic delay (ducker) - global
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
