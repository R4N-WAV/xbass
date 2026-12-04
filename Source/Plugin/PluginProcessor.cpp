#include "PluginProcessor.h"
#include "PluginEditor.h"

XAudioProcessor::XAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "X_STATE", xp::createLayout()),
      reader (state),
      presets (xe::makeFactoryPresets())
{
    octaveParam = state.getRawParameterValue ("g_octave");
    applyPreset (xe::presetIndex (presets, xe::kStartupPreset));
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
    const auto& pr = presets[(size_t) index];
    const auto values = xp::ParamReader::fromPatch (pr.patch);
    for (const auto& s : xp::specs())
        if (xp::isGlobal (s.id)) continue;   // tuning and octave belong to the project, not the preset
        else if (auto* p = state.getParameter (s.sid))
            p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) s.id]));   // no gesture: not recorded as automation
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
    applyStateTree (tree);
}

void XAudioProcessor::applyStateTree (juce::ValueTree tree)
{
    // States older than version 3 were written by the 0.1/0.2 engines (VA + SCME with other parameter IDs and macro target
    // numbers). They are not reinterpreted; the instrument loads its startup preset instead (policy unchanged since 0.3.0).
    const int version = (int) tree.getProperty ("stateVersion", 1);
    if (version < 3)
    {
        applyPreset (xe::presetIndex (presets, xe::kStartupPreset));
        return;
    }
    // Version 3 (0.3.x) -> 4: the appended IDs are absent. JUCE's replaceState() would leave an absent parameter at its
    // CURRENT value (e.g. an 808 source from the preset loaded before), so every missing parameter is written with its
    // default here: a 0.3.x project opens on VANTA / String with exactly its 0.3.x sound. The same rule makes any
    // incomplete state deterministic. Macro target numbers are append-only, so v3 macro maps keep their meaning.
    // Version 4 -> 5 (0.5.1): the same rule, with each appended ID's LEGACY value (xp::absentValue): an 0.4.0 project keeps
    // the 0.4.0 ladder makeup, lock range, drive position and engine model, bit for bit.
    for (const auto& sp : xp::specs())
        if (! tree.getChildWithProperty ("id", juce::String (sp.sid)).isValid())
        {
            juce::ValueTree child ("PARAM");
            child.setProperty ("id", juce::String (sp.sid), nullptr);
            child.setProperty ("value", xp::absentValue (sp, version), nullptr);
            tree.appendChild (child, nullptr);
        }
    const auto macros = macrosFromTree (tree.getChildWithName ("MACROS"));
    currentProgram = juce::jlimit (-1, (int) presets.size() - 1, (int) tree.getProperty ("program", 0));
    tree.removeChild (tree.getChildWithName ("MACROS"), nullptr);
    state.replaceState (tree);   // unknown parameter IDs are ignored, missing ones keep their defaults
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

juce::File XAudioProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("X").getChildFile ("Presets");
}

bool XAudioProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim()).substring (0, 48);
    if (name.isEmpty()) return false;
    state.state.setProperty ("presetName", name, nullptr);
    currentProgram = -1;
    juce::MemoryBlock mb;
    getStateInformation (mb);
    auto xml = getXmlFromBinary (mb.getData(), (int) mb.getSize());
    if (xml == nullptr) return false;
    xml->setAttribute ("presetFormat", 1);
    const auto dir = userPresetDirectory();
    if (! dir.createDirectory()) return false;
    const bool ok = xml->writeTo (dir.getChildFile (name + ".xpreset"));
    ++presetEpoch;
    return ok;
}

bool XAudioProcessor::loadUserPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("program", -1, nullptr);
    tree.setProperty ("presetName", f.getFileNameWithoutExtension(), nullptr);
    applyStateTree (tree);
    return true;
}

juce::AudioProcessorEditor* XAudioProcessor::createEditor()
{
    return new XEditor (*this);   // PROJECT X editor: native JUCE + Blender bitmap layers, software rendered
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new XAudioProcessor(); }
