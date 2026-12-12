#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include "Dsp.h"

// Motor fuera de tiempo real: limpia el audio, detecta golpes y los clasifica.
namespace engine
{
using Buffer = juce::AudioBuffer<float>;

enum Type { kick = 0, snare, hat, perc };
inline const char* typeName (int t) { const char* n[] = { "KICK", "SNARE", "HAT", "PERC" }; return n[t]; }

struct Settings { float clean = 0.5f, punch = 0.25f, low = 0, air = 0, sens = 0.5f, output = 0; };
struct Hit { int start = 0, length = 0, type = perc; Buffer audio; };
struct Result
{
    double sampleRate = 44100;
    Buffer original, loop;
    std::vector<Hit> hits;
};

// Pasa-altos suave: quita DC y retumbe sin añadir eco antes del golpe.
inline void removeRumble (Buffer& b, double sr)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        juce::IIRFilter f;
        f.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 10.0));
        f.processSamples (b.getWritePointer (c), b.getNumSamples());
    }
}

// Reducción de ruido espectral. El perfil de ruido sale de los tramos más silenciosos.
inline void denoise (Buffer& b, float amount)
{
    if (amount <= 0.001f) return;
    constexpr int order = 11, size = 1 << order, hop = size / 4, bins = size / 2 + 1;
    juce::dsp::FFT fft (order);
    std::vector<float> window ((size_t) size);
    for (int i = 0; i < size; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);

    const int n = b.getNumSamples(), frames = (n + size) / hop + 1;
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        std::vector<std::vector<float>> spec ((size_t) frames, std::vector<float> ((size_t) size * 2, 0.0f));
        const float* in = b.getReadPointer (c);
        for (int f = 0; f < frames; ++f)
        {
            auto& s = spec[(size_t) f];
            for (int i = 0; i < size; ++i)
            {
                const int p = f * hop - size + hop + i;
                s[(size_t) i] = (p >= 0 && p < n) ? in[p] * window[(size_t) i] : 0.0f;
            }
            fft.performRealOnlyForwardTransform (s.data());
        }

        std::vector<float> noise ((size_t) bins), column;
        for (int k = 0; k < bins; ++k)
        {
            column.clear();
            for (int f = 3; f < frames - 4; ++f) // sin los bordes rellenos con ceros
                column.push_back (std::hypot (spec[(size_t) f][(size_t) (2 * k)], spec[(size_t) f][(size_t) (2 * k + 1)]));
            if (column.empty()) continue;
            const auto at = column.begin() + (long) (column.size() / 10);
            std::nth_element (column.begin(), at, column.end());
            noise[(size_t) k] = 2.5f * *at; // del percentil 10 al nivel medio del ruido
        }

        const float floorGain = juce::Decibels::decibelsToGain (-30.0f * amount);
        std::vector<float> gain ((size_t) bins, 1.0f), target ((size_t) bins);
        std::vector<float> out ((size_t) n, 0.0f), norm ((size_t) n, 0.0f);
        for (int f = 0; f < frames; ++f)
        {
            auto& s = spec[(size_t) f];
            for (int k = 0; k < bins; ++k)
            {
                const float mag = std::hypot (s[(size_t) (2 * k)], s[(size_t) (2 * k + 1)]) + 1.0e-12f;
                const float ratio = noise[(size_t) k] * (1.0f + 2.0f * amount) / mag;
                target[(size_t) k] = juce::jmax (floorGain, 1.0f - ratio * ratio);
            }
            for (int k = 0; k < bins; ++k)
            {
                const float t = (target[(size_t) juce::jmax (0, k - 1)] + 2.0f * target[(size_t) k]
                                 + target[(size_t) juce::jmin (bins - 1, k + 1)]) * 0.25f;
                auto& g = gain[(size_t) k]; // abre al instante, cierra suave
                g = t > g ? t : 0.6f * g + 0.4f * t;
                s[(size_t) (2 * k)] *= g;
                s[(size_t) (2 * k + 1)] *= g;
            }
            fft.performRealOnlyInverseTransform (s.data());
            for (int i = 0; i < size; ++i)
            {
                const int p = f * hop - size + hop + i;
                if (p < 0 || p >= n) continue;
                out[(size_t) p] += s[(size_t) i] * window[(size_t) i];
                norm[(size_t) p] += window[(size_t) i] * window[(size_t) i];
            }
        }
        for (int i = 0; i < n; ++i)
            b.setSample (c, i, norm[(size_t) i] > 1.0e-6f ? out[(size_t) i] / norm[(size_t) i] : 0.0f);
    }
}

