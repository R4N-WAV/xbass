#include "PluginProcessor.h"
#include "PluginEditor.h"

XAudioProcessor::XAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "X_STATE", xp::createLayout()),
      reader (state),
      presets (xe::makeFactoryPresets())
{
    octaveParam = state.getRawParameterValue ("g_octave");
    state.addParameterListener ("vt_rel12", this);
    applyPreset (xe::presetIndex (presets, xe::kStartupPreset));
}

void XAudioProcessor::parameterChanged (const juce::String& id, float)
{
    // any thread (host automation arrives on the audio thread): an atomic store only. A user or host moving the 12 s
    // Release in a 0.5.1 project takes the instance over to it; our own preset/state writes do not.
    if (id == "vt_rel12" && suppressTakeover.load (std::memory_order_relaxed) == 0)
        reader.legacyRelease.store (false, std::memory_order_relaxed);
}

void XAudioProcessor::adoptModernRelease()
{
    if (! releaseIsLegacy()) return;
    auto* legacy = state.getParameter ("vt_release"); auto* modern = state.getParameter ("vt_rel12");
    const float ms = legacy->convertFrom0to1 (legacy->getValue());
    ++suppressTakeover;
    modern->beginChangeGesture(); modern->setValueNotifyingHost (modern->convertTo0to1 (ms)); modern->endChangeGesture();
    --suppressTakeover;
    reader.legacyRelease.store (false, std::memory_order_relaxed);
    ++presetEpoch;
}

bool XAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // instrument: no audio input, stereo (or mono) output
    if (! layouts.inputBuses.isEmpty() && ! layouts.getMainInputChannelSet().isDisabled()) return false;
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void XAudioProcessor::prepareToPlay (double sampleRate, int)
{
    reader.read (patch);
    patch.macros = audioMacros;
    engine.setPatch (patch);
    engine.prepare (sampleRate);
    tailS.store (xe::Engine::tailSeconds (patch, sampleRate), std::memory_order_relaxed);
    setLatencySamples (xe::Engine::latency);   // constant in every quality mode (D-015)
    tap.prepare (sampleRate);
}

void XAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    // Octave: the key pressed is transposed by g_octave (default -1: pressing C5 plays C4). The sounding note is
    // remembered per key, so changing the octave while a key is held can never leave a stuck note.
    if (m.isNoteOn())
    {
        const int key = m.getNoteNumber();
        const int octave = (int) std::lround (octaveParam->load (std::memory_order_relaxed));
        const int sounding = juce::jlimit (0, 127, key + 12 * octave);
        soundingFor[(size_t) key] = sounding;
        engine.noteOn (sounding, m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        const int key = m.getNoteNumber();
        if (soundingFor[(size_t) key] >= 0) { engine.noteOff (soundingFor[(size_t) key]); soundingFor[(size_t) key] = -1; }
    }
    else if (m.isPitchWheel())        engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isControllerOfType (1)) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isControllerOfType (64)) engine.setSustainPedal (m.getControllerValue() >= 64);
    else if (m.isChannelPressure())   engine.setPressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())        engine.setPressure ((float) m.getAfterTouchValue() / 127.0f);   // poly pressure: last value (mono expression)
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { engine.allNotesOff (m.isAllSoundOff()); soundingFor.fill (-1); }
}

void XAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;   // parameter-flush call

    if (macrosDirty.load (std::memory_order_acquire))
    {
        const juce::SpinLock::ScopedTryLockType lock (macroLock);
        if (lock.isLocked()) { audioMacros = pendingMacros; macrosDirty.store (false, std::memory_order_release); }
    }
    reader.read (patch);
    patch.macros = audioMacros;
    engine.setPatch (patch);
    {   // host tail: never below what any patch of this session needs (no voice reads across threads)
        const double t = xe::Engine::tailSeconds (patch, getSampleRate());
        if (t > tailS.load (std::memory_order_relaxed)) tailS.store (t, std::memory_order_relaxed);
    }

    // power switch: off = silence, notes ignored; switching off cuts the voices so nothing resumes on power-up
    const bool on = powered.load (std::memory_order_relaxed);
    if (on != wasPowered)
    {
        wasPowered = on;
        if (! on) { engine.allNotesOff (true); soundingFor.fill (-1); }
    }
    if (! on)
    {
        buffer.clear();
        tap.peakL.store (0.0f, std::memory_order_relaxed);
        tap.peakR.store (0.0f, std::memory_order_relaxed);
        return;
    }

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float scratch[512];

    // render in segments split at each MIDI event's sample offset (sample-accurate note timing)
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        while (pos < end)
        {
            const int n = std::min (end - pos, 512);
            engine.render (l + pos, r != nullptr ? r + pos : scratch, n);
            if (r == nullptr) for (int i = 0; i < n; ++i) l[pos + i] = 0.5f * (l[pos + i] + scratch[i]);
            pos += n;
        }
    };
    for (const auto meta : midi)
    {
        renderTo (std::clamp (meta.samplePosition, 0, numSamples));
        handleMidi (meta.getMessage());
    }
    renderTo (numSamples);

    tap.push (l, r, numSamples);   // no-op while no editor is open
    tap.peakL.store (buffer.getMagnitude (0, 0, numSamples), std::memory_order_relaxed);
    tap.peakR.store (r != nullptr ? buffer.getMagnitude (1, 0, numSamples) : 0.0f, std::memory_order_relaxed);
    tap.voices.store (engine.activeVoices(), std::memory_order_relaxed);
    tap.note.store (engine.currentNote(), std::memory_order_relaxed);
}

void XAudioProcessor::publishMacros (const std::array<xe::MacroMap, 3>& m)
{
    const juce::SpinLock::ScopedLockType lock (macroLock);   // message thread: may wait, audio thread never does
    pendingMacros = m;
    macrosDirty.store (true, std::memory_order_release);
}

void XAudioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;
    currentProgram = index;
    currentUserFile = juce::File();
    const auto& pr = presets[(size_t) index];
    const auto values = xp::ParamReader::fromPatch (pr.patch);
    reader.legacyRelease.store (false, std::memory_order_relaxed);   // loading a preset is an explicit choice: 12 s Release
    ++suppressTakeover;
    for (const auto& s : xp::specs())
        if (xp::isGlobal (s.id)) continue;   // tuning and octave belong to the project, not the preset
        else if (auto* p = state.getParameter (s.sid))
            p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) s.id]));   // no gesture: not recorded as automation
    --suppressTakeover;
    publishMacros (pr.patch.macros);
    state.state.setProperty ("presetName", juce::String (pr.name), nullptr);
    ++presetEpoch;
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withProgramChanged (true));
}

void XAudioProcessor::setCurrentProgram (int index)
{
    // Hosts are expected to call this on the message thread. If one calls it from the audio thread,
    // defer: parameter writes and the macro lock belong on the message thread.
    if (juce::MessageManager::existsAndIsCurrentThread()) { applyPreset (index); return; }
    juce::MessageManager::callAsync ([self = this, token = alive, index]
    {
        if (token->load()) self->applyPreset (index);   // processor is destroyed on the message thread too
    });
}

const juce::String XAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? juce::String (presets[(size_t) index].name) : juce::String();
}

// ---------------------------------------------------------------- state: parameters + macro maps + version
static juce::ValueTree macrosToTree (const std::array<xe::MacroMap, 3>& m)
{
    juce::ValueTree t ("MACROS");
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 4; ++j)
        {
            const auto& s = m[(size_t) i][(size_t) j];
            if (s.target == xe::Target::none) continue;
            juce::ValueTree slot ("SLOT");
            slot.setProperty ("macro", i, nullptr); slot.setProperty ("slot", j, nullptr);
            slot.setProperty ("target", (int) s.target, nullptr);
            slot.setProperty ("min", s.min, nullptr); slot.setProperty ("max", s.max, nullptr);
            t.appendChild (slot, nullptr);
        }
    return t;
}

