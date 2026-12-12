#include "../Source/Processor.h"
#include "../Source/Editor.h"
#include <cstdio>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    if (! ok) { ++failures; std::printf ("FALLO: %s\n", what.toRawUTF8()); }
}

static void set (ClipperProcessor& p, const char* id, float v)
{
    auto* x = p.apvts.getParameter (id);
    x->setValueNotifyingHost (x->convertTo0to1 (v));
}

// Procesa 'in' en bloques de tamaño irregular.
static juce::AudioBuffer<float> run (ClipperProcessor& p, const juce::AudioBuffer<float>& in)
{
    juce::AudioBuffer<float> out (in);
    juce::MidiBuffer midi;
    const int sizes[] = { 64, 512, 1, 1500, 333 };
    for (int pos = 0, k = 0; pos < out.getNumSamples(); ++k)
    {
        const int n = juce::jmin (sizes[k % 5], out.getNumSamples() - pos);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), pos, n);
        p.processBlock (view, midi);
        pos += n;
    }
    return out;
}

static juce::AudioBuffer<float> sine (int ch, double sr, float amp, double hz)
{
    juce::AudioBuffer<float> b (ch, 16384);
    for (int c = 0; c < ch; ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (c, i, amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr));
    return b;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    int cases = 0;

    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int ch : { 1, 2 })
            for (int mode = 0; mode < 3; ++mode)
                for (int os = 0; os < 7; ++os)
                {
                    ClipperProcessor p;
                    const auto set_ = ch == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
                    juce::AudioProcessor::BusesLayout layout;
                    layout.inputBuses.add (set_);
                    layout.outputBuses.add (set_);
                    check (p.setBusesLayout (layout), "layout");
                    set (p, "mode", (float) mode); set (p, "os", (float) os);
                    set (p, "drive", 18); set (p, "ceiling", -3);
                    set (p, "drums", 1); set (p, "transient", 12); set (p, "sustain", 6);
                    p.setRateAndBufferSizeDetails (sr, 512);
                    p.prepareToPlay (sr, 512);
                    const auto out = run (p, sine (ch, sr, 1.0f, 997.0));
                    const float limit = juce::Decibels::decibelsToGain (-3.0f) + 1.0e-5f;
                    const float peak = out.getMagnitude (0, out.getNumSamples());
                    check (std::isfinite (peak) && peak <= limit && peak > limit * 0.9f,
                           "techo sr=" + juce::String (sr) + " modo=" + juce::String (mode) + " os=" + juce::String (os));
                    ++cases;
                }

    // Señal baja: con modo Hard debe salir intacta, solo retrasada.
    for (int os = 0; os < 7; ++os)
    {
        ClipperProcessor p;
        set (p, "os", (float) os); set (p, "mode", 0);
        p.setRateAndBufferSizeDetails (48000, 512);
        p.prepareToPlay (48000, 512);
        const auto in = sine (2, 48000, 0.25f, 1000.0);
        const auto out = run (p, in);
        const int lat = p.getLatencySamples();
        float err = 0;
        for (int i = 2000; i < in.getNumSamples(); ++i)
            err = juce::jmax (err, std::abs (out.getSample (0, i) - in.getSample (0, i - lat)));
        std::printf ("os=%d latencia=%d error=%.6f\n", os, lat, err);
        check (err < 0.002f, "transparencia/latencia");
        if (os == 0) check (lat == 0 && err < 1.0e-6f, "latencia cero transparente");

        set (p, "bypass", 1); set (p, "drive", 24);
        p.prepareToPlay (48000, 512);
        const auto byp = run (p, in);
        float e2 = 0;
        for (int i = lat; i < in.getNumSamples(); ++i)
            e2 = juce::jmax (e2, std::abs (byp.getSample (1, i) - in.getSample (1, i - lat)));
        check (e2 < 1.0e-6f, "bypass exacto");
    }

    {
        ClipperProcessor a, b;
        set (a, "drive", 7.5f); set (a, "mode", 2); set (a, "delta", 1);
        juce::MemoryBlock m;
        a.getStateInformation (m);
        b.setStateInformation (m.getData(), (int) m.getSize());
        for (auto* id : { "drive", "mode", "delta" })
            check (std::abs (a.apvts.getRawParameterValue (id)->load() - b.apvts.getRawParameterValue (id)->load()) < 0.001f, "estado");
    }

    {
        ClipperProcessor a, b;
        a.apvts.state.setProperty ("theme", 4, nullptr);
        juce::MemoryBlock m;
        a.getStateInformation (m);
        b.setStateInformation (m.getData(), (int) m.getSize());
        check ((int) b.apvts.state.getProperty ("theme", 0) == 4, "tema guardado");
    }

    // Sin enlace: Clip recorta por debajo del Ceiling.
    {
        ClipperProcessor p;
        set (p, "cliplink", 0); set (p, "clip", -12); set (p, "ceiling", 0); set (p, "drive", 12); set (p, "os", 2);
        p.setRateAndBufferSizeDetails (48000, 512);
        p.prepareToPlay (48000, 512);
        const auto out = run (p, sine (2, 48000, 1.0f, 500.0));
        const float peak = out.getMagnitude (0, out.getNumSamples());
        check (std::abs (peak - juce::Decibels::decibelsToGain (-12.0f)) < 0.001f, "clip sin enlace");
    }

    // Aliasing: energía que no cae en armónicos de un seno de ~5 kHz recortado.
    for (int mode = 0; mode < 3; ++mode)
    {
        double result[3];
        const int choices[] = { 2, 0, 4 }; // sin antialiasing, latencia cero, 4x
        for (int k = 0; k < 3; ++k)
        {
            ClipperProcessor p;
            set (p, "os", (float) choices[k]); set (p, "mode", (float) mode); set (p, "drive", 12);
            set (p, "strict", 0);
            p.setRateAndBufferSizeDetails (48000, 512);
            p.prepareToPlay (48000, 512);
            constexpr int n = 16384, bin = 1707;
            juce::AudioBuffer<float> in (2, n * 2);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n * 2; ++i)
                    in.setSample (c, i, (float) std::sin (2.0 * juce::MathConstants<double>::pi * bin * i / n));
            const auto out = run (p, in);
            std::vector<float> data (n * 2, 0.0f);
            std::copy (out.getReadPointer (0) + n, out.getReadPointer (0) + n * 2, data.begin());
            juce::dsp::FFT fft (14);
            fft.performFrequencyOnlyForwardTransform (data.data());
            double alias = 0, total = 0;
            for (int i = 1; i < n / 2; ++i)
            {
                const double e = (double) data[(size_t) i] * data[(size_t) i];
                total += e;
                if (i % bin != 0) alias += e;
            }
            result[k] = 10.0 * std::log10 (alias / total + 1.0e-20);
        }
        std::printf ("aliasing modo=%d  sin=%.1f dB  cero=%.1f dB  4x=%.1f dB\n", mode, result[0], result[1], result[2]);
        check (result[1] < result[0] - 3.0, "antialiasing sin latencia");
    }

    if (argc > 1) // captura de la interfaz
    {
        ClipperProcessor p;
        set (p, "drive", 8);
        if (argc > 3) set (p, "drums", 1);
        p.apvts.state.setProperty ("theme", argc > 2 ? juce::String (argv[2]).getIntValue() : 0, nullptr);
        p.setRateAndBufferSizeDetails (48000, 512);
        p.prepareToPlay (48000, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto in = sine (2, 48000, 1.0f, 90.0);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < in.getNumSamples(); ++i)
                in.applyGain (c, i, 1, (float) std::exp (-(i % 8000) / 1800.0));
        run (p, in);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    std::printf ("%d combinaciones de techo, %d fallos\n", cases, failures);
    return failures == 0 ? 0 : 1;
}