inline void punchAndTone (Buffer& b, double sr, const Settings& s)
{
    dsp_core::DrumShaper shaper;
    shaper.prepare (sr);
    shaper.setTimes (12.0f, 100.0f);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        float level = 0;
        for (int c = 0; c < b.getNumChannels(); ++c) level = juce::jmax (level, std::abs (b.getSample (c, i)));
        const float g = shaper.gain (level, s.punch * 9.0f, 0.0f, 0.65f);
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, b.getSample (c, i) * g);
    }
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        juce::IIRFilter lo, hi;
        lo.setCoefficients (juce::IIRCoefficients::makeLowShelf (sr, 90.0, 0.707, juce::Decibels::decibelsToGain (s.low)));
        hi.setCoefficients (juce::IIRCoefficients::makeHighShelf (sr, juce::jmin (9000.0, sr * 0.4), 0.707,
                                                                  juce::Decibels::decibelsToGain (s.air)));
        if (std::abs (s.low) > 0.01f) lo.processSamples (b.getWritePointer (c), b.getNumSamples());
        if (std::abs (s.air) > 0.01f) hi.processSamples (b.getWritePointer (c), b.getNumSamples());
    }
}

inline std::vector<int> findOnsets (const std::vector<float>& x, double sr, float sens)
{
    constexpr int order = 10, size = 1 << order, hop = 128;
    juce::dsp::FFT fft (order);
    const int n = (int) x.size(), frames = n / hop + 1;
    std::array<std::vector<float>, 3> band; // graves, medios y agudos por separado
    for (auto& v : band) v.assign ((size_t) frames, 0.0f);
    std::vector<float> flux ((size_t) frames, 0.0f), prev (size / 2, 0.0f), data (size * 2);

    for (int f = 0; f < frames; ++f) // cada ventana termina en f * hop + hop
    {
        std::fill (data.begin(), data.end(), 0.0f);
        for (int i = 0; i < size; ++i)
        {
            const int p = f * hop + hop - size + i;
            if (p >= 0 && p < n)
                data[(size_t) i] = x[(size_t) p] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / size));
        }
        fft.performFrequencyOnlyForwardTransform (data.data());
        for (int k = 0; k < size / 2; ++k)
        {
            const float v = std::log1p (20.0f * data[(size_t) k]);
            const double hz = k * sr / size;
            band[hz < 200 ? 0 : (hz < 4000 ? 1 : 2)][(size_t) f] += juce::jmax (0.0f, v - prev[(size_t) k]);
            prev[(size_t) k] = v;
        }
    }

    for (auto& v : band) // cada banda pesa igual, así el bombo no queda tapado por los platillos
    {
        const float m = juce::jmax (1.0f, *std::max_element (v.begin(), v.end()));
        for (int f = 0; f < frames; ++f) flux[(size_t) f] = juce::jmax (flux[(size_t) f], v[(size_t) f] / m);
    }

    const float top = flux.empty() ? 0.0f : *std::max_element (flux.begin(), flux.end());
    float peak = 0;
    for (float v : x) peak = juce::jmax (peak, std::abs (v));
    std::vector<int> onsets;
    if (top <= 0 || peak < 1.0e-4f) return onsets;

    const int around = juce::jmax (1, (int) (0.1 * sr / hop)), gap = (int) (0.07 * sr);
    const int step = juce::jmax (1, (int) (sr * 0.001));
    for (int f = 0; f < frames; ++f)
    {
        float mean = 0;
        int count = 0;
        bool isMax = true;
        for (int j = juce::jmax (0, f - around); j <= juce::jmin (frames - 1, f + around); ++j)
        {
            mean += flux[(size_t) j];
            ++count;
            if (std::abs (j - f) <= 4 && flux[(size_t) j] > flux[(size_t) f]) isMax = false;
        }
        mean /= (float) count;
        if (! isMax || flux[(size_t) f] < mean * 1.3f + top * (0.02f + 0.3f * (1.0f - sens))) continue;

        // Afinar: primer tramo de 1 ms que sube claramente sobre lo anterior.
        const int from = juce::jmax (0, f * hop + hop - size / 2), to = juce::jmin (n, f * hop + hop + step);
        auto blockPeak = [&] (int a)
        {
            float m = 0;
            for (int i = juce::jmax (0, a); i < juce::jmin (n, a + step); ++i) m = juce::jmax (m, std::abs (x[(size_t) i]));
            return m;
        };
        float local = 0, before = 0;
        for (int a = from; a < to; a += step) local = juce::jmax (local, blockPeak (a));
        for (int k = 1; k <= 25; ++k) before = juce::jmax (before, blockPeak (from - k * step));
        if (local < peak * 0.03f || local < before * 1.3f) continue; // una cola no es un golpe nuevo
        const float threshold = before + 0.15f * juce::jmax (0.0f, local - before);
        int start = from;
        for (int a = from; a < to; a += step)
            if (blockPeak (a) > threshold) { start = a; break; }
        start = juce::jmax (0, start - step * 2);

        if (onsets.empty() || start - onsets.back() >= gap) onsets.push_back (start);
    }
    return onsets;
}

