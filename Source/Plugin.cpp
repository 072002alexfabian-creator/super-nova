#include "Plugin.h"
#include "Editor.h"

juce::AudioProcessorValueTreeState::ParameterLayout DrumsProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    auto f = [&p] (const char* id, const char* name, float lo, float hi, float def, const char* unit)
    {
        p.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
               juce::NormalisableRange<float> (lo, hi, 0.1f), def, juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    f ("clean", "Clean", 0, 100, 50, "%");
    f ("punch", "Punch", 0, 100, 25, "%");
    f ("low", "Low", -6, 6, 0, "dB");
    f ("air", "Air", -6, 6, 0, "dB");
    f ("sens", "Sensitivity", 0, 100, 50, "%");
    f ("output", "Output", -12, 12, 0, "dB");
    return p;
}

DrumsProcessor::DrumsProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("BAGGI DRUMS"),
      apvts (*this, nullptr, "STATE", createLayout())
{
    startThread();
}

DrumsProcessor::~DrumsProcessor() { stopThread (20000); }

engine::Settings DrumsProcessor::settings() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    return { v ("clean") * 0.01f, v ("punch") * 0.01f, v ("low"), v ("air"), v ("sens") * 0.01f, v ("output") };
}

void DrumsProcessor::setStatus (const juce::String& s) { const juce::ScopedLock sl (jobLock); status = s; ++version; }
juce::String DrumsProcessor::getStatus() const    { const juce::ScopedLock sl (jobLock); return status; }
juce::File DrumsProcessor::getSourceFile() const  { const juce::ScopedLock sl (jobLock); return file; }

void DrumsProcessor::load (const juce::File& f)
{
    { const juce::ScopedLock sl (jobLock); pending = f; file = f; jobWaiting = true; }
    busy = true;
    notify();
}

void DrumsProcessor::reprocess()
{
    const auto f = getSourceFile();
    if (f != juce::File()) load (f);
}

void DrumsProcessor::run()
{
    while (! threadShouldExit())
    {
        juce::File job;
        {
            const juce::ScopedLock sl (jobLock);
            if (jobWaiting) { job = pending; jobWaiting = false; }
        }
        if (job == juce::File()) { wait (200); continue; }

        setStatus ("CLONANDO...");
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (job));

        if (reader == nullptr || reader->lengthInSamples < 64 || reader->sampleRate <= 0)
            setStatus ("No se pudo leer ese audio");
        else
        {
            const auto maxLength = (juce::int64) (reader->sampleRate * 60.0);
            const int length = (int) juce::jmin (reader->lengthInSamples, maxLength);
            juce::AudioBuffer<float> audio (juce::jmin (2, (int) reader->numChannels), length);
            reader->read (&audio, 0, length, 0, true, true);
            auto fresh = engine::process (audio, reader->sampleRate, settings());
            const auto count = (int) fresh->hits.size();
            {
                const juce::ScopedLock sl (resultLock);
                std::swap (result, fresh);
            }
            setStatus (juce::String (count) + " golpes"
                       + (reader->lengthInSamples > maxLength ? " (solo los primeros 60 s)" : ""));
        }

        const juce::ScopedLock sl (jobLock);
        busy = jobWaiting;
    }
}

void DrumsProcessor::startVoice (int source, float gain)
{
    size_t slot = 0;
    double oldest = -1;
    for (size_t i = 0; i < voices.size(); ++i)
    {
        if (voices[i].source == -3) { slot = i; break; }
        if (voices[i].position > oldest) { oldest = voices[i].position; slot = i; }
    }
    voices[slot] = { source, 0.0, gain };
}

void DrumsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const juce::ScopedTryLock sl (resultLock);
    if (! sl.isLocked() || result == nullptr) return;

    const int wanted = request.exchange (-4);
    if (wanted == -3) voices = {};
    else if (wanted > -3) { if (wanted < 0) voices = {}; startVoice (wanted, 1.0f); }

    auto render = [&] (int from, int to)
    {
        for (auto& v : voices)
        {
            if (v.source == -3) continue;
            if (v.source >= (int) result->hits.size()) { v.source = -3; continue; }
            const auto& src = v.source == -1 ? result->loop
                            : v.source == -2 ? result->original : result->hits[(size_t) v.source].audio;
            const int length = src.getNumSamples();
            const double step = result->sampleRate / hostRate;

            for (int i = from; i < to; ++i)
            {
                const int p = (int) v.position;
                if (p >= length) { v.source = -3; break; }
                const float t = (float) (v.position - p);
                for (int c = 0; c < buffer.getNumChannels(); ++c)
                {
                    const float* d = src.getReadPointer (juce::jmin (c, src.getNumChannels() - 1));
                    const float a = d[juce::jmax (0, p - 1)], b = d[p];
                    const float cc = d[juce::jmin (length - 1, p + 1)], e = d[juce::jmin (length - 1, p + 2)];
                    // Interpolación cúbica.
                    const float y = b + 0.5f * t * (cc - a + t * (2 * a - 5 * b + 4 * cc - e + t * (3 * (b - cc) + e - a)));
                    buffer.addSample (c, i, y * v.gain);
                }
                v.position += step;
            }
        }
    };

    // MIDI: C1 = kick, D1 = snare, F#1 = hat, D#1 = percusión.
    int done = 0;
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (! msg.isNoteOn()) continue;
        const int note = msg.getNoteNumber();
        const int type = note == 36 ? engine::kick : note == 38 ? engine::snare
                       : note == 42 ? engine::hat : note == 39 ? engine::perc : -1;
        const int at = juce::jlimit (done, buffer.getNumSamples(), m.samplePosition);
        render (done, at);
        done = at;
        for (int i = 0; type >= 0 && i < (int) result->hits.size(); ++i)
            if (result->hits[(size_t) i].type == type) { startVoice (i, msg.getFloatVelocity()); break; }
    }
    render (done, buffer.getNumSamples());
}

// Los WAV quedan en Documentos para que el proyecto del DAW no los pierda.
juce::File DrumsProcessor::exportFolder() const
{
    auto name = juce::File::createLegalFileName (getSourceFile().getFileNameWithoutExtension());
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("BAGGI DRUMS").getChildFile (name.isEmpty() ? "Sin nombre" : name);
}

juce::File DrumsProcessor::exportLoop()
{
    juce::File out;
    withResult ([&] (const engine::Result& r)
    {
        const auto dir = exportFolder();
        dir.createDirectory();
        const auto f = dir.getNonexistentChildFile ("BAGGI loop", ".wav");
        if (engine::writeWav (f, r.loop, r.sampleRate)) out = f;
    });
    return out;
}

juce::File DrumsProcessor::exportHit (int index)
{
    juce::File out;
    withResult ([&] (const engine::Result& r)
    {
        if (index < 0 || index >= (int) r.hits.size()) return;
        const auto dir = exportFolder();
        dir.createDirectory();
        const auto& h = r.hits[(size_t) index];
        const auto f = dir.getNonexistentChildFile (juce::String ("BAGGI ") + engine::typeName (h.type)
                                                    + " " + juce::String (index + 1), ".wav");
        if (engine::writeWav (f, h.audio, r.sampleRate)) out = f;
    });
    return out;
}

void DrumsProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto state = apvts.copyState();
    state.setProperty ("file", getSourceFile().getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, d);
}

void DrumsProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            const juce::String path = apvts.state.getProperty ("file").toString();
            if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile()) load (juce::File (path));
        }
}

juce::AudioProcessorEditor* DrumsProcessor::createEditor() { return new DrumsEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumsProcessor(); }
