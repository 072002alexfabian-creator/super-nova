#pragma once
#include <algorithm>
#include <cmath>

namespace dsp_core
{
enum Mode { hard = 0, soft = 1, roundMode = 2 };

// Curva estática normalizada (techo = 1). softness en 0..1.
inline float shape (float u, float softness, int mode) noexcept
{
    const float a = std::abs (u);
    float y = std::min (a, 1.0f);

    if (mode == soft && softness > 1.0e-4f)
    {
        const float lo = 1.0f - softness, hi = 1.0f + softness;
        if (a <= lo)      y = a;
        else if (a >= hi) y = 1.0f;
        else              y = a - (a - lo) * (a - lo) / (4.0f * softness);
    }
    else if (mode == roundMode && softness > 1.0e-4f)
    {
        const float t = 1.0f - softness;
        y = a <= t ? a : t + softness * std::tanh ((a - t) / softness);
    }

    return std::copysign (y, u);
}

// Realce/atenuación de ataque y cola para percusión.
class DrumShaper
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept { fast = slow = body = tail = 0.0f; }

    void setTimes (float attackMs, float releaseMs) noexcept
    {
        fastA = coef (0.3f);          slowA = coef (attackMs);
        rel   = coef (releaseMs);     longRel = coef (releaseMs * 4.0f);
        bodyA = coef (5.0f);
    }

    float gain (float level, float transientDb, float sustainDb) noexcept
    {
        follow (fast, level, fastA, rel);
        follow (slow, level, slowA, rel);
        follow (body, level, bodyA, rel);
        follow (tail, level, bodyA, longRel);

        const float t = amount (fast, slow), s = amount (tail, body);
        return std::pow (10.0f, (t * transientDb + s * sustainDb) / 20.0f);
    }

private:
    float coef (float ms) const noexcept { return (float) std::exp (-1.0 / (0.001 * ms * sr)); }

    static void follow (float& env, float x, float a, float r) noexcept
    {
        const float c = x > env ? a : r;
        env = c * env + (1.0f - c) * x;
        if (env < 1.0e-9f) env = 0.0f;
    }

    static float amount (float upper, float lower) noexcept
    {
        if (upper < 1.0e-4f) return 0.0f;
        const float db = 20.0f * std::log10 (upper / std::max (lower, 1.0e-6f));
        return std::min (1.0f, std::max (0.0f, db / 12.0f));
    }

    double sr = 48000.0;
    float fast = 0, slow = 0, body = 0, tail = 0;
    float fastA = 0, slowA = 0, rel = 0, longRel = 0, bodyA = 0;
};
}