inline int classify (const std::vector<float>& x, double sr, int start, int length)
{
    constexpr int order = 13, size = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> data (size * 2, 0.0f);
    const int n = juce::jmin (size, length, (int) (sr * 0.12));
    for (int i = 0; i < n; ++i)
        data[(size_t) i] = x[(size_t) (start + i)] * (0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) i / (float) n));
    fft.performFrequencyOnlyForwardTransform (data.data());
    double low = 0, mid = 0, high = 0;
    for (int k = 1; k < size / 2; ++k)
    {
        const double f = k * sr / size, e = (double) data[(size_t) k] * data[(size_t) k];
        (f < 180 ? low : (f < 5000 ? mid : high)) += e;
    }
    const double total = low + mid + high + 1.0e-12;
    if (low / total > 0.55) return kick;
    if (high / total > 0.55) return hat;
    if (high / total > 0.08) return snare;
    return perc;
}

inline std::unique_ptr<Result> process (const Buffer& source, double sr, const Settings& s)
{
    auto r = std::make_unique<Result>();
    r->sampleRate = sr;
    r->original.makeCopyOf (source);
    r->loop.makeCopyOf (source);
    auto& b = r->loop;

    if (s.clean > 0.001f) removeRumble (b, sr); // con Clean en 0 el audio no se toca
    denoise (b, s.clean);
    punchAndTone (b, sr, s);
    b.applyGain (juce::Decibels::decibelsToGain (s.output));

    // Sin saturar: si hay picos, baja todo el nivel en lugar de recortar.
    const float limit = juce::Decibels::decibelsToGain (-0.3f), peak = b.getMagnitude (0, b.getNumSamples());
    if (peak > limit) b.applyGain (limit / peak);

    const int n = b.getNumSamples();
    std::vector<float> mono ((size_t) n, 0.0f);
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < n; ++i) mono[(size_t) i] += b.getSample (c, i) / (float) b.getNumChannels();

    const auto onsets = findOnsets (mono, sr, s.sens);
    for (size_t i = 0; i < onsets.size(); ++i)
    {
        Hit h;
        h.start = onsets[i];
        const int next = i + 1 < onsets.size() ? onsets[i + 1] : n;
        h.length = juce::jmin (next - h.start, (int) (sr * 2.0));
        if (h.length < 64) continue;
        h.type = classify (mono, sr, h.start, h.length);
        h.audio.setSize (b.getNumChannels(), h.length);
        for (int c = 0; c < b.getNumChannels(); ++c) h.audio.copyFrom (c, 0, b, c, h.start, h.length);

        const int in = juce::jmin (h.length, (int) (sr * 0.0005)), out = juce::jmin (h.length, (int) (sr * 0.006));
        h.audio.applyGainRamp (0, in, 0.0f, 1.0f);
        h.audio.applyGainRamp (h.length - out, out, 1.0f, 0.0f);
        const float m = h.audio.getMagnitude (0, h.length);
        if (m > 1.0e-5f) h.audio.applyGain (juce::Decibels::decibelsToGain (-1.0f) / m);
        r->hits.push_back (std::move (h));
    }
    return r;
}

inline bool writeWav (const juce::File& file, const Buffer& b, double sr)
{
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr) return false;
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), sr, (unsigned) b.getNumChannels(), 24, {}, 0));
    if (writer == nullptr) return false;
    stream.release(); // ahora pertenece al writer
    return writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
}
