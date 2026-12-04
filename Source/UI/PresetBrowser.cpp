#include "PresetBrowser.h"
#include "../Plugin/PluginProcessor.h"

namespace ui
{
UiSettings::UiSettings()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "X";
    o.folderName = "X";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    o.processLock = nullptr;
    o.millisecondsBeforeSaving = 500;
    file = std::make_unique<juce::PropertiesFile> (o);
}

bool UiSettings::isFavourite (const juce::String& name) const
{
    return juce::StringArray::fromTokens (file->getValue ("favourites"), "\n", "").contains (name);
}

void UiSettings::setFavourite (const juce::String& name, bool on)
{
    auto favs = juce::StringArray::fromTokens (file->getValue ("favourites"), "\n", "");
    favs.removeString (name);
    favs.removeEmptyStrings();
    if (on) favs.add (name);
    file->setValue ("favourites", favs.joinIntoString ("\n"));
}

// ----------------------------------------------------------------
PresetBrowser::PresetBrowser (const Assets& a, XAudioProcessor& p) : assets (a), proc (p)
{
    search.setTextToShowWhenEmpty ("SEARCH", col::amber.withAlpha (0.55f));
    search.setFont (assets.font (14.0f, false).withExtraKerningFactor (0.08f));
    search.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    search.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    search.setColour (juce::TextEditor::textColourId, col::amber);
    search.setColour (juce::CaretComponent::caretColourId, col::amber);
    search.setColour (juce::TextEditor::highlightColourId, col::amberDim);
    search.setIndents (10, 7);
    search.onTextChange = [this] { applyFilter(); };
    search.onEscapeKey = [this] { search.clear(); applyFilter(); search.giveAwayKeyboardFocus(); };
    addAndMakeVisible (search);

    list.setModel (this);
    list.setRowHeight (30);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setOutlineThickness (0);
    list.getViewport()->setScrollBarThickness (5);
    list.getViewport()->getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, col::amberDim);
    addAndMakeVisible (list);
    refresh();
}

void PresetBrowser::refresh()
{
    all.clear();
    const auto& f = proc.factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        all.push_back ({ f[(size_t) i].name, f[(size_t) i].category, i, {} });
    for (const auto& file : XAudioProcessor::userPresetDirectory().findChildFiles (juce::File::findFiles, false, "*.xpreset"))
        all.push_back ({ file.getFileNameWithoutExtension(), "USER", -1, file });
    applyFilter();
}

void PresetBrowser::applyFilter()
{
    const auto q = search.getText().trim();
    shown.clear();
    for (const auto& e : all)
        if ((category == "ALL" || e.category == category) && (q.isEmpty() || e.name.containsIgnoreCase (q)))
            shown.push_back (e);
    list.updateContent();
    syncSelection();
    repaint();
}

void PresetBrowser::syncSelection()
{
    const auto cur = proc.currentPresetName();
    for (int i = 0; i < (int) shown.size(); ++i)
        if (shown[(size_t) i].name == cur) { list.selectRow (i, true, true); list.repaint(); return; }
    list.deselectAllRows();
}

void PresetBrowser::load (int row)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
    const auto& e = shown[(size_t) row];
    if (e.factory >= 0) proc.loadFactoryPreset (e.factory);
    else proc.loadUserPreset (e.file);
    list.selectRow (row, true, true);
}

void PresetBrowser::step (int delta)
{
    if (shown.empty()) return;
    const int cur = list.getSelectedRow();
    load (cur < 0 ? 0 : (cur + delta + (int) shown.size()) % (int) shown.size());
}

void PresetBrowser::resized()
{
    search.setBounds (local (L::search.reduced (3, 2)));
    list.setBounds (local (juce::Rectangle<int> (L::list.getX() + 6, L::list.getY() + 16, L::list.getWidth() - 12, 18 * 30)));   // 18 whole rows
}

