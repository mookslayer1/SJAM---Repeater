#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <algorithm>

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
    //   order (signal chain order of the four modules, one of 24 permutations)
    //   drive_loop, mod_loop, filter_loop (module runs inside the delay's feedback loop instead)
    //   drive_on, drive, drive_tone, drive_out
    //   mod_on, mod_rate, mod_depth, mod_spread, mod_shape
    //   hpf, lpf
    enum Mode { modeOff = 0, modeOn = 1, modeLink = 2 };

    // ---- Per-delay signal chain --------------------------------------------------------
    // Each delay runs Drive, Mod, Filter and the Delay line itself in a user-set order.
    // Mod directly next to the Delay wobbles the delay time; anywhere else it is a vibrato.
    enum Module { moduleDrive = 0, moduleMod = 1, moduleFilter = 2, moduleDelay = 3 };
    constexpr int numModules = 4;
    constexpr int numOrders = 24;
    using Order = std::array<int, numModules>;

    /** All 24 orders, lexicographic (index 0 = Drive, Mod, Filter, Delay). */
    inline const std::array<Order, numOrders>& allOrders()
    {
        static const auto table = []
        {
            std::array<Order, numOrders> t {};
            Order o { 0, 1, 2, 3 };
            int i = 0;
            do { t[(size_t) i++] = o; } while (std::next_permutation (o.begin(), o.end()));
            return t;
        }();
        return table;
    }

    inline Order orderFromIndex (int index)
    {
        return allOrders()[(size_t) juce::jlimit (0, numOrders - 1, index)];
    }

    inline int indexFromOrder (const Order& o)
    {
        const auto& t = allOrders();
        for (int i = 0; i < numOrders; ++i)
            if (t[(size_t) i] == o) return i;
        return 0;
    }

    inline const char* moduleName (int m)
    {
        static const char* names[] = { "Drive", "Mod", "Filter", "Delay" };
        return names[juce::jlimit (0, numModules - 1, m)];
    }

    /** Default chain: Drive > Mod > Delay > Filter. */
    inline int defaultOrderIndex() { return indexFromOrder ({ moduleDrive, moduleMod, moduleDelay, moduleFilter }); }

    /** Butterworth Q for the fixed-slope filters. */
    constexpr float filterQ = 0.70710678f;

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
