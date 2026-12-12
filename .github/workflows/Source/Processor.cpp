#include "Processor.h"
#include "Editor.h"

using APF = juce::AudioParameterFloat;

static void raise (std::atomic<float>& a, float v)
{
    auto old = a.load();
    while (v > old && ! a.compare_exchange_weak (old, v)) {}
}

juce::AudioProcessorValueTreeState::ParameterLayout ClipperProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    auto f = [&p] (const char* id, const char* name, float lo, float hi, float def, const char* unit)
    {
        p.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name,
                                      juce::NormalisableRange<float> (lo, hi, 0.01f), def,
                                      juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto b = [&p] (const char* id, const char* name)
    {
        p.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, false));
    };

    f ("drive", "Drive", 0, 24, 0, "dB");
    f ("softness", "Softness", 0, 100, 25, "%");
    f ("ceiling", "Ceiling", -24, 0, -0.1f, "dBFS");
    f ("clip", "Clip", -24, 0, -0.1f, "dBFS");
    f ("sens", "Sensitivity", 0, 100, 65, "%");
    f ("drummix", "Drum Mix", 0, 100, 100, "%");
    f ("output", "Output", -24, 12, 0, "dB");
    f ("link", "Stereo Link", 0, 100, 100, "%");
    f ("transient", "Transient", -12, 12, 0, "dB");
    f ("sustain", "Sustain", -12, 12, 0, "dB");
    f ("attack", "Attack", 1, 100, 10, "ms");
    f ("release", "Release", 10, 500, 120, "ms");
    p.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
           juce::StringArray { "Hard", "Soft", "Round" }, 1));
    p.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "os", 1 }, "Oversampling",
           juce::StringArray { "Zero Latency", "Auto HQ", "Off", "2x", "4x", "8x", "16x" }, 0));
    b ("drums", "Drum Mode");
    p.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "strict", 1 }, "Strict Ceiling", true));
    p.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "cliplink", 1 }, "Link Clip/Ceiling", true));
    b ("match", "Match");
    b ("delta", "Delta");
    b ("bypass", "Bypass");
    return p;
}

ClipperProcessor::ClipperProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool ClipperProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == l.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

int ClipperProcessor::wantedStage() const
{
    const int choice = (int) param ("os");
    if (choice == 0) return -1;
    if (choice > 1) return choice - 2;
    const double sr = getSampleRate();
    if (isNonRealtime()) return sr > 100000.0 ? 1 : 3;
    return sr > 100000.0 ? 0 : (sr > 50000.0 ? 1 : 2);
}

void ClipperProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (1, samplesPerBlock);
    numCh = juce::jmax (1, getTotalNumOutputChannels());
    using OS = juce::dsp::Oversampling<float>;

    for (size_t i = 0; i < oversamplers.size(); ++i)
    {
        oversamplers[i] = std::make_unique<OS> ((size_t) numCh, i, OS::filterHalfBandFIREquiripple, true, true);
        oversamplers[i]->initProcessing ((size_t) maxBlock);
    }
    meterOs = std::make_unique<OS> ((size_t) numCh, 2, OS::filterHalfBandFIREquiripple, true, true);
    meterOs->initProcessing ((size_t) maxBlock);

    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, (juce::uint32) numCh };
    dryDelay.prepare (spec);
    drivenDelay.prepare (spec);
    dry.setSize (numCh, maxBlock);
    driven.setSize (numCh, maxBlock);
    work.setSize (numCh, maxBlock);
    ceilingRamp.assign ((size_t) maxBlock, 1.0f);
    clipRamp.assign ((size_t) maxBlock, 1.0f);
    softRamp.assign ((size_t) maxBlock, 0.0f);
    drums.prepare (sampleRate);

    for (auto* s : { &drive, &clipLevel, &ceiling, &outGain, &softness })
        s->reset (sampleRate, 0.02);
    bypassMix.reset (sampleRate, 0.01);

    drive.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("drive")));
    ceiling.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("ceiling")));
    clipLevel.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (clipDb()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("output")));
    softness.setCurrentAndTargetValue (param ("softness") * 0.01f);
    bypassMix.setCurrentAndTargetValue (param ("bypass"));

    stage = wantedStage();
    pendingLatency = stage < 0 ? 0 : juce::roundToInt (oversamplers[(size_t) stage]->getLatencyInSamples());
    setLatencySamples (pendingLatency);
    prepared = true;
    reset();
}