static std::array<xe::MacroMap, 3> macrosFromTree (const juce::ValueTree& t)
{
    std::array<xe::MacroMap, 3> m {};
    for (const auto& slot : t)
    {
        const int i = slot["macro"], j = slot["slot"], target = slot["target"];
        if (! juce::isPositiveAndBelow (i, 3) || ! juce::isPositiveAndBelow (j, 4)) continue;
        if (target <= 0 || target >= (int) xe::Target::count) continue;   // unknown target from a newer version: ignore
        m[(size_t) i][(size_t) j] = { (xe::Target) target, (float) slot["min"], (float) slot["max"] };
    }
    return m;
}

void XAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", xp::kStateVersion, nullptr);
    tree.setProperty ("program", currentProgram, nullptr);
    tree.setProperty ("power", isPowered(), nullptr);
    tree.setProperty ("releaseLegacy", releaseIsLegacy(), nullptr);
    tree.removeChild (tree.getChildWithName ("MACROS"), nullptr);
    {
        const juce::SpinLock::ScopedLockType lock (macroLock);
        tree.appendChild (macrosToTree (pendingMacros), nullptr);
    }
    if (auto xml = tree.createXml()) copyXmlToBinary (*xml, dest);
}

void XAudioProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    setPowered ((bool) tree.getProperty ("power", true));   // project state only: presets never switch X off
    tree.removeProperty ("power", nullptr);
    currentUserFile = juce::File();   // a project restores the sound, not a link to a library file
    applyStateTree (tree);
}

void XAudioProcessor::applyStateTree (juce::ValueTree tree, bool fromPresetFile)
{
    // 0.5.2 (D-045): versions 6 (0.5.1) and 7 load. Older states are not reinterpreted: the startup preset loads (D-044).
    const int version = (int) tree.getProperty ("stateVersion", 1);
    if (version < xp::kOldestLoadableState || version > xp::kStateVersion)
    {
        applyPreset (xe::presetIndex (presets, xe::kStartupPreset));
        return;
    }
    bool legacy = (bool) tree.getProperty ("releaseLegacy", false);
    if (version == 6)
    {
        // a 0.5.1 state has no vt_rel12: carry its release time over in ms (10..3000 fits the 12 s range exactly).
        auto old = tree.getChildWithProperty ("id", "vt_release");
        const float ms = old.isValid() ? (float) old.getProperty ("value", 180.0f) : 180.0f;
        auto nw = tree.getChildWithProperty ("id", "vt_rel12");
        if (! nw.isValid()) { nw = juce::ValueTree ("PARAM"); nw.setProperty ("id", "vt_rel12", nullptr); tree.appendChild (nw, nullptr); }
        nw.setProperty ("value", ms, nullptr);
        // a project keeps its recorded vt_release lane driving the sound; a user preset file is an explicit load
        legacy = ! fromPresetFile;
    }
    if (fromPresetFile) legacy = false;
    // JUCE's replaceState() would leave a parameter absent from the state at its CURRENT value (e.g. an 808 source from
    // the preset loaded before), so every missing parameter is written with its default: an incomplete state is deterministic.
    for (const auto& sp : xp::specs())
        if (! tree.getChildWithProperty ("id", juce::String (sp.sid)).isValid())
        {
            juce::ValueTree child ("PARAM");
            child.setProperty ("id", juce::String (sp.sid), nullptr);
            child.setProperty ("value", sp.def, nullptr);
            tree.appendChild (child, nullptr);
        }
    const auto macros = macrosFromTree (tree.getChildWithName ("MACROS"));
    currentProgram = juce::jlimit (-1, (int) presets.size() - 1, (int) tree.getProperty ("program", 0));
    tree.removeChild (tree.getChildWithName ("MACROS"), nullptr);
    tree.removeProperty ("releaseLegacy", nullptr);
    ++suppressTakeover;
    state.replaceState (tree);   // unknown parameter IDs are ignored, missing ones keep their defaults
    --suppressTakeover;
    reader.legacyRelease.store (legacy, std::memory_order_relaxed);
    publishMacros (macros);
    ++presetEpoch;
}

