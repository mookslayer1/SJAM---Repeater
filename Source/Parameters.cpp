#include "Parameters.h"

namespace Params
{
namespace
{
    using APF  = juce::AudioParameterFloat;
    using APB  = juce::AudioParameterBool;
    using APC  = juce::AudioParameterChoice;
    using Attr = juce::AudioParameterFloatAttributes;

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }

    juce::String formatDb (float v, int)        { return juce::String (v, 1) + " dB"; }
    juce::String formatPercent (float v, int)   { return juce::String (juce::roundToInt (v)) + " %"; }
    juce::String formatRatio (float v, int)     { return juce::String (v, v < 10.0f ? 1 : 0) + ":1"; }

    juce::String formatMs (float v, int)
    {
        if (v >= 1000.0f) return juce::String (v / 1000.0f, 2) + " s";
        if (v < 10.0f)    return juce::String (v, 1) + " ms";
        return juce::String (juce::roundToInt (v)) + " ms";
    }

    juce::String formatHz (float v, int)
    {
        if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
        return juce::String (juce::roundToInt (v)) + " Hz";
    }

    juce::String formatPan (float v, int)
    {
        const int p = juce::roundToInt (v * 100.0f);
        if (p == 0) return "C";
        return p < 0 ? "L" + juce::String (-p) : "R" + juce::String (p);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const int v = 1; // parameter version hint

    // ---------------- Master ----------------
    layout.add (std::make_unique<APC> (juce::ParameterID { routing, v }, "Routing",
                                       juce::StringArray { "Serial", "Parallel" }, 1));
    layout.add (std::make_unique<APF> (juce::ParameterID { mix, v }, "Mix",
                                       juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f,
                                       Attr().withStringFromValueFunction (formatPercent)));
    layout.add (std::make_unique<APF> (juce::ParameterID { output, v }, "Output",
                                       juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction (formatDb)));

    // ---------------- Pre-overdrive ----------------
    layout.add (std::make_unique<APB> (juce::ParameterID { driveOn, v }, "Drive On", false));
    layout.add (std::make_unique<APF> (juce::ParameterID { drive, v }, "Drive",
                                       juce::NormalisableRange<float> (0.0f, 36.0f, 0.1f), 12.0f,
                                       Attr().withStringFromValueFunction (formatDb)));
    layout.add (std::make_unique<APF> (juce::ParameterID { driveTone, v }, "Drive Tone",
                                       skewed (500.0f, 20000.0f, 4000.0f), 8000.0f,
                                       Attr().withStringFromValueFunction (formatHz)));
    layout.add (std::make_unique<APF> (juce::ParameterID { driveOut, v }, "Drive Output",
                                       juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction (formatDb)));
    layout.add (std::make_unique<APC> (juce::ParameterID { driveType, v }, "Drive Type",
                                       juce::StringArray { "Soft", "Tube", "Hard" }, 0));

    // ---------------- Delay lines ----------------
    juce::StringArray divNames;
    for (auto& d : divisions) divNames.add (d.name);

    const float defaultTimes[numDelays] = { 375.0f, 500.0f, 750.0f };
    const int   defaultDivs[numDelays]  = { 8, 9, 11 }; // 1/8D, 1/4, 1/4D
    const float defaultPans[numDelays]  = { 0.0f, -0.5f, 0.5f };

    for (int i = 0; i < numDelays; ++i)
    {
        const juce::String n = "Delay " + juce::String (i + 1) + " ";

        layout.add (std::make_unique<APB> (juce::ParameterID { delay (i, "on"), v }, n + "On", i == 0));
        layout.add (std::make_unique<APF> (juce::ParameterID { delay (i, "time"), v }, n + "Time",
                                           skewed (1.0f, maxDelayMs, 500.0f, 0.1f), defaultTimes[i],
                                           Attr().withStringFromValueFunction (formatMs)));
        layout.add (std::make_unique<APB> (juce::ParameterID { delay (i, "sync"), v }, n + "Sync", false));
        layout.add (std::make_unique<APC> (juce::ParameterID { delay (i, "division"), v }, n + "Division",
                                           divNames, defaultDivs[i]));
        layout.add (std::make_unique<APF> (juce::ParameterID { delay (i, "feedback"), v }, n + "Feedback",
                                           juce::NormalisableRange<float> (0.0f, 110.0f, 0.1f), 35.0f,
                                           Attr().withStringFromValueFunction (formatPercent)));
        layout.add (std::make_unique<APF> (juce::ParameterID { delay (i, "level"), v }, n + "Level",
                                           juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 80.0f,
                                           Attr().withStringFromValueFunction (formatPercent)));
        layout.add (std::make_unique<APF> (juce::ParameterID { delay (i, "pan"), v }, n + "Pan",
                                           juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), defaultPans[i],
                                           Attr().withStringFromValueFunction (formatPan)));
        layout.add (std::make_unique<APB> (juce::ParameterID { delay (i, "pingpong"), v }, n + "Ping-Pong", false));
    }

