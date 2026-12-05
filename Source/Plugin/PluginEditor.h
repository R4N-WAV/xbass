// X editor. Software-rendered JUCE (no OpenGL): the rendered 3D unit + a native live layer on its faceplate.
// Lifetime rules (IH1 lessons, KNOWN_RISKS R-01): one Timer, stopped first in the destructor; the audio
// thread never touches the editor; analysis flows one way through AnalysisTap atomics.
#pragma once
#include "PluginProcessor.h"
#include "../UI/PresetBrowser.h"
#include "../UI/Visualizers.h"
#include "../UI/DetailPanel.h"

namespace ui { class TuneControl; class ValueEntry; class TubeView; }

class XEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit XEditor (XAudioProcessor&);
    ~XEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override {}

    // test hooks (used by the headless snapshot/soak tool)
    void openSection (int s);
    void tickForTest (double dt) { tick (dt); }
    void setPowerForTest (bool on);
    void openAboutForTest();
    juce::String releaseParamForTest() const;   // parameter the faceplate RELEASE knob is bound to
    ui::TuneControl& tuneForTest();
    ui::ValueEntry& entryForTest();
    ui::PresetBrowser& browserForTest();
    ui::TubeView& tubeForTest();
    void setAdvancedForTest (bool open);
    bool advancedForTest() const;

private:
    class Root;
    void timerCallback() override { tick (1.0 / 30.0); }
    void tick (double dt);

    XAudioProcessor& proc;
    juce::SharedResourcePointer<ui::Assets> assets;
    std::unique_ptr<Root> root;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XEditor)
};
