#pragma once

#include <cmath>
#include <cstdint>

namespace sjam
{
/** Shared-phase LFO used for delay-time modulation. Each tap reads it at its own phase offset. */
class Lfo
{
public:
    enum class Shape { sine = 0, triangle, random };

    void prepare (double sampleRate) { sr = sampleRate; phase = 0.0; }
    void reset() { phase = 0.0; }

    inline void advance (float rateHz) noexcept { phase += (double) rateHz / sr; if (phase > 1.0e6) phase -= 1.0e6; }

    /** Returns -1..1. 'offset' is in cycles, 'seed' decorrelates the random shape. */
    inline float value (Shape shape, double offset, uint32_t seed) const noexcept
    {
        const double p = phase + offset;
        switch (shape)
        {
            case Shape::triangle:
            {
                const double f = p - std::floor (p);
                return (float) (f < 0.5 ? 4.0 * f - 1.0 : 3.0 - 4.0 * f);
            }
            case Shape::random:
            {
                // Smooth value noise: cosine-interpolated random points, one per cycle.
                const double fl = std::floor (p);
                const float f = (float) (p - fl);
                const auto i = (uint32_t) (int64_t) fl;
                const float a = hash (i, seed), b = hash (i + 1u, seed);
                const float t = 0.5f - 0.5f * std::cos (3.14159265f * f);
                return a + (b - a) * t;
            }
            case Shape::sine:
            default:
                return (float) std::sin (6.283185307179586 * p);
        }
    }

private:
    static inline float hash (uint32_t x, uint32_t seed) noexcept
    {
        x ^= seed * 0x9E3779B9u;
        x ^= x >> 16; x *= 0x7feb352du;
        x ^= x >> 15; x *= 0x846ca68bu;
        x ^= x >> 16;
        return (float) x / 2147483648.0f - 1.0f;
    }

    double sr = 44100.0, phase = 0.0;
};
}