void ClipperProcessor::reset()
{
    for (auto& o : oversamplers) if (o != nullptr) o->reset();
    if (meterOs != nullptr) meterOs->reset();
    dryDelay.reset();
    drivenDelay.reset();
    drums.reset();
    previous = {};
}

void ClipperProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)         { process (b, false); }
void ClipperProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&) { process (b, true); }

void ClipperProcessor::process (juce::AudioBuffer<float>& buffer, bool forceBypass)
{
    juce::ScopedNoDenormals noDenormals;
    if (! prepared || buffer.getNumChannels() < numCh) return;

    const int wanted = wantedStage();
    if (wanted != stage)
    {
        stage = wanted;
        previous = {};
        if (stage >= 0) oversamplers[(size_t) stage]->reset();
        pendingLatency = stage < 0 ? 0 : juce::roundToInt (oversamplers[(size_t) stage]->getLatencyInSamples());
        triggerAsyncUpdate();
    }

    // Algunos DAW envían bloques mayores que los anunciados.
    for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
        processChunk (buffer, start, juce::jmin (maxBlock, buffer.getNumSamples() - start), forceBypass);
}

void ClipperProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int num, bool forceBypass)
{
    const int mode = (int) param ("mode");
    const bool drumsOn = param ("drums") > 0.5f, match = param ("match") > 0.5f, delta = param ("delta") > 0.5f;
    const bool strict = param ("strict") > 0.5f;
    const float link = param ("link") * 0.01f;
    const float transientDb = param ("transient"), sustainDb = param ("sustain");
    drums.setTimes (param ("attack"), param ("release"));

    drive.setTargetValue (juce::Decibels::decibelsToGain (param ("drive")));
    ceiling.setTargetValue (juce::Decibels::decibelsToGain (param ("ceiling")));
    clipLevel.setTargetValue (juce::Decibels::decibelsToGain (clipDb()));
    const float sens = param ("sens") * 0.01f, drumMix = param ("drummix") * 0.01f;
    outGain.setTargetValue (juce::Decibels::decibelsToGain (param ("output")));
    softness.setTargetValue (param ("softness") * 0.01f);
    bypassMix.setTargetValue (forceBypass || param ("bypass") > 0.5f ? 1.0f : 0.0f);

    const int latency = pendingLatency.load();
    dryDelay.setDelay ((float) latency);
    drivenDelay.setDelay ((float) latency);

    std::array<float, 2048> matchGain;
    for (int i = 0; i < num; ++i)
    {
        float level = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            float x = buffer.getSample (c, start + i);
            if (! std::isfinite (x)) x = 0.0f;
            dry.setSample (c, i, x);
            level = juce::jmax (level, std::abs (x));
        }
        raise (inPeak, level);

        float shaper = drums.gain (level, drumsOn ? transientDb : 0.0f, drumsOn ? sustainDb : 0.0f, sens);
        shaper = 1.0f + drumMix * (shaper - 1.0f);
        const float d = drive.getNextValue();
        matchGain[(size_t) (i % 2048)] = 1.0f / d;
        ceilingRamp[(size_t) i] = ceiling.getNextValue();
        clipRamp[(size_t) i] = clipLevel.getNextValue();
        softRamp[(size_t) i] = softness.getNextValue();

        for (int c = 0; c < numCh; ++c)
            work.setSample (c, i, dry.getSample (c, i) * d * shaper);
    }
    for (int c = 0; c < numCh; ++c)
        driven.copyFrom (c, 0, work, c, 0, num);

    float worstGain = 1.0f;

    if (stage < 0)
    {
        // Latencia cero: ADAA a la frecuencia original.
        for (int i = 0; i < num; ++i)
        {
            const float ceil = clipRamp[(size_t) i], soft = softRamp[(size_t) i];
            float x[2] = {}, y[2] = {}, g[2] = { 1.0f, 1.0f };
            for (int c = 0; c < numCh; ++c)
            {
                x[c] = work.getSample (c, i);
                y[c] = ceil * dsp_core::shapeAdaa (x[c] / ceil, previous[(size_t) c] / ceil, soft, mode);
                previous[(size_t) c] = x[c];
                if (std::abs (x[c]) > 1.0e-9f)
                    g[c] = std::abs (dsp_core::shape (x[c] / ceil, soft, mode) * ceil / x[c]);
            }
            const float linked = numCh > 1 ? juce::jmin (g[0], g[1]) : g[0];
            for (int c = 0; c < numCh; ++c)
            {
                const float extra = 1.0f + link * (linked / juce::jmax (g[c], 1.0e-6f) - 1.0f);
                worstGain = juce::jmin (worstGain, g[c] * extra);
                work.setSample (c, i, y[c] * extra);
            }
        }
    }
    else
    {
        // Máxima calidad: recorte en el dominio sobremuestreado (fase lineal).
        auto block = juce::dsp::AudioBlock<float> (work).getSubBlock (0, (size_t) num);
        auto& os = *oversamplers[(size_t) stage];
        auto up = os.processSamplesUp (block);
        const int factor = 1 << stage;

        for (int i = 0; i < (int) up.getNumSamples(); ++i)
        {
            const float ceil = clipRamp[(size_t) (i / factor)], soft = softRamp[(size_t) (i / factor)];
            float g[2] = { 1.0f, 1.0f };
            for (int c = 0; c < numCh; ++c)
            {
                const float x = up.getSample (c, i);
                if (std::abs (x) > 1.0e-9f)
                    g[c] = std::abs (dsp_core::shape (x / ceil, soft, mode) * ceil / x);
            }
            const float linked = numCh > 1 ? juce::jmin (g[0], g[1]) : g[0];
            for (int c = 0; c < numCh; ++c)
            {
                const float applied = g[c] + link * (linked - g[c]);
                worstGain = juce::jmin (worstGain, applied);
                up.setSample (c, i, up.getSample (c, i) * applied);
            }
        }
        os.processSamplesDown (block);
    }
    raise (maxClipDb, -juce::Decibels::gainToDecibels (worstGain));

    for (int i = 0; i < num; ++i)
    {
        const float ceil = ceilingRamp[(size_t) i], out = outGain.getNextValue();
        const float byp = bypassMix.getNextValue();
        float pre = 0.0f, post = 0.0f;

        for (int c = 0; c < numCh; ++c)
        {
            dryDelay.pushSample (c, dry.getSample (c, i));
            drivenDelay.pushSample (c, driven.getSample (c, i));
            const float cleanDry = dryDelay.popSample (c);
            const float aligned = drivenDelay.popSample (c);

            // Red de seguridad: el filtro de bajada puede sobrepasar el techo.
            const float clipped = strict ? juce::jlimit (-ceil, ceil, work.getSample (c, i)) : work.getSample (c, i);
            float y = delta ? aligned - clipped : clipped;
            y *= out * (match ? matchGain[(size_t) (i % 2048)] : 1.0f);
            y += byp * (cleanDry - y);

            buffer.setSample (c, start + i, y);
            work.setSample (c, i, y);
            if (std::abs (aligned) > std::abs (pre)) pre = aligned;
            if (std::abs (y) > std::abs (post)) post = y;
            raise (outPeak, std::abs (y));
        }
        pushScope (pre, post);
    }

    // Estimación de pico real (4x) sobre la salida.
    auto tp = meterOs->processSamplesUp (juce::dsp::AudioBlock<float> (work).getSubBlock (0, (size_t) num));
    for (int c = 0; c < numCh; ++c)
    {
        const auto r = juce::FloatVectorOperations::findMinAndMax (tp.getChannelPointer ((size_t) c), (int) tp.getNumSamples());
        raise (truePeak, juce::jmax (-r.getStart(), r.getEnd()));
    }
}

void ClipperProcessor::pushScope (float pre, float post)
{
    current.preMin  = juce::jmin (current.preMin, pre);
    current.preMax  = juce::jmax (current.preMax, pre);
    current.postMin = juce::jmin (current.postMin, post);
    current.postMax = juce::jmax (current.postMax, post);

    const int perPoint = juce::jmax (1, (int) (getSampleRate() * 0.0007 / scopeSpeed.load()));
    if (++scopeCount < perPoint) return;

    const auto w = scopeFifo.write (1);
    if (w.blockSize1 > 0) scopeData[(size_t) w.startIndex1] = current;
    current = { 0, 0, 0, 0 };
    scopeCount = 0;
}

juce::AudioProcessorEditor* ClipperProcessor::createEditor() { return new ClipperEditor (*this); }

void ClipperProcessor::getStateInformation (juce::MemoryBlock& d)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d);
}

void ClipperProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClipperProcessor(); }
