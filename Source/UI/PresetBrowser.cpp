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
    originSel = juce::jlimit (0, 2, settings->getInt ("presetOrigin", originAll));
    userFirstSort = settings->getInt ("presetUserFirst", 1) != 0;
    libEpoch = XAudioProcessor::userLibraryEpoch().load();
    refresh();
}

void PresetBrowser::tick()
{
    const int e = XAudioProcessor::userLibraryEpoch().load();
    if (e != libEpoch) { libEpoch = e; refresh(); }
    if (errorUntil > 0 && juce::Time::getMillisecondCounterHiRes() > errorUntil) { errorUntil = 0; lastError.clear(); repaint(); }
}

void PresetBrowser::setOrigin (int o) { originSel = juce::jlimit (0, 2, o); settings->setInt ("presetOrigin", originSel); applyFilter(); }
void PresetBrowser::setUserFirst (bool on) { userFirstSort = on; settings->setInt ("presetUserFirst", on ? 1 : 0); refresh(); }

juce::Rectangle<float> PresetBrowser::originKey (int i) { return { 56.0f + (float) i * 62.0f, 326.0f, 58.0f, 22.0f }; }
juce::Rectangle<float> PresetBrowser::sortKey() { return { 248.0f, 326.0f, 64.0f, 22.0f }; }

void PresetBrowser::refresh()
{
    all.clear();
    const auto& f = proc.factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        all.push_back ({ f[(size_t) i].name, f[(size_t) i].category, i, {} });
    std::vector<Entry> users;
    for (const auto& file : XAudioProcessor::userPresetDirectory().findChildFiles (juce::File::findFiles, false, "*.xpreset"))
        if (! file.isSymbolicLink()) users.push_back ({ file.getFileNameWithoutExtension(), "USER", -1, file });
    // deterministic: by name (case-insensitive), then by file name
    std::sort (users.begin(), users.end(), [] (const Entry& a, const Entry& b)
    {
        const int c = a.name.compareIgnoreCase (b.name);
        return c != 0 ? c < 0 : a.file.getFileName() < b.file.getFileName();
    });
    all.insert (userFirstSort ? all.begin() : all.end(), users.begin(), users.end());
    applyFilter();
}

void PresetBrowser::applyFilter()
{
    const auto q = search.getText().trim();
    shown.clear();
    for (const auto& e : all)
    {
        const bool originOk = originSel == originAll || (originSel == originFactory) == (e.factory >= 0);
        // a user preset is listed under every chip (its sound has no fixed category) only with ALL or the User filter
        const bool catOk = e.factory >= 0 ? L::chipMatches (category, e.category) : (category == "ALL" || originSel == originUser);
        if (originOk && catOk && (q.isEmpty() || e.name.containsIgnoreCase (q)))
            shown.push_back (e);
    }
    list.updateContent();
    syncSelection();
    repaint();
}

void PresetBrowser::syncSelection()
{
    // identity, never the display name: factory index or user file (a user preset may share a factory name)
    const int fi = proc.currentFactoryIndex();
    const auto uf = proc.currentUserPresetFile();
    for (int i = 0; i < (int) shown.size(); ++i)
    {
        const auto& e = shown[(size_t) i];
        if ((e.factory >= 0 && e.factory == fi) || (e.factory < 0 && uf != juce::File() && e.file == uf))
        { list.selectRow (i, true, true); list.repaint(); return; }
    }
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
    list.setBounds (local (juce::Rectangle<int> (L::list.getX() + 6, L::list.getY() + 36, L::list.getWidth() - 12, 17 * 30)));   // origin row + 17 whole rows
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
    if (! lit) return;
    // origin filter + sort, printed in the list window (orange-red = the selection, amber = readout)
    static const char* on[3] = { "ALL", "FACTORY", "USER" };
    const auto f = assets.font (10.5f, true).withExtraKerningFactor (0.08f);
    for (int i = 0; i < 3; ++i)
    {
        const auto r = local (originKey (i));
        if (i == originSel) { g.setColour (col::select); g.fillRoundedRectangle (r, 2.0f); g.setColour (col::keyInk); g.setFont (f); g.drawText (on[i], r, juce::Justification::centred, false); }
        else { g.setColour (col::amberDim); g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f); drawAmber (g, on[i], r, f, col::amber, juce::Justification::centred); }
    }
    {
        const auto r = local (sortKey());
        g.setColour (userFirstSort ? col::amber : col::amberDim); g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
        drawAmber (g, userFirstSort ? "USER 1ST" : "A-Z", r, f, userFirstSort ? col::amber : col::amberDim, juce::Justification::centred);
    }
    const auto listWin = local (L::list.toFloat()).reduced (10, 0);
    if (shown.empty())
        drawAmber (g, originSel == originUser ? "NO USER PRESETS YET - SAVE ONE" : "NO MATCH", listWin.withTrimmedTop (60).withHeight (24),
                   assets.font (12.0f, false), col::amber.withAlpha (0.7f), juce::Justification::centred);
    if (lastError.isNotEmpty())
        drawAmber (g, lastError.toUpperCase(), listWin.withY (listWin.getBottom() - 30).withHeight (24), assets.font (10.5f, true), col::select,
                   juce::Justification::centred);
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position + area().getPosition().toFloat();   // panel px
    const auto names = L::chipNames();
    for (int i = 0; i < names.size(); ++i)
        if (L::chip (i).contains (pos)) { category = names[i]; applyFilter(); return; }
    for (int i = 0; i < 3; ++i)
        if (originKey (i).contains (pos)) { setOrigin (i); return; }
    if (sortKey().contains (pos)) { setUserFirst (! userFirstSort); return; }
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
        g.setColour (col::select.withAlpha (0.25f)); g.fillRect (r.expanded (1.5f));
        g.setColour (col::select); g.fillRect (r);
        g.setColour (col::keyInk); g.setFont (font);
        g.drawText (e.name.toUpperCase(), r.withTrimmedLeft (10).withTrimmedRight (30), juce::Justification::centredLeft, true);
    }
    else
        drawAmber (g, e.name.toUpperCase(), r.withTrimmedLeft (10).withTrimmedRight (30), font, row < 8 ? col::amber : col::amber.withAlpha (0.78f));
    if (e.factory < 0)   // user preset: a small "U" tag before the favourite lamp
    {
        g.setColour (selected ? col::keyInk : col::amberDim);
        g.setFont (assets.font (10.0f, true));
        g.drawText ("U", juce::Rectangle<float> (r.getRight() - 34.0f, r.getY(), 12.0f, r.getHeight()), juce::Justification::centred, false);
    }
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
    if (e.mods.isPopupMenu()) { showRowMenu (row); return; }
    if (e.x > list.getWidth() - 36)   // the lamp column toggles favourite
    {
        const auto& n = shown[(size_t) row].name;
        settings->setFavourite (n, ! settings->isFavourite (n));
        list.repaintRow (row);
        return;
    }
    load (row);   // single click auditions immediately
}