std::array<xe::MacroMap, 3> XAudioProcessor::macroMaps()
{
    const juce::SpinLock::ScopedLockType lock (macroLock);
    return pendingMacros;
}

float XAudioProcessor::macroDefault (int macro) const
{
    const xe::Patch p = juce::isPositiveAndBelow (currentProgram, (int) presets.size()) ? presets[(size_t) currentProgram].patch : xe::Patch {};
    return 100.0f * (macro == 0 ? p.weight : macro == 1 ? p.bite : p.motion);
}

static juce::File& userDirOverride() { static juce::File f; return f; }
void XAudioProcessor::setUserPresetDirectoryForTest (const juce::File& dir) { userDirOverride() = dir; }

juce::File XAudioProcessor::userPresetDirectory()
{
    if (userDirOverride() != juce::File()) return userDirOverride();
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("X").getChildFile ("Presets");
}

static juce::String legalPresetName (const juce::String& raw) { return juce::File::createLegalFileName (raw.trim()).substring (0, 48); }

bool XAudioProcessor::userPresetExists (const juce::String& rawName)
{
    const auto name = legalPresetName (rawName);
    return name.isNotEmpty() && userPresetDirectory().getChildFile (name + ".xpreset").existsAsFile();
}

juce::Result XAudioProcessor::deleteUserPreset (const juce::File& f)
{
    const auto dir = userPresetDirectory();
    if (! f.existsAsFile()) return juce::Result::fail ("The preset file no longer exists.");
    if (f.isSymbolicLink() || ! f.hasFileExtension ("xpreset") || f.getParentDirectory() != dir
        || f.getLinkedTarget().getParentDirectory() != dir.getLinkedTarget())
        return juce::Result::fail ("Only user presets in the X preset folder can be deleted.");
    const bool wasCurrent = currentUserFile == f;
    if (! f.moveToTrash() && f.existsAsFile())
        return juce::Result::fail ("The preset could not be deleted (the folder may be read-only).");
    if (f.existsAsFile()) return juce::Result::fail ("The preset could not be deleted.");
    if (wasCurrent)
    {   // the sound stays (the project keeps it); it is now an unsaved snapshot
        currentUserFile = juce::File();
        auto n = currentPresetName();
        if (! n.endsWith (" *")) state.state.setProperty ("presetName", n + " *", nullptr);
        ++presetEpoch;
    }
    ++userLibraryEpoch();
    return juce::Result::ok();
}

bool XAudioProcessor::saveUserPreset (const juce::String& rawName, bool overwrite)
{
    const auto name = legalPresetName (rawName);
    if (name.isEmpty()) return false;
    if (! overwrite && userPresetExists (name)) return false;
    state.state.setProperty ("presetName", name, nullptr);
    currentProgram = -1;
    juce::MemoryBlock mb;
    getStateInformation (mb);
    auto xml = getXmlFromBinary (mb.getData(), (int) mb.getSize());
    if (xml == nullptr) return false;
    xml->setAttribute ("presetFormat", 1);
    const auto dir = userPresetDirectory();
    if (! dir.createDirectory()) return false;
    const auto file = dir.getChildFile (name + ".xpreset");
    const bool ok = xml->writeTo (file);
    if (ok) currentUserFile = file;
    ++presetEpoch;
    ++userLibraryEpoch();
    return ok;
}

bool XAudioProcessor::loadUserPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("program", -1, nullptr);
    tree.setProperty ("presetName", f.getFileNameWithoutExtension(), nullptr);
    applyStateTree (tree, true);
    currentUserFile = f;
    return true;
}

juce::AudioProcessorEditor* XAudioProcessor::createEditor()
{
    return new XEditor (*this);   // PROJECT X editor: native JUCE + Blender bitmap layers, software rendered
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new XAudioProcessor(); }
