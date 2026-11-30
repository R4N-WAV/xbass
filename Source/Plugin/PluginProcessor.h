#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "FactoryPresets.h"
#include "Parameters.h"

class XAudioProcessor final : public juce::AudioProcessor
{
public:
    XAudioProcessor();
    ~XAudioProcessor() override { alive->store (false); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "X"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    // Factory programs are exposed so hosts (e.g. FL Studio's preset menu) can list them before the
    // custom browser exists. Loading happens on the message thread (see setCurrentProgram).
    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;

    // lock-free meters for a future editor
    std::atomic<float> meterPeakL { 0 }, meterPeakR { 0 };
    std::atomic<int> activeVoices { 0 }, currentNote { -1 };

private:
    void applyPreset (int index);
    void publishMacros (const std::array<xe::MacroMap, 3>&);
    void handleMidi (const juce::MidiMessage&);

    xe::Engine engine;
    xp::ParamReader reader;
    xe::Patch patch;
    std::vector<xe::FactoryPreset> presets;
    int currentProgram = 0;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);   // guards deferred callbacks

    // macro mapping hand-off (message thread -> audio thread). The audio thread only try-locks,
    // so it never blocks; if the writer holds the lock it keeps last block's mapping.
    juce::SpinLock macroLock;
    std::array<xe::MacroMap, 3> pendingMacros {}, audioMacros {};
    std::atomic<bool> macrosDirty { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XAudioProcessor)
};
