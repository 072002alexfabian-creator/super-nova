#include "../Source/Plugin.h"
#include "../Source/Editor.h"
#include <cstdio>

static int failures = 0;
static void check (bool ok, const char* what) { if (! ok) { ++failures; std::printf ("FALLO: %s\n", what); } }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000;
    juce::Random random (7);
    juce::AudioBuffer<float> loop (2, (int) sr * 4);
    loop.clear();

    auto add = [&] (double when, int type)
    {
        const int start = (int) (when * sr);
        float last = 0;
        for (int i = 0; i < (int) (sr * 0.35); ++i)
        {
            const double t = i / sr;
            const float noise = random.nextFloat() * 2 - 1;
            float v = 0;
            if (type == 0) v = 0.8f * (float) (std::sin (2 * juce::MathConstants<double>::pi * (55 * t + 2.0 * (1 - std::exp (-t * 40)))) * std::exp (-t * 14));
            if (type == 1) v = (float) (0.35 * std::sin (2 * juce::MathConstants<double>::pi * 190 * t) * std::exp (-t * 25) + 0.4 * noise * std::exp (-t * 22));
            if (type == 2) { v = (noise - last) * 0.2f * (float) std::exp (-t * 60); last = noise; }
            for (int c = 0; c < 2; ++c) loop.addSample (c, start + i, v);
        }
    };
    const double times[] = { 0.5, 1.0, 1.5, 2.0, 2.5, 3.0 };
    const int types[] = { 0, 2, 1, 2, 0, 1 };
    for (int i = 0; i < 6; ++i) add (times[i], types[i]);
    for (int c = 0; c < 2; ++c) // ruido de fondo a limpiar
        for (int i = 0; i < loop.getNumSamples(); ++i) loop.addSample (c, i, (random.nextFloat() * 2 - 1) * 0.006f);

    engine::Settings s;
    auto r = engine::process (loop, sr, s);
    std::printf ("golpes=%d\n", (int) r->hits.size());
    for (auto& h : r->hits) std::printf ("  %.3f s %s\n", h.start / sr, engine::typeName (h.type));
    check (r->hits.size() == 6, "numero de golpes");
    for (size_t i = 0; i < r->hits.size() && i < 6; ++i)
    {
        check (std::abs (r->hits[i].start / sr - times[i]) < 0.012, "tiempo del golpe");
        check (r->hits[i].type == types[i], "tipo de golpe");
    }
    const float before = loop.getRMSLevel (0, 0, (int) (sr * 0.4)), after = r->loop.getRMSLevel (0, 2000, (int) (sr * 0.4));
    std::printf ("ruido: %.1f dB -> %.1f dB\n", juce::Decibels::gainToDecibels (before), juce::Decibels::gainToDecibels (after));
    check (after < before * 0.35f, "reduccion de ruido");
    check (r->loop.getMagnitude (0, r->loop.getNumSamples()) <= 0.967f, "sin saturar");

    // Sin procesos la señal se conserva casi intacta.
    engine::Settings off; off.clean = 0; off.punch = 0;
    auto plain = engine::process (loop, sr, off);
    float error = 0;
    for (int i = 10000; i < loop.getNumSamples() - 10000; ++i)
        error = juce::jmax (error, std::abs (plain->loop.getSample (0, i) - loop.getSample (0, i)));
    std::printf ("error sin procesos=%.4f\n", error);
    check (error < 0.0001f, "audio intacto sin procesos");

    juce::AudioBuffer<float> silence (1, 48000);
    silence.clear();
    check (engine::process (silence, sr, s)->hits.empty(), "silencio");

    // Flujo completo del plugin.
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile ("prueba");
    dir.createDirectory();
    const auto wav = dir.getChildFile ("loop de prueba.wav");
    check (engine::writeWav (wav, loop, sr), "escribir wav");

    DrumsProcessor p;
    p.prepareToPlay (44100, 512);
    p.load (wav);
    for (int i = 0; i < 600 && p.isBusy(); ++i) juce::Thread::sleep (20);
    check (! p.isBusy(), "termina de clonar");

    const auto exported = p.exportLoop(), hit = p.exportHit (0);
    check (exported.existsAsFile() && hit.existsAsFile(), "exportar");
    juce::AudioBuffer<float> out (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 10);
    float heard = 0;
    for (int i = 0; i < 20; ++i) { p.processBlock (out, midi); midi.clear(); heard = juce::jmax (heard, out.getMagnitude (0, 512)); }
    check (heard > 0.1f, "MIDI suena");

    juce::MemoryBlock m;
    p.getStateInformation (m);
    DrumsProcessor q;
    q.setStateInformation (m.getData(), (int) m.getSize());
    check (q.getSourceFile() == wav, "estado");
    for (int i = 0; i < 600 && q.isBusy(); ++i) juce::Thread::sleep (20);

    if (argc > 1)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        const auto f = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }
    exported.deleteFile();
    hit.deleteFile();
    std::printf ("%d fallos\n", failures);
    return failures == 0 ? 0 : 1;
}
