#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Filters.h"

namespace sjam
{
/**
    Low-headroom overdrive that morphs into a squishy fuzz.

    - Even at 0 % the stage runs ~6 dB hot into a soft curve, so peaks round off smoothly.
    - As Drive rises, gain climbs to +46 dB, an asymmetric bias adds even harmonics, and a
      sag (envelope-driven gain drop) compresses the attack: the "squish" of a starved fuzz.
    - A bass-tightening high-pass rises with the drive so the fuzz doesn't turn to mud.
    - 2x oversampled; post tone (low-pass) and output trim; click-free on/off blend.

    Processes stereo blocks of up to the prepared block size.
*/
class Overdrive
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampler->initProcessing ((size_t) maxBlockSize);
        maxBlock = maxBlockSize;
        dc.prepare (sr, 8.0f);

        const double osr = sr * 2.0;
        envAttack  = 1.0f - std::exp (-1.0f / (float) (0.001 * osr));
        envRelease = 1.0f - std::exp (-1.0f / (float) (0.060 * osr));
        reset();
    }

    void reset()
    {
        if (oversampler) oversampler->reset();
        dc.reset();
        tone[0] = tone[1] = 0.0f;
        hpX[0] = hpX[1] = hpY[0] = hpY[1] = 0.0f;
        env[0] = env[1] = 0.0f;
        blend = 0.0f;
    }

    /** True while the stage is on or still fading out. */
    bool isActive() const noexcept { return blend > 0.0f || targetOn; }

    void setOn (bool on) noexcept { targetOn = on; }

    /** amount 0..1, tone in Hz, output trim in dB. In-place on L/R. */
    void process (float* L, float* R, int n, float amount, float toneHz, float outDb)
    {
        if (! isActive() || n <= 0) return;
        jassert (n <= maxBlock);

        amount = juce::jlimit (0.0f, 1.0f, amount);

        // Keep clean copies for the on/off crossfade.
        std::copy (L, L + n, cleanL);
        std::copy (R, R + n, cleanR);

        // Bass tightening before the shaper: 30 Hz at 0 %, ~250 Hz flat out.
        const float hpHz = 30.0f + 220.0f * amount * amount;
        const float hpA = std::exp (-6.2831853f * hpHz / (float) sr);
        float* io[2] = { L, R };
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float x = io[ch][i];
                const float y = hpA * (hpY[ch] + x - hpX[ch]);
                hpX[ch] = x; hpY[ch] = y;
                io[ch][i] = y;
            }

        // Shaper (oversampled)
        const float startA = lastAmount, endA = amount;
        juce::dsp::AudioBlock<float> block (io, 2, (size_t) n);
        auto up = oversampler->processSamplesUp (block);
        const int upN = (int) up.getNumSamples();

        const Curve c0 = curve (startA), c1 = curve (endA);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = up.getChannelPointer ((size_t) ch);
            float e = env[ch];
            for (int i = 0; i < upN; ++i)
            {
                const float t = (float) i / (float) upN;
                const float gain   = c0.gain   + (c1.gain   - c0.gain)   * t;
                const float bias   = c0.bias   + (c1.bias   - c0.bias)   * t;
                const float offset = c0.offset + (c1.offset - c0.offset) * t;
                const float sag    = c0.sag    + (c1.sag    - c0.sag)    * t;
                const float mk     = c0.makeup + (c1.makeup - c0.makeup) * t;

                // Sag follows the playing level (before gain), so it squeezes harder the harder you hit it.
                const float ax = std::abs (d[i]);
                e += (ax > e ? envAttack : envRelease) * (ax - e);
                const float x = d[i] * gain;

                const float u = x / (1.0f + sag * e) + bias;
                d[i] = (std::tanh (u) - offset) * mk;
            }
            env[ch] = e;
        }

        oversampler->processSamplesDown (block);
        lastAmount = amount;

        // Post: DC block, tone, output, on/off blend
        const float toneA = std::exp (-6.2831853f * std::min (toneHz, (float) (sr * 0.45)) / (float) sr);
        const float outTarget = juce::Decibels::decibelsToGain (outDb);
        const float blendStep = 1.0f / (0.015f * (float) sr); // 15 ms fade
        const float* clean[2] = { cleanL, cleanR };

        float b = blend;
        for (int ch = 0; ch < 2; ++ch)
        {
            b = blend;
            float s = tone[ch];
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) n;
                const float o = lastOut + (outTarget - lastOut) * t;
                b = targetOn ? std::min (1.0f, b + blendStep) : std::max (0.0f, b - blendStep);

                const float x = dc.process (io[ch][i], ch);
                s = (1.0f - toneA) * x + toneA * s;
                io[ch][i] = clean[ch][i] + (s * o - clean[ch][i]) * b;
            }
            tone[ch] = s;
        }
        blend = b;
        lastOut = outTarget;
    }

private:
    struct Curve { float gain, bias, offset, sag, makeup; };

    /** Maps the Drive amount (0..1) to the shaper settings. */
    static Curve curve (float a) noexcept
    {
        Curve c;
        const float a2 = a * a;
        c.gain   = juce::Decibels::decibelsToGain (6.0f + 40.0f * std::pow (a, 1.4f));
        c.bias   = 0.35f * a2;            // asymmetry -> even harmonics as it fuzzes up
        c.offset = std::tanh (c.bias);
        c.sag    = 4.0f * a2 * a;         // gain sag on loud notes -> squish
        constexpr float ref = 0.25f;      // level compensation around -12 dBFS programme
        c.makeup = ref / std::tanh (c.gain * ref);
        return c;
    }

    static constexpr int maxChunk = 512;

    double sr = 44100.0;
    int maxBlock = 32;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    DCBlocker dc;
    float tone[2] {}, hpX[2] {}, hpY[2] {}, env[2] {};
    float envAttack = 0.1f, envRelease = 0.001f;
    float lastAmount = 0.3f, lastOut = 1.0f, blend = 0.0f;
    bool targetOn = false;
    float cleanL[maxChunk] {}, cleanR[maxChunk] {};
};
}
