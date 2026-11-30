#include "PluginProcessor.h"

XAudioProcessor::XAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "X_STATE", xp::createLayout()),
      reader (state),
      presets (xe::makeFactoryPresets())
{
    applyPreset (0);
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
    setLatencySamples (xe::Engine::latency);   // constant in every quality mode (D-015)
}

void XAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                 engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())           engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())        engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isControllerOfType (1)) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff (m.isAllSoundOff());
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

    meterPeakL.store (buffer.getMagnitude (0, 0, numSamples), std::memory_order_relaxed);
    meterPeakR.store (r != nullptr ? buffer.getMagnitude (1, 0, numSamples) : 0.0f, std::memory_order_relaxed);
    activeVoices.store (engine.activeVoices(), std::memory_order_relaxed);
    currentNote.store (engine.currentNote(), std::memory_order_relaxed);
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
        if (auto* p = state.getParameter (s.sid))
            p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) s.id]));   // no gesture: not recorded as automation
    publishMacros (pr.patch.macros);
    state.state.setProperty ("presetName", juce::String (pr.name), nullptr);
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
        if (target <= 0 || target > (int) xe::Target::width) continue;   // unknown target from a newer version: ignore
        m[(size_t) i][(size_t) j] = { (xe::Target) target, (float) slot["min"], (float) slot["max"] };
    }
    return m;
}

void XAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", xp::kStateVersion, nullptr);
    tree.setProperty ("program", currentProgram, nullptr);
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
    const auto macros = macrosFromTree (tree.getChildWithName ("MACROS"));
    currentProgram = juce::jlimit (0, (int) presets.size() - 1, (int) tree.getProperty ("program", 0));
    tree.removeChild (tree.getChildWithName ("MACROS"), nullptr);
    state.replaceState (tree);   // unknown parameter IDs are ignored, missing ones keep their defaults
    publishMacros (macros);
}

juce::AudioProcessorEditor* XAudioProcessor::createEditor()
{
    // Interim editor until the approved PROJECT X UI is implemented (Phase 6). Native JUCE, no OpenGL.
    return new juce::GenericAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new XAudioProcessor(); }
