// Detail page for one section, drawn as a classified file sheet over the porthole. Controls are
// generated from the parameter specs (Source/Plugin/Parameters.cpp), so every host parameter has a home.
#pragma once
#include "Widgets.h"

namespace ui
{
class DetailPanel final : public juce::Component
{
public:
    DetailPanel (const Assets&, juce::AudioProcessorValueTreeState&, int section);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
    void mouseDown (const juce::MouseEvent&) override;

    // key captions and page titles follow the engine (the chassis keys are the same five physical keys)
    static juce::StringArray sectionNames (bool scme = false)
    {
        return scme ? juce::StringArray { "SOURCE", "STATE", "SHAPE", "MOVE", "DRIVE" }
                    : juce::StringArray { "SOURCE", "SUB", "SHAPE", "MOVE", "DRIVE" };
    }
    bool isScmePage() const noexcept { return scme; }

private:
    struct Group { juce::String title; std::vector<juce::Component*> items; std::vector<int> units; juce::Rectangle<int> area; };
    const Assets& assets;
    juce::AudioProcessorValueTreeState& state;
    int section;
    bool scme = false;
    std::vector<Group> groups;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::Rectangle<int> closeR;
    void add (Group&, const char* paramId, const char* shortLabel);
};
} // namespace ui
