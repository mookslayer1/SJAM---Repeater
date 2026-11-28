#pragma once

#include <cmath>
#include <algorithm>

namespace sjam
{
/**
    Compressor-style ducker for the wet signal.
    The detector listens to the dry input (or an external sidechain); while that signal is above
    threshold the repeats are pushed down, then they swell back up in the gaps.
    Controls follow a modern compressor: threshold, ratio, knee, attack, hold, release, makeup.
*/
class Ducker
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { envDb = 0.0f; holdCounter = 0; }

    void setParams (float thresholdDb, float ratio, float kneeDb,
                    float attackMs, float holdMs, float releaseMs, float makeupDb) noexcept
    {
        threshold = thresholdDb;
        slope     = 1.0f / std::max (ratio, 1.0f) - 1.0f; // <= 0
        knee      = std::max (kneeDb, 0.0f);
        attCoef   = std::exp (-1.0f / (float) (std::max (attackMs, 0.01f) * 0.001 * sr));
        relCoef   = std::exp (-1.0f / (float) (std::max (releaseMs, 1.0f) * 0.001 * sr));
        holdSamples = (int) (holdMs * 0.001 * sr);
        makeup    = makeupDb;
    }

    /** Takes the detector's absolute peak for this sample, returns the linear wet gain. */
    inline float process (float detectorAbs) noexcept
    {
        const float levelDb = 20.0f * std::log10 (std::max (detectorAbs, 1.0e-6f));
        const float reduction = -gainComputer (levelDb); // positive dB of reduction

        if (reduction > envDb)
        {
            envDb = reduction + (envDb - reduction) * attCoef;
            holdCounter = holdSamples;
        }
        else if (holdCounter > 0)
        {
            --holdCounter;
        }
        else
        {
            envDb = reduction + (envDb - reduction) * relCoef;
        }

        return std::pow (10.0f, (makeup - envDb) * 0.05f);
    }

    float getReductionDb() const noexcept { return envDb; }

private:
    inline float gainComputer (float x) const noexcept
    {
        const float over = x - threshold;
        if (knee > 0.0f && 2.0f * std::abs (over) <= knee)
        {
            const float t = over + knee * 0.5f;
            return slope * t * t / (2.0f * knee);
        }
        return over > 0.0f ? slope * over : 0.0f;
    }

    double sr = 44100.0;
    float threshold = -24.0f, slope = -0.75f, knee = 6.0f, makeup = 0.0f;
    float attCoef = 0.0f, relCoef = 0.0f, envDb = 0.0f;
    int holdSamples = 0, holdCounter = 0;
};
}
