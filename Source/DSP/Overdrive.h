#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Filters.h"

namespace sjam
{
/** Pre-delay overdrive: 2x oversampled waveshaper, post tone filter and output trim. */
class Overdrive
{
public:
    enum class Type { soft = 0, tube, hard };

    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampler->initProcessing ((size_t) maxBlockSize);
        dc.prepare (sr, 10.0f);
        reset();
    }

    void reset()
    {
        if (oversampler) oversampler->reset();
        dc.reset();
        toneState[0] = toneState[1] = 0.0f;
    }

    /** Processes the first two channels of 'buffer' in place. */
    void process (juce::AudioBuffer<float>& buffer, int numSamples,
                  float driveDb, float toneHz, float outDb, Type type)
    {
        const float targetGain = juce::Decibels::decibelsToGain (driveDb);
        const float targetOut  = juce::Decibels::decibelsToGain (outDb) / std::sqrt (targetGain);

        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), 2, (size_t) numSamples);
        auto up = oversampler->processSamplesUp (block);
        const int upN = (int) up.getNumSamples();

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = up.getChannelPointer ((size_t) ch);
            for (int n = 0; n < upN; ++n)
            {
                const float t = (float) n / (float) upN;
                const float g = lastGain + (targetGain - lastGain) * t;
                d[n] = shape (d[n] * g, type);
            }
        }

        oversampler->processSamplesDown (block);

        const float a = std::exp (-6.2831853f * std::min (toneHz, (float) (sr * 0.45)) / (float) sr);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            float s = toneState[ch];
            for (int n = 0; n < numSamples; ++n)
            {
                const float t = (float) n / (float) numSamples;
                const float o = lastOut + (targetOut - lastOut) * t;
                float x = d[n];
                if (type == Type::tube) x = dc.process (x, ch);
                s = (1.0f - a) * x + a * s;
                d[n] = s * o;
            }
            toneState[ch] = s;
        }

        lastGain = targetGain;
        lastOut  = targetOut;
    }

private:
    static inline float shape (float x, Type type) noexcept
    {
        switch (type)
        {
            case Type::tube: return std::tanh (x + 0.3f) - 0.29131261f;  // asymmetric -> even harmonics
            case Type::hard: return std::clamp (x, -1.0f, 1.0f);
            case Type::soft:
            default:         return std::tanh (x);
        }
    }

    double sr = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    DCBlocker dc;
    float toneState[2] {};
    float lastGain = 1.0f, lastOut = 1.0f;
};
}
