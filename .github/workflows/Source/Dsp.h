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

// Primitiva del residuo shape(t) - t, para antialiasing sin latencia (ADAA).
inline double residualIntegral (double u, double s, int mode) noexcept
{
    const double a = std::abs (u);

    if (mode == soft && s > 1.0e-4)
    {
        const double lo = 1.0 - s, hi = 1.0 + s;
        if (a <= lo) return 0.0;
        if (a < hi)  return -(a - lo) * (a - lo) * (a - lo) / (12.0 * s);
        return -2.0 * s * s / 3.0 - ((a - 1.0) * (a - 1.0) - s * s) / 2.0;
    }
    if (mode == roundMode && s > 1.0e-4)
    {
        const double t = 1.0 - s;
        if (a <= t) return 0.0;
        const double z = (a - t) / s;
        return -(a - t) * (a - t) / 2.0 + s * s * (z + std::log1p (std::exp (-2.0 * z)) - std::log (2.0));
    }
    return a <= 1.0 ? 0.0 : -(a - 1.0) * (a - 1.0) / 2.0;
}

// Solo se suaviza lo que el recorte quita: sin recorte, la señal sale idéntica.
inline float shapeAdaa (float u, float previous, float softness, int mode) noexcept
{
    const double du = (double) u - (double) previous;
    if (std::abs (du) < 1.0e-4)
    {
        const float m = 0.5f * (u + previous);
        return u + (shape (m, softness, mode) - m);
    }
    return u + (float) ((residualIntegral (u, softness, mode) - residualIntegral (previous, softness, mode)) / du);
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

    float gain (float level, float transientDb, float sustainDb, float sensitivity) noexcept
    {
        follow (fast, level, fastA, rel);
        follow (slow, level, slowA, rel);
        follow (body, level, bodyA, rel);
        follow (tail, level, bodyA, longRel);

        const float range = 24.0f - 18.0f * sensitivity; // más sensibilidad, menos dB para actuar al máximo
        const float t = amount (fast, slow, range), s = amount (tail, body, range);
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

    static float amount (float upper, float lower, float range) noexcept
    {
        if (upper < 1.0e-4f) return 0.0f;
        const float db = 20.0f * std::log10 (upper / std::max (lower, 1.0e-6f));
        return std::min (1.0f, std::max (0.0f, db / range));
    }

    double sr = 48000.0;
    float fast = 0, slow = 0, body = 0, tail = 0;
    float fastA = 0, slowA = 0, rel = 0, longRel = 0, bodyA = 0;
};
}
