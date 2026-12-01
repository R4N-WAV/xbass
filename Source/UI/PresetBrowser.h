// Left preset browser: search, category chips, names-only list, trefoil favourites, prev/next, save.
// UI-only state (favourites, filter, search) lives in a per-user settings file, never in the DSP state.
#pragma once
#include "Widgets.h"

class XAudioProcessor;

namespace ui
{
class UiSettings
{
public:
    UiSettings();
    bool isFavourite (const juce::String& name) const;
    void setFavourite (const juce::String& name, bool on);
private:
    std::unique_ptr<juce::PropertiesFile> file;
};

class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    PresetBrowser (const Assets&, XAudioProcessor&);
    void refresh();          // rebuild entries (factory + user) and re-filter
    void syncSelection();    // follow the processor's current preset
    void step (int delta);   // prev / next within the filtered list
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onLogoClick;

private:
    struct Entry { juce::String name, category; int factory = -1; juce::File file; };
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override { load (row); }
    void selectedRowsChanged (int) override {}
    void applyFilter();
    void load (int row);
    void savePrompt();
    juce::Rectangle<int> local (juce::Rectangle<int> designRect) const { return designRect - L::browser.getPosition(); }

    const Assets& assets;
    XAudioProcessor& proc;
    juce::SharedResourcePointer<UiSettings> settings;
    std::vector<Entry> all, shown;
    juce::String category = "ALL";
    juce::TextEditor search;
    juce::ListBox list;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> chipRects;
    juce::Rectangle<int> prevR, nextR, saveR;
    std::unique_ptr<juce::AlertWindow> saveDialog;
};
} // namespace ui
