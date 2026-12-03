#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "FactoryPresets.h"
#include "Parameters.h"
#include "AnalysisTap.h"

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
    double getTailLengthSeconds() const override { return 3.0; }   // longest release (string mute T60)

    // Factory programs are exposed so hosts (e.g. FL Studio's preset menu) can list them before the
    // custom browser exists. Loading happens on the message thread (see setCurrentProgram).
    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return juce::jmax (0, currentProgram); }   // hosts expect a valid index; -1 = user preset
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;

    AnalysisTap tap;   // audio -> editor, lock-free

    // ---- preset API for the editor (message thread only)
    const std::vector<xe::FactoryPreset>& factoryPresets() const noexcept { return presets; }
    void loadFactoryPreset (int index) { applyPreset (index); }
    bool loadUserPreset (const juce::File&);
    bool saveUserPreset (const juce::String& name);
    static juce::File userPresetDirectory();
    juce::String currentPresetName() const { return state.state.getProperty ("presetName", "INIT").toString(); }
    int currentFactoryIndex() const noexcept { return currentProgram; }   // -1 when a user preset is loaded
    std::array<xe::MacroMap, 3> macroMaps();
    float macroDefault (int macro) const;                                 // preset's own macro position, in %
    std::atomic<int> presetEpoch { 0 };                                   // bumps on every preset change

private:
    void applyPreset (int index);
    void applyStateTree (juce::ValueTree tree);
    void publishMacros (const std::array<xe::MacroMap, 3>&);
    void handleMidi (const juce::MidiMessage&);
    std::atomic<float>* octaveParam = nullptr;
    std::array<int, 128> soundingFor = [] { std::array<int, 128> a {}; a.fill (-1); return a; }();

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
