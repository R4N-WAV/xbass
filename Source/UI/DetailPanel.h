// Detail page for one section: a smoked-glass display in a steel frame over the centre of the unit, amber legends. Controls are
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
    int contentHeight() const { return contentBottom + 28; }   // valid after resized()

    // key captions and page titles of the five chassis keys
    static juce::StringArray sectionNames() { return { "STRING", "EXCITE", "PICKUP", "VOICE", "DRIVE" }; }

private:
    struct Group { juce::String title; std::vector<juce::Component*> items; std::vector<int> units; juce::Rectangle<int> area; };
    const Assets& assets;
    juce::AudioProcessorValueTreeState& state;
    int section;
    std::vector<Group> groups;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::Rectangle<int> closeR;
    int contentBottom = 0;
    void add (Group&, const char* paramId, const char* shortLabel);
};
} // namespace ui
