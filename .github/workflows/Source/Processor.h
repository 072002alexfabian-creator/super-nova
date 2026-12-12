#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "Dsp.h"

struct ScopePoint { float preMin, preMax, postMin, postMax; };

class ClipperProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    ClipperProcessor();
    ~ClipperProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorValueTreeState apvts;

    // Medidores (lineales). La interfaz los lee y reinicia.
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, truePeak { 0 }, maxClipDb { 0 };

    juce::AbstractFifo scopeFifo { 2048 };
    std::array<ScopePoint, 2048> scopeData {};
    std::atomic<float> scopeSpeed { 1.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void process (juce::AudioBuffer<float>&, bool forceBypass);
    void processChunk (juce::AudioBuffer<float>&, int start, int num, bool forceBypass);
    void handleAsyncUpdate() override { setLatencySamples (pendingLatency.load()); }
    int wantedStage() const;
    void pushScope (float pre, float post);

    float clipDb() const { return param (param ("cliplink") > 0.5f ? "ceiling" : "clip"); }
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    // Índice = log2 del factor de sobremuestreo (0 = 1x).
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 5> oversamplers;
    std::unique_ptr<juce::dsp::Oversampling<float>> meterOs;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 8192 }, drivenDelay { 8192 };
    juce::AudioBuffer<float> dry, driven, work;
    std::vector<float> ceilingRamp, clipRamp, softRamp;
    dsp_core::DrumShaper drums;
    juce::SmoothedValue<float> drive, clipLevel, ceiling, outGain, softness, bypassMix;

    int maxBlock = 512, numCh = 2, stage = -1; // stage -1 = latencia cero
    bool prepared = false;
    std::array<float, 2> previous {};
    std::atomic<int> pendingLatency { 0 };
    ScopePoint current { 0, 0, 0, 0 };
    int scopeCount = 0;
};
