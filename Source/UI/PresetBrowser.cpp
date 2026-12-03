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
    // The chip shapes are baked into the chassis render (their widths come from L::chipGeometry()); the VANTA categories
    // are drawn into those same nine shapes, each label fitting its baked width.
    const auto geo = L::chips (L::chipGeometry());
    const juce::StringArray names { "ALL", "SLAP", "PICK", "FRETLESS", "FINGER", "MUTED", "DRIVEN", "POLY", "USER" };
    for (int i = 0; i < (int) geo.size(); ++i) chipRects.push_back ({ names[i], geo[(size_t) i].second });

    search.setTextToShowWhenEmpty ("SEARCH", col::searchHint);
    search.setFont (assets.mono (11.0f, 1).withExtraKerningFactor (0.12f));
    search.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    search.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    search.setColour (juce::TextEditor::textColourId, col::paper);
    search.setColour (juce::CaretComponent::caretColourId, col::lamp);
    search.setIndents (12, 8);
    search.onTextChange = [this] { applyFilter(); };
    search.onEscapeKey = [this] { search.clear(); applyFilter(); search.giveAwayKeyboardFocus(); };
    addAndMakeVisible (search);

    list.setModel (this);
    list.setRowHeight (L::rowH);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setOutlineThickness (0);
    list.getViewport()->setScrollBarThickness (6);
    list.getViewport()->getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, col::ink.withAlpha (0.6f));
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
    search.setBounds (local (L::search));
    list.setBounds (local ({ 26, L::rowY0, 270, L::rowsBottom - L::rowY0 }));
    prevR = local ({ 36, 936, 28, 28 });
    nextR = local ({ 70, 936, 28, 28 });
    saveR = local ({ 16 + 292 - 48, 936, 28, 28 });
}

void PresetBrowser::paint (juce::Graphics& g)
{
    // category chips: the pressed (red) chip is a crop of the Blender "down" render
    int i = 0;
    for (auto& [name, r] : chipRects)
    {
        const auto lr = local (r);
        const bool on = name == category;
        if (on && i < 9 && assets.chipDown (i).isValid())
            g.drawImage (assets.chipDown (i), lr.expanded (2).toFloat());
        g.setColour (on ? col::white : col::inkDark);
        g.setFont (assets.mono (9.5f, 2).withExtraKerningFactor (0.06f));
        g.drawText (name, lr.translated (0, on ? 1 : -1), juce::Justification::centred, false);
        ++i;
    }
    // footer: ink keys, trefoil row
    for (auto [r, kind] : { std::pair { prevR, 0 }, std::pair { nextR, 1 }, std::pair { saveR, 2 } })
    {
        g.setColour (col::ink);
        g.fillRect (r);
        g.setColour (col::paper);
        const auto c = r.toFloat().getCentre();
        if (kind == 2) { g.drawLine (c.x - 5, c.y, c.x + 5, c.y, 1.6f); g.drawLine (c.x, c.y - 5, c.x, c.y + 5, 1.6f); }
        else
        {
            const float s = kind == 0 ? 1.0f : -1.0f;
            juce::Path p; p.startNewSubPath (c.x + 2 * s, c.y - 4); p.lineTo (c.x - 2 * s, c.y); p.lineTo (c.x + 2 * s, c.y + 4);
            g.strokePath (p, juce::PathStrokeType (1.6f));
        }
    }
    for (int k = 0; k < 5; ++k)
        drawTrefoil (g, local (juce::Rectangle<int> (16 + 116 + k * 22 - 6, 944, 12, 12)).toFloat().getCentre(), 12.0f, col::ink);
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    if (local (L::logo).contains (pos)) { if (onLogoClick) onLogoClick(); return; }
    for (auto& [name, r] : chipRects)
        if (local (r).contains (pos)) { category = name; applyFilter(); return; }
    if (prevR.contains (pos)) { step (-1); return; }
    if (nextR.contains (pos)) { step (+1); return; }
    if (saveR.contains (pos)) { savePrompt(); return; }
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
    const auto& e = shown[(size_t) row];
    if (selected)
    {
        g.setColour (col::ink);
        g.fillRect (2, 2, w - 10, h - 4);
    }
    else
    {
        g.setColour (col::rule);
        g.drawHorizontalLine (h - 1, 0.0f, (float) w - 8.0f);
    }
    g.setColour (selected ? col::paper : col::ink);
    g.setFont (assets.mono (13.0f, 2).withExtraKerningFactor (0.03f));
    g.drawText (e.name.toUpperCase(), 10, 0, w - 50, h, juce::Justification::centredLeft, true);
    if (settings->isFavourite (e.name))
        drawTrefoil (g, { (float) w - 26.0f, (float) h * 0.5f }, 12.0f, selected ? col::paper : col::ink);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
    if (e.x > list.getWidth() - 44)   // trefoil column toggles favourite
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
