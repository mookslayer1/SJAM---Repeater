#pragma once

#include <cmath>
#include <algorithm>

namespace sjam
{
/** Topology-preserving-transform state-variable filter (12 dB/oct), stereo. */
class SVF
{
public:
    enum class Mode { lowPass, highPass };

    void setMode (Mode m) noexcept { mode = m; }

    void setParams (float cutoffHz, float q, double sampleRate) noexcept
    {
        const float fc = std::clamp (cutoffHz, 10.0f, (float) (sampleRate * 0.49));
        g  = std::tan (3.14159265358979f * fc / (float) sampleRate);
        k  = 1.0f / std::max (q, 0.1f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0f; }

    inline float process (float v0, int ch) noexcept
    {
        const float v3 = v0 - ic2[ch];
        const float v1 = a1 * ic1[ch] + a2 * v3;
        const float v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
        ic1[ch] = 2.0f * v1 - ic1[ch];
        ic2[ch] = 2.0f * v2 - ic2[ch];
        return mode == Mode::lowPass ? v2 : v0 - k * v1 - v2;
    }

private:
    Mode mode = Mode::lowPass;
    float g = 0.0f, k = 1.414f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    float ic1[2] {}, ic2[2] {};
};

/** HPF + LPF pair with "off" positions at the range extremes. */
class ToneFilter
{
public:
    ToneFilter() { hp.setMode (SVF::Mode::highPass); lp.setMode (SVF::Mode::lowPass); }

    void set (float hpHz, bool hpEnabled, float lpHz, bool lpEnabled, float q, double sr) noexcept
    {
        if (hpEnabled && ! hpOn) hp.reset();
        if (lpEnabled && ! lpOn) lp.reset();
        hpOn = hpEnabled; lpOn = lpEnabled;
        if (hpOn) hp.setParams (hpHz, q, sr);
        if (lpOn) lp.setParams (lpHz, q, sr);
    }

    void reset() noexcept { hp.reset(); lp.reset(); }

    inline float process (float x, int ch) noexcept
    {
        if (hpOn) x = hp.process (x, ch);
        if (lpOn) x = lp.process (x, ch);
        return x;
    }

private:
    SVF hp, lp;
    bool hpOn = false, lpOn = false;
};

/** One-pole DC blocker, stereo. */
class DCBlocker
{
public:
    void prepare (double sr, float cutoffHz = 5.0f) noexcept
    {
        r = 1.0f - (6.2831853f * cutoffHz / (float) sr);
        reset();
    }
    void reset() noexcept { x1[0] = x1[1] = y1[0] = y1[1] = 0.0f; }

    inline float process (float x, int ch) noexcept
    {
        const float y = x - x1[ch] + r * y1[ch];
        x1[ch] = x; y1[ch] = y;
        return y;
    }

private:
    float r = 0.999f, x1[2] {}, y1[2] {};
};

/** Per-sample one-pole parameter smoother. */
struct Smoother
{
    float current = 0.0f, target = 0.0f, coef = 0.001f;

    void prepare (double sr, float timeMs, float initial) noexcept
    {
        coef = 1.0f - std::exp (-1.0f / (float) (timeMs * 0.001 * sr));
        current = target = initial;
    }
    void setTarget (float t) noexcept { target = t; }
    void snap() noexcept { current = target; }
    inline float next() noexcept { current += (target - current) * coef; return current; }
};
}
