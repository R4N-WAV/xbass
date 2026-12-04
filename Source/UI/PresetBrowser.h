// Left preset column of the unit: search window, nine category chips, the amber list behind smoked glass, PREV / NEXT /
// SAVE keys. Lives on the faceplate (panel px); its bounds are the column below the badge plate.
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
    void mouseUp (const juce::MouseEvent&) override;
    void setLit (bool on) { search.setVisible (on); list.setVisible (on); }   // power: the glass windows go dark
    static juce::Rectangle<int> area() { return { 48, 172, 272, 780 }; }   // panel px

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
    juce::Rectangle<float> local (juce::Rectangle<float> panelRect) const { return panelRect - area().getPosition().toFloat(); }
    juce::Rectangle<int> local (juce::Rectangle<int> panelRect) const { return panelRect - area().getPosition(); }
    void drawCrop (juce::Graphics&, const Crop&);

    const Assets& assets;
    XAudioProcessor& proc;
    juce::SharedResourcePointer<UiSettings> settings;
    std::vector<Entry> all, shown;
    juce::String category = "ALL";
    // Takes keyboard focus only when clicked, and gives it back on Return/Escape/click elsewhere, so the plugin never
    // swallows the host's computer-keyboard notes (0.3.0: any key typed into the search field while X had focus).
    struct ClickToTypeEditor final : juce::TextEditor
    {
        ClickToTypeEditor() { setWantsKeyboardFocus (false); }
        void mouseDown (const juce::MouseEvent& e) override { setWantsKeyboardFocus (true); grabKeyboardFocus(); juce::TextEditor::mouseDown (e); }
        void focusLost (FocusChangeType t) override { juce::TextEditor::focusLost (t); setWantsKeyboardFocus (false); }
        void returnPressed() override { giveAwayKeyboardFocus(); }
    } search;
    juce::ListBox list;
    int pressedNav = -1;
    std::unique_ptr<juce::AlertWindow> saveDialog;
};
} // namespace ui