    // ---------------- Modulation ----------------
    layout.add (std::make_unique<APB> (juce::ParameterID { modOn, v }, "Mod On", false));
    layout.add (std::make_unique<APF> (juce::ParameterID { modRate, v }, "Mod Rate",
                                       skewed (0.05f, 10.0f, 1.0f, 0.01f), 0.6f,
                                       Attr().withStringFromValueFunction ([] (float x, int) { return juce::String (x, 2) + " Hz"; })));
    layout.add (std::make_unique<APF> (juce::ParameterID { modDepth, v }, "Mod Depth",
                                       skewed (0.0f, maxModDepthMs, 2.0f, 0.01f), 1.5f,
                                       Attr().withStringFromValueFunction ([] (float x, int) { return juce::String (x, 2) + " ms"; })));
    layout.add (std::make_unique<APF> (juce::ParameterID { modSpread, v }, "Mod Stereo Spread",
                                       juce::NormalisableRange<float> (0.0f, 180.0f, 1.0f), 90.0f,
                                       Attr().withStringFromValueFunction ([] (float x, int) { return juce::String (juce::roundToInt (x)) + juce::String::fromUTF8 ("\xc2\xb0"); })));
    layout.add (std::make_unique<APC> (juce::ParameterID { modShape, v }, "Mod Shape",
                                       juce::StringArray { "Sine", "Triangle", "Random" }, 0));

    // ---------------- Filters ----------------
    layout.add (std::make_unique<APF> (juce::ParameterID { hpf, v }, "High-Pass",
                                       skewed (hpfOffHz, 2000.0f, 200.0f), 100.0f,
                                       Attr().withStringFromValueFunction ([] (float x, int n) { return x <= hpfOffHz + 0.5f ? juce::String ("Off") : formatHz (x, n); })));
    layout.add (std::make_unique<APF> (juce::ParameterID { lpf, v }, "Low-Pass",
                                       skewed (1000.0f, lpfOffHz, 5000.0f), 8000.0f,
                                       Attr().withStringFromValueFunction ([] (float x, int n) { return x >= lpfOffHz - 1.0f ? juce::String ("Off") : formatHz (x, n); })));
    layout.add (std::make_unique<APF> (juce::ParameterID { filterQ, v }, "Filter Resonance",
                                       juce::NormalisableRange<float> (0.5f, 4.0f, 0.01f, 0.5f), 0.707f,
                                       Attr().withStringFromValueFunction ([] (float x, int) { return "Q " + juce::String (x, 2); })));
    layout.add (std::make_unique<APC> (juce::ParameterID { filterPos, v }, "Filter Position",
                                       juce::StringArray { "Feedback", "Output" }, 0));

    // ---------------- Dynamic delay (ducker) ----------------
    layout.add (std::make_unique<APB> (juce::ParameterID { duckOn, v }, "Duck On", false));
    layout.add (std::make_unique<APF> (juce::ParameterID { duckThresh, v }, "Duck Threshold",
                                       juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -24.0f,
                                       Attr().withStringFromValueFunction (formatDb)));
    layout.add (std::make_unique<APF> (juce::ParameterID { duckRatio, v }, "Duck Ratio",
                                       skewed (1.0f, 20.0f, 4.0f, 0.1f), 4.0f,
                                       Attr().withStringFromValueFunction (formatRatio)));
    layout.add (std::make_unique<APF> (juce::ParameterID { duckKnee, v }, "Duck Knee",
                                       juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f,
                                       Attr().withStringFromValueFunction (formatDb)));
    layout.add (std::make_unique<APF> (juce::ParameterID { duckAttack, v }, "Duck Attack",
                                       skewed (0.1f, 200.0f, 10.0f, 0.1f), 5.0f,
                                       Attr().withStringFromValueFunction (formatMs)));
    layout.add (std::make_unique<APF> (juce::ParameterID { duckHold, v }, "Duck Hold",
                                       skewed (0.0f, 1000.0f, 150.0f, 1.0f), 80.0f,
                                       Attr().withStringFromValueFunction (formatMs)));
    layout.add (std::make_unique<APF> (juce::ParameterID { duckRelease, v }, "Duck Release",
                                       skewed (10.0f, 3000.0f, 300.0f, 1.0f), 350.0f,
                                       Attr().withStringFromValueFunction (formatMs)));
    layout.add (std::make_unique<APF> (juce::ParameterID { duckMakeup, v }, "Duck Makeup",
                                       juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction (formatDb)));
    layout.add (std::make_unique<APC> (juce::ParameterID { duckSource, v }, "Duck Source",
                                       juce::StringArray { "Input", "Sidechain" }, 0));

    return layout;
}
}
