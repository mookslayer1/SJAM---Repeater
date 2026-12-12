#pragma once

#include "Filters.h"
#include <vector>

namespace sjam
{
/**
    Stereo feedback delay line.
    - Hermite-interpolated reads so modulation and time changes are smooth
    - Delay time glides (tape-style) when changed
    - Optional HPF/LPF inside the feedback loop
    - Soft saturation in the loop so feedback above 100% blooms instead of exploding
    - Optional ping-pong (mono-summed input, cross-coupled feedback)
*/
class DelayLine
{
public:
    void prepare (double sampleRate, double maxDelaySeconds)
    {
        sr = sampleRate;
        int needed = (int) std::ceil (maxDelaySeconds * sr) + 8;
        size = 1;
        while (size < needed) size <<= 1;
        mask = size - 1;
        for (auto& b : buffer) b.assign ((size_t) size, 0.0f);

        timeCoef = 1.0f - std::exp (-1.0f / (float) (0.08 * sr)); // ~80 ms glide
        feedback.prepare (sr, 20.0f, 0.0f);
        dc.prepare (sr, 5.0f);
        reset();
    }

    void reset()
    {
        for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f);
        writePos = 0;
        currentDelay = targetDelay;
        filter.reset();
        dc.reset();
    }

    void setDelaySamples (float samples) noexcept
    {
        targetDelay = std::clamp (samples, 4.0f, (float) (size - 8));
    }
    void snapDelay() noexcept { currentDelay = targetDelay; }

    void setFeedback (float fb) noexcept { feedback.setTarget (fb); }
    void setPingPong (bool shouldPingPong) noexcept { pingPong = shouldPingPong; }

    void setFilter (float hpHz, bool hpOn, float lpHz, bool lpOn, float q, bool inLoop) noexcept
    {
        filterInLoop = inLoop;
        filter.set (hpHz, hpOn, lpHz, lpOn, q, sr);
    }

    inline void process (float inL, float inR, float modL, float modR, float& outL, float& outR) noexcept
    {
        currentDelay += (targetDelay - currentDelay) * timeCoef;

        float yL = read (0, currentDelay + modL);
        float yR = read (1, currentDelay + modR);

        if (filterInLoop)
        {
            yL = filter.process (yL, 0);
            yR = filter.process (yR, 1);
        }

        outL = yL;
        outR = yR;

        const float fb = feedback.next();
        const float fL = saturate (dc.process (yL, 0) * fb);
        const float fR = saturate (dc.process (yR, 1) * fb);

        float wL, wR;
        if (pingPong)
        {
            wL = 0.5f * (inL + inR) + fR;
            wR = fL;
        }
        else
        {
            wL = inL + fL;
            wR = inR + fR;
        }

        buffer[0][(size_t) writePos] = wL;
        buffer[1][(size_t) writePos] = wR;
        writePos = (writePos + 1) & mask;
    }

    static constexpr int maxBlock = 64;

    /**
        Block version with a feedback-loop insert. Reads n samples, hands them to loop (yL, yR, n)
        to be processed in place (drive, filter, vibrato...), then outputs them and feeds them back.
        Because the delay is always longer than the block, every sample read was written in an
        earlier block, so whole-block processors can sit inside the loop.
    */
    template <typename LoopFn>
    void processBlock (float* L, float* R, int n, const float* modL, const float* modR, LoopFn&& loop) noexcept
    {
        jassert (n <= maxBlock);
        float yL[maxBlock], yR[maxBlock];
        const float minDelay = (float) n + 3.0f;

        for (int i = 0; i < n; ++i)
        {
            currentDelay += (targetDelay - currentDelay) * timeCoef;
            yL[i] = read (0, std::max (currentDelay + modL[i], minDelay), writePos + i);
            yR[i] = read (1, std::max (currentDelay + modR[i], minDelay), writePos + i);
            if (filterInLoop)
            {
                yL[i] = filter.process (yL[i], 0);
                yR[i] = filter.process (yR[i], 1);
            }
        }

        loop (yL, yR, n);

        for (int i = 0; i < n; ++i)
        {
            const float fb = feedback.next();
            const float fL = saturate (dc.process (yL[i], 0) * fb);
            const float fR = saturate (dc.process (yR[i], 1) * fb);
            const int w = (writePos + i) & mask;
            if (pingPong)
            {
                buffer[0][(size_t) w] = 0.5f * (L[i] + R[i]) + fR;
                buffer[1][(size_t) w] = fL;
            }
            else
            {
                buffer[0][(size_t) w] = L[i] + fL;
                buffer[1][(size_t) w] = R[i] + fR;
            }
            L[i] = yL[i];
            R[i] = yR[i];
        }
        writePos = (writePos + n) & mask;
    }

private:
    static inline float saturate (float x) noexcept
    {
        // Linear below -3 dBFS, then a smooth knee towards a +3.5 dBFS ceiling.
        // Normal feedback stays clean; feedback above 100 % blooms instead of exploding.
        constexpr float knee = 0.7f, ceiling = 1.5f, span = ceiling - knee;
        const float a = std::abs (x);
        if (a <= knee) return x;
        return std::copysign (knee + span * std::tanh ((a - knee) / span), x);
    }

    inline float read (int ch, float delay) const noexcept { return read (ch, delay, writePos); }

    inline float read (int ch, float delay, int fromPos) const noexcept
    {
        const float pos = (float) fromPos - delay;
        const float fl  = std::floor (pos);
        const int   i   = (int) fl;
        const float f   = pos - fl;
        const auto& b   = buffer[(size_t) ch];

        const float xm1 = b[(size_t) ((i - 1) & mask)];
        const float x0  = b[(size_t) (i & mask)];
        const float x1  = b[(size_t) ((i + 1) & mask)];
        const float x2  = b[(size_t) ((i + 2) & mask)];

        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    double sr = 44100.0;
    std::vector<float> buffer[2];
    int size = 0, mask = 0, writePos = 0;
    float targetDelay = 1000.0f, currentDelay = 1000.0f, timeCoef = 0.001f;
    Smoother feedback;
    ToneFilter filter;
    DCBlocker dc;
    bool filterInLoop = true, pingPong = false;
};
}