void PresetBrowser::showRowMenu (int row)
{
    const auto e = shown[(size_t) row];
    juce::PopupMenu m;
    m.addSectionHeader (e.name.toUpperCase());
    m.addItem (1, "Load");
    if (e.factory < 0) m.addItem (2, "Delete user preset...");
    else m.addItem (2, "Factory presets cannot be deleted", false);
    juce::Component::SafePointer<PresetBrowser> safe (this);
    const juce::File file = e.file; const int factory = e.factory;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&list), [safe, file, factory] (int r)
    {
        if (safe == nullptr || r == 0) return;
        // the list may have been rebuilt while the menu was open: find the row again by identity
        int now = -1;
        for (int i = 0; i < (int) safe->shown.size(); ++i)
            if ((factory >= 0 && safe->shown[(size_t) i].factory == factory) || (factory < 0 && safe->shown[(size_t) i].file == file)) now = i;
        if (now < 0) return;
        if (r == 1) safe->load (now);
        if (r == 2) safe->deleteRow (now, true);
    });
}

bool PresetBrowser::deleteRow (int row, bool ask)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size()) || shown[(size_t) row].factory >= 0) return false;
    const auto file = shown[(size_t) row].file;
    const auto name = shown[(size_t) row].name;
    auto doDelete = [this, file]
    {
        const auto res = proc.deleteUserPreset (file);
        if (res.failed()) { lastError = res.getErrorMessage(); errorUntil = juce::Time::getMillisecondCounterHiRes() + 5000.0; repaint(); refresh(); return false; }
        lastError.clear();
        refresh();   // every other open editor follows through userLibraryEpoch
        return true;
    };
    if (! ask) return doDelete();
    confirmDialog = std::make_unique<juce::AlertWindow> ("DELETE PRESET", "Delete the user preset \"" + name + "\"?\nThe file is moved to the trash. "
                                                         "The sound you are playing stays until you load another preset.", juce::MessageBoxIconType::WarningIcon);
    confirmDialog->addButton ("DELETE", 1);
    confirmDialog->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBrowser> safe (this);
    confirmDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe, doDelete] (int result) mutable
    {
        if (safe == nullptr) return;
        if (safe->confirmDialog != nullptr) safe->confirmDialog->setVisible (false);
        if (result == 1) doDelete();
    }), false);
    return true;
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
        if (safe->saveDialog == nullptr) return;
        const auto name = safe->saveDialog->getTextEditorContents ("name");
        safe->saveDialog->setVisible (false);
        if (result != 1) return;
        if (! XAudioProcessor::userPresetExists (name))
        {
            if (! safe->proc.saveUserPreset (name, false)) { safe->lastError = "Could not save the preset"; safe->errorUntil = juce::Time::getMillisecondCounterHiRes() + 5000.0; }
            safe->refresh();
            return;
        }
        // same name as an existing user preset: replace only on confirmation
        safe->confirmDialog = std::make_unique<juce::AlertWindow> ("REPLACE PRESET", "A user preset named \"" + name + "\" exists. Replace it?",
                                                                   juce::MessageBoxIconType::QuestionIcon);
        safe->confirmDialog->addButton ("REPLACE", 1);
        safe->confirmDialog->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        safe->confirmDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe, name] (int r)
        {
            if (safe == nullptr) return;
            if (safe->confirmDialog != nullptr) safe->confirmDialog->setVisible (false);
            if (r == 1 && ! safe->proc.saveUserPreset (name, true)) { safe->lastError = "Could not save the preset"; safe->errorUntil = juce::Time::getMillisecondCounterHiRes() + 5000.0; }
            safe->refresh();
        }), false);
    }), false);
}
} // namespace ui
