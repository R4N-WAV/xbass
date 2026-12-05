// Detail page for one section: a smoked-glass display in a steel frame over the centre of the unit, amber legends. Controls are
// generated from the parameter specs (Source/Plugin/Parameters.cpp), so every host parameter has a home.
#pragma once
#include "Widgets.h"

namespace ui
{
class DetailPanel final : public juce::Component, private juce::AudioProcessorValueTreeState::Listener
{
public:
    DetailPanel (const Assets&, juce::AudioProcessorValueTreeState&, int section, const char* releaseId = "vt_rel12");
    ~DetailPanel() override;
    std::function<void()> onSourceChanged;   // engine or source switched while open: the owner rebuilds the page (message thread)
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
    void mouseDown (const juce::MouseEvent&) override;
    int contentHeight() const { return contentBottom + 28; }   // valid after resized()

    // key captions of the five chassis keys (printed in the artwork). Since 0.4.0 a page shows the controls of the selected
    // engine / source; its title names them (e.g. "808 / PITCH" under the EXCITE key).
    static juce::StringArray sectionNames() { return { "STRING", "EXCITE", "PICKUP", "VOICE", "DRIVE" }; }
    juce::String title() const { return pageTitle; }

private:
    struct Group { juce::String title; std::vector<juce::Component*> items; std::vector<int> units; juce::Rectangle<int> area; int sheet = 0; };
    const Assets& assets;
    juce::AudioProcessorValueTreeState& state;
    int section;
    std::vector<Group> groups;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::Rectangle<int> closeR, moreR;
    int contentBottom = 0, sheet = 0, sheets = 1, maxHeight = 0;   // 0.5.1: groups beyond the glass flow onto further sheets (MORE key)
    void add (Group&, const char* paramId, const char* shortLabel);
    void parameterChanged (const juce::String&, float) override;
    juce::String pageTitle, sourceName;
    juce::Component::SafePointer<DetailPanel> self { this };
};
} // namespace ui
