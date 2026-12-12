#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

class DrumsProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    DrumsProcessor();
    ~DrumsProcessor() override;

    void prepareToPlay (double sr, int) override { hostRate = sr; voices = {}; }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto o = l.getMainOutputChannelSet();
        return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Interfaz (hilo de mensajes).
    void load (const juce::File&);
    void reprocess();
    bool isBusy() const { return busy.load(); }
    int getVersion() const { return version.load(); }
    juce::String getStatus() const;
    juce::File getSourceFile() const;
    juce::File exportLoop();
    juce::File exportHit (int index);
    juce::File exportFolder() const;
    void playLoop (bool original)  { request = original ? -2 : -1; }
    void playHit (int index)       { request = index; }
    void stop()                    { request = -3; }

    template <typename Fn> void withResult (Fn&& fn) const
    {
        const juce::ScopedLock sl (resultLock);
        if (result != nullptr) fn (*result);
    }

    juce::AudioProcessorValueTreeState apvts;

private:
    struct Voice { int source = -3; double position = 0; float gain = 1; };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void run() override;
    engine::Settings settings() const;
    void setStatus (const juce::String&);
    void startVoice (int source, float gain);

    juce::CriticalSection resultLock, jobLock;
    std::unique_ptr<engine::Result> result;
    juce::File file, pending;
    juce::String status;
    bool jobWaiting = false;
    std::atomic<bool> busy { false };
    std::atomic<int> version { 0 }, request { -4 };
    std::array<Voice, 8> voices {};
    double hostRate = 44100;
};