void PresetBrowser::drawCrop (juce::Graphics& g, const Crop& c)
{
    if (c.isValid()) g.drawImage (c.img, local (skin::fromWindow (c.rect)));
}

void PresetBrowser::paint (juce::Graphics& g)
{
    // category chips (pressed chip = crop of the "down" render), captions printed natively
    const auto names = L::chipNames();
    for (int i = 0; i < names.size(); ++i)
    {
        const bool on = names[i] == category;
        if (on) drawCrop (g, assets.chipDown (i));
        const auto r = local (L::chip (i)).translated (0, on ? 1.0f : 0.0f);
        g.setColour (on ? col::keyInk : col::legend);
        g.setFont (assets.font (11.5f, true).withExtraKerningFactor (0.06f));
        g.drawText (names[i], r, juce::Justification::centred, false);
    }
    if (pressedNav >= 0) drawCrop (g, assets.navDown (pressedNav));   // PREV / NEXT / SAVE legends are on the caps
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position + area().getPosition().toFloat();   // panel px
    const auto names = L::chipNames();
    for (int i = 0; i < names.size(); ++i)
        if (L::chip (i).contains (pos)) { category = names[i]; applyFilter(); return; }
    for (int i = 0; i < 3; ++i)
        if (L::navKey (i).contains (pos)) { pressedNav = i; repaint(); return; }
}

void PresetBrowser::mouseUp (const juce::MouseEvent& e)
{
    const int k = pressedNav;
    pressedNav = -1;
    repaint();
    if (k < 0 || ! L::navKey (k).contains (e.position + area().getPosition().toFloat())) return;
    if (k == 0) step (-1);
    else if (k == 1) step (+1);
    else savePrompt();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
    const auto& e = shown[(size_t) row];
    const auto r = juce::Rectangle<float> (0, 0, (float) w - 6.0f, (float) h).reduced (0, 2);
    const auto font = assets.font (16.0f, selected).withExtraKerningFactor (0.03f);
    if (selected)
    {
        g.setColour (col::amber.withAlpha (0.2f)); g.fillRect (r.expanded (1.5f));
        g.setColour (col::amber); g.fillRect (r);
        g.setColour (col::glass); g.setFont (font);
        g.drawText (e.name.toUpperCase(), r.withTrimmedLeft (10).withTrimmedRight (30), juce::Justification::centredLeft, true);
    }
    else
        drawAmber (g, e.name.toUpperCase(), r.withTrimmedLeft (10).withTrimmedRight (30), font, row < 8 ? col::amber : col::amber.withAlpha (0.78f));
    if (settings->isFavourite (e.name))   // favourite: a small lamp at the end of the row
    {
        const juce::Point<float> c (r.getRight() - 14.0f, r.getCentreY());
        g.setColour ((selected ? col::glass : col::amber).withAlpha (0.3f)); g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (c));
        g.setColour (selected ? col::glass : col::amber); g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre (c));
    }
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
    if (e.x > list.getWidth() - 36)   // the lamp column toggles favourite
    {
        const auto& n = shown[(size_t) row].name;
        settings->setFavourite (n, ! settings->isFavourite (n));
        list.repaintRow (row);
        return;
    }
    load (row);   // single click auditions immediately
}

void PresetBrowser::savePrompt()
{
    saveDialog = std::make_unique<juce::AlertWindow> ("SAVE PRESET", "Name for the user preset:", juce::MessageBoxIconType::NoIcon);
    saveDialog->addTextEditor ("name", proc.currentPresetName());
    saveDialog->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveDialog->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBrowser> safe (this);
    saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr) return;   // editor closed while the dialog was open
        if (result == 1 && safe->saveDialog != nullptr && safe->proc.saveUserPreset (safe->saveDialog->getTextEditorContents ("name")))
            safe->refresh();
        if (safe->saveDialog != nullptr) safe->saveDialog->setVisible (false);
    }), false);
}
} // namespace ui
