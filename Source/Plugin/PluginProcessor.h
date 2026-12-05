#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "FactoryPresets.h"
#include "Parameters.h"
#include "AnalysisTap.h"

class XAudioProcessor final : public juce::AudioProcessor,
                              private juce::AudioProcessorValueTreeState::Listener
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
    // 0.5.0: conservative note-off -> retirement bound of the patches played since prepare (xe::Engine::tailSeconds),
    // kept as a non-decreasing atomic snapshot so a host that caches it, or voices of an earlier patch, are covered.
    double getTailLengthSeconds() const override { return tailS.load (std::memory_order_relaxed); }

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
    bool saveUserPreset (const juce::String& name, bool overwrite = true);
    static juce::File userPresetDirectory();
    static void setUserPresetDirectoryForTest (const juce::File& dir);   // tests only: an isolated library folder
    static bool userPresetExists (const juce::String& name);
    // 0.5.2 (E9): delete a user preset file. Refuses anything that is not a regular *.xpreset file directly inside the
    // user preset folder (no symlinks, no traversal). Moves it to the system trash where there is one. If it is the loaded
    // preset, the sound stays as it is (an unsaved snapshot, kept in the project) and its name gets a trailing " *".
    juce::Result deleteUserPreset (const juce::File&);
    juce::File currentUserPresetFile() const { return currentUserFile; }   // empty unless a user preset file is loaded
    static std::atomic<int>& userLibraryEpoch() { static std::atomic<int> e { 0 }; return e; }   // bumps on save / delete (all editors)
    juce::String currentPresetName() const { return state.state.getProperty ("presetName", "INIT").toString(); }
    int currentFactoryIndex() const noexcept { return currentProgram; }   // -1 when a user preset is loaded
    std::array<xe::MacroMap, 3> macroMaps();
    float macroDefault (int macro) const;                                 // preset's own macro position, in %
    std::atomic<int> presetEpoch { 0 };                                   // bumps on every preset change

    // The power switch on the top cover (0.3.1). Off: silence, incoming notes ignored, every lamp and display dark.
    // Saved with the project (getStateInformation), not a host parameter, and not part of presets.
    bool isPowered() const noexcept { return powered.load (std::memory_order_relaxed); }
    // 0.5.2 (E6): true while a 0.5.1 project's Release lane (vt_release, 10..3000 ms) drives the sound
    bool releaseIsLegacy() const noexcept { return reader.legacyRelease.load (std::memory_order_relaxed); }
    void adoptModernRelease();   // explicit opt-in: copies the legacy value into the 12 s Release (one undoable host gesture)
    void setPowered (bool on) noexcept { powered.store (on, std::memory_order_relaxed); }

private:
    void applyPreset (int index);
    void applyStateTree (juce::ValueTree tree, bool fromPresetFile = false);
    void parameterChanged (const juce::String& id, float) override;
    std::atomic<int> suppressTakeover { 0 };
    void publishMacros (const std::array<xe::MacroMap, 3>&);
    void handleMidi (const juce::MidiMessage&);
    std::atomic<float>* octaveParam = nullptr;
    std::array<int, 128> soundingFor = [] { std::array<int, 128> a {}; a.fill (-1); return a; }();

    xe::Engine engine;
    xp::ParamReader reader;
    xe::Patch patch;
    std::vector<xe::FactoryPreset> presets;
    int currentProgram = 0;
    juce::File currentUserFile;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);   // guards deferred callbacks

    // macro mapping hand-off (message thread -> audio thread). The audio thread only try-locks,
    // so it never blocks; if the writer holds the lock it keeps last block's mapping.
    juce::SpinLock macroLock;
    std::array<xe::MacroMap, 3> pendingMacros {}, audioMacros {};
    std::atomic<bool> macrosDirty { true };
    std::atomic<bool> powered { true };
    std::atomic<double> tailS { 10.0 };
    bool wasPowered = true;   // audio thread only

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XAudioProcessor)
};
