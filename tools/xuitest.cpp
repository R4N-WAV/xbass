// xuitest - headless harness for the real processor + PROJECT X editor (run under Xvfb on Linux).
//   xuitest snap <out.png> [presetIndex] [section -1..4] [editorWidth] [off]
//       plays a phrase through the processor, opens the editor, advances the live views, saves a PNG.
//   xuitest soak <cycles>
//       audio thread renders continuously (random notes + parameter automation) while the message thread
//       creates/destroys editors, opens every detail page and switches presets. Intended for ASan/UBSan.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Instrument052.h"
#include <atomic>
#include <random>
#include <thread>

static void processFor (XAudioProcessor& p, double seconds, std::vector<std::pair<double, juce::MidiMessage>> events, double& clock)
{
    juce::AudioBuffer<float> buf (2, 256);
    const double fs = 48000.0;
    const int blocks = (int) (seconds * fs / 256.0);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        const double t0 = clock, t1 = clock + 256.0 / fs;
        for (auto& [t, m] : events)
            if (t >= t0 && t < t1) midi.addEvent (m, (int) ((t - t0) * fs));
        buf.clear();
        p.processBlock (buf, midi);
        clock = t1;
    }
}

static int snap (const juce::String& out, int preset, int section, int width, const juce::String& extra)
{
    XAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    if (preset >= 0) proc.loadFactoryPreset (preset);
    std::unique_ptr<XEditor> ed (static_cast<XEditor*> (proc.createEditor()));
    ed->setSize (width, width * 10 / 16);
    ed->openSection (section);
    if (extra.contains ("off")) ed->setPowerForTest (false);
    if (extra.contains ("about")) ed->openAboutForTest();
    if (extra.contains ("adv")) { ed->setAdvancedForTest (true); ed->openSection (section); }
    double clock = 0.0;
    // A1 struck, then let the views run ~0.4 s of "frames" while audio continues
    processFor (proc, 0.05, { { 0.0, juce::MidiMessage::noteOn (1, 33, (juce::uint8) 110) } }, clock);
    for (int f = 0; f < 12; ++f)
    {
        processFor (proc, 1.0 / 30.0, {}, clock);
        ed->tickForTest (1.0 / 30.0);
    }
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (out));
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    const bool ok = os.openedOk() && png.writeImageToStream (img, os);
    std::printf ("%s %s (%dx%d)\n", ok ? "wrote" : "FAILED", out.toRawUTF8(), img.getWidth(), img.getHeight());
    return ok ? 0 : 1;
}

static int soak (int cycles)
{
    XAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::atomic<bool> run { true };
    std::atomic<long> blocksDone { 0 };
    std::thread audio ([&]
    {
        std::mt19937 rng (7);
        juce::AudioBuffer<float> buf (2, 256);
        auto* cutoff = proc.state.getParameter ("vt_pickup");   // automated while the UI runs
        auto* bite = proc.state.getParameter ("m_bite");
        int held = -1;
        while (run.load())
        {
            juce::MidiBuffer midi;
            const int r = (int) (rng() % 100);
            if (r < 6) { if (held >= 0) midi.addEvent (juce::MidiMessage::noteOff (1, held), 0); held = 24 + (int) (rng() % 36); midi.addEvent (juce::MidiMessage::noteOn (1, held, (juce::uint8) 100), (int) (rng() % 256)); }
            else if (r < 9 && held >= 0) { midi.addEvent (juce::MidiMessage::noteOff (1, held), (int) (rng() % 256)); held = -1; }
            if (r % 7 == 0) cutoff->setValueNotifyingHost ((float) (rng() % 1000) / 1000.0f);   // host-style automation
            if (r % 11 == 0) bite->setValueNotifyingHost ((float) (rng() % 1000) / 1000.0f);
            buf.clear();
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i)
                    if (! std::isfinite (buf.getSample (c, i))) { std::printf ("NON-FINITE OUTPUT\n"); std::abort(); }
            ++blocksDone;
            std::this_thread::sleep_for (std::chrono::microseconds (500));
        }
    });

    const int numPresets = (int) proc.factoryPresets().size();
    for (int c = 0; c < cycles; ++c)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setSize (800 + (c % 5) * 200, (800 + (c % 5) * 200) * 10 / 16);   // resize across the range
        auto* xe = static_cast<XEditor*> (ed.get());
        for (int s = -1; s < 5; ++s)
        {
            xe->openSection (s);
            for (int f = 0; f < 3; ++f) xe->tickForTest (1.0 / 30.0);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (2);
        }
        proc.loadFactoryPreset ((c * 7) % numPresets);   // preset change while audio runs (steps through string, 808, synth, SCME)
        for (int f = 0; f < 3; ++f) xe->tickForTest (1.0 / 30.0);
        (void) ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f);   // exercise paint paths
        ed.reset();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (2);
    }
    run = false;
    audio.join();
    std::printf ("soak ok: %d editor cycles x 6 pages, %ld audio blocks rendered concurrently\n", cycles, blocksDone.load());
    return 0;
}

// state: host save/restore reproduces every parameter and the macro maps; user preset round-trips.
static int stateTest()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("[%s] %s\n", ok ? "PASS" : "FAIL", what); fails += ok ? 0 : 1; };
    XAudioProcessor a;
    a.prepareToPlay (48000.0, 256);
    a.loadFactoryPreset (xe::presetIndex (a.factoryPresets(), "Fretless Glide"));
    a.state.getParameter ("vt_pickup")->setValueNotifyingHost (0.37f);   // a user tweak on top
    a.state.getParameter ("m_motion")->setValueNotifyingHost (0.81f);
    juce::MemoryBlock mb;
    a.getStateInformation (mb);

    XAudioProcessor b;
    b.prepareToPlay (48000.0, 256);
    b.setStateInformation (mb.getData(), (int) mb.getSize());
    bool same = true;
    for (auto* prm : a.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            same = same && std::abs (r->getValue() - b.state.getParameter (r->getParameterID())->getValue()) < 1e-6f;
    check (same, ("host state restore reproduces all " + juce::String (a.getParameters().size()) + " parameters").toRawUTF8());
    check (a.macroMaps()[0][0].target == b.macroMaps()[0][0].target && a.macroMaps()[2][1].max == b.macroMaps()[2][1].max,
           "host state restore reproduces the macro maps");
    check (b.currentPresetName() == "Fretless Glide", "preset name restored");

    // audio identical after restore (same patch -> same render)
    auto render = [] (XAudioProcessor& p) -> std::vector<float>
    {
        juce::AudioBuffer<float> buf (2, 256); std::vector<float> out;
        for (int k = 0; k < 200; ++k)
        {
            juce::MidiBuffer m; if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, 33, (juce::uint8) 100), 10);
            buf.clear(); p.processBlock (buf, m);
            out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 256);
        }
        return out;
    };
    a.prepareToPlay (48000.0, 256); b.prepareToPlay (48000.0, 256);
    check (render (a) == render (b), "restored instance renders bit-identical audio");

    // user preset save/load round trip (isolated folder)
    const auto tmpLib = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("xuitest_rt_" + juce::String (juce::Time::currentTimeMillis()));
    XAudioProcessor::setUserPresetDirectoryForTest (tmpLib);
    const juce::String name = "XUITEST_TMP_" + juce::String (juce::Time::currentTimeMillis());
    check (a.saveUserPreset (name), "user preset saved");
    const auto f = XAudioProcessor::userPresetDirectory().getChildFile (name + ".xpreset");
    XAudioProcessor c;
    check (c.loadUserPreset (f) && std::abs (c.state.getParameter ("vt_pickup")->getValue() - 0.37f) < 1e-4f, "user preset loads with its values");
    f.deleteFile();
    tmpLib.deleteRecursively();
    XAudioProcessor::setUserPresetDirectoryForTest ({});

    // corrupt/foreign state is ignored, not crashed on
    XAudioProcessor d;
    const char junk[] = "not a plugin state";
    d.setStateInformation (junk, (int) sizeof (junk));
    check (d.currentPresetName() == "Foundation", "garbage state ignored safely (instance keeps its default preset)");

    // ---- VANTA (state version 3); 0.4.0: SCME restored as a selectable engine (new ID x_engine; the 0.2 g_engine and the VA
    // parameters stay removed). Expectation changed in 0.4.0 because the 0.4.0 specification restores SCME.
    XAudioProcessor fresh;
    check (fresh.currentPresetName() == "Foundation", "a new instance starts on the first VANTA preset (Foundation)");
    check (fresh.state.getParameter ("g_engine") == nullptr && fresh.state.getParameter ("f_cutoff") == nullptr
               && fresh.state.getParameter ("x_engine") != nullptr && fresh.state.getParameter ("sc_pluck") != nullptr
               && fresh.state.getParameter ("vt_gen") != nullptr, "engine selector is x_engine (VANTA|SCME); no VA parameters; SCME parameters restored");
    check (fresh.getParameters().size() == xp::numParams && xp::numParams == 116 && fresh.state.getParameter ("x_model") == nullptr,
           "116 parameters (0.5.1's 113 + vt_rel12, x_width, x_width_fc appended); no engine-model switch (one engine)");

    // ---- an incomplete state of the current version (IDs missing) is deterministic: every missing ID takes its default,
    // whatever preset the instance was on before (replaceState alone would keep the current value)
    {
        auto x = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        for (int i = x->getNumChildElements(); --i >= 0;)
            if (auto* c = x->getChildElement (i); c->hasTagName ("PARAM") && c->getStringAttribute ("id").startsWith ("sy_"))
                x->removeChildElement (c, true);
        juce::MemoryBlock partial; juce::AudioProcessor::copyXmlToBinary (*x, partial);
        std::vector<float> first;
        for (const char* before : { "Clean 808", "Modal Finger", "Warm Saw" })
        {
            XAudioProcessor m;
            m.prepareToPlay (48000.0, 256);
            m.loadFactoryPreset (xe::presetIndex (m.factoryPresets(), before));
            m.setStateInformation (partial.getData(), (int) partial.getSize());
            bool defaults = true;
            for (const auto& sp : xp::specs())
                if (juce::String (sp.sid).startsWith ("sy_")) defaults = defaults && std::abs (m.state.getRawParameterValue (sp.sid)->load() - sp.def) <= 1.0e-5f * (sp.max - sp.min);
            m.prepareToPlay (48000.0, 256);
            const auto r = render (m);
            if (first.empty()) first = r;
            check (defaults && r == first, (juce::String ("incomplete state loaded over '") + before + "': missing IDs take their defaults, same sound").toRawUTF8());
        }
    }
    // ---- 0.4.0: engine / generator presets restore, and presets never touch the globals or power
    for (const char* name : { "Clean 808", "Warm Saw", "Hollow Digital", "Modal Finger", "Sine Sub" })
    {
        XAudioProcessor s1; s1.prepareToPlay (48000.0, 256);
        auto* tune = s1.state.getParameter ("g_tune"); tune->setValueNotifyingHost (tune->convertTo0to1 (436.0f));
        auto* oct = s1.state.getParameter ("g_octave"); oct->setValueNotifyingHost (oct->convertTo0to1 (0.0f));
        s1.loadFactoryPreset (xe::presetIndex (s1.factoryPresets(), name));
        s1.state.getParameter ("m_bite")->setValueNotifyingHost (0.66f);
        juce::MemoryBlock st; s1.getStateInformation (st);
        XAudioProcessor s2; s2.prepareToPlay (48000.0, 256);
        s2.loadFactoryPreset (xe::presetIndex (s2.factoryPresets(), "Foundation"));
        s2.setStateInformation (st.getData(), (int) st.getSize());
        bool eq = true;
        for (auto* prm : s1.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                eq = eq && std::abs (r->getValue() - s2.state.getParameter (r->getParameterID())->getValue()) < 1e-6f;
        s1.prepareToPlay (48000.0, 256); s2.prepareToPlay (48000.0, 256);
        const auto r1 = render (s1), r2 = render (s2);
        float pk = 0; for (float x : r1) pk = std::max (pk, std::abs (x));
        check (eq && r1 == r2 && pk > 0.01f && std::abs (tune->convertFrom0to1 (tune->getValue()) - 436.0f) < 0.01f
                   && std::lround (oct->convertFrom0to1 (oct->getValue())) == 0,
               (juce::String ("'") + name + "': state round trip (all parameters, bit-identical audio); preset kept Tune 436 Hz / Octave 0").toRawUTF8());
    }
    {   // every factory preset loads through the processor and sounds
        XAudioProcessor all; all.prepareToPlay (48000.0, 256);
        int silent = 0; juce::String which;
        for (int i = 0; i < (int) all.factoryPresets().size(); ++i)
        {
            all.loadFactoryPreset (i); all.prepareToPlay (48000.0, 256);
            const auto r = render (all); float pk = 0; for (float x : r) pk = std::max (pk, std::abs (x));
            if (! (pk > 0.003f && pk < 0.99f)) { ++silent; which += juce::String (all.factoryPresets()[(size_t) i].name) + " "; }
        }
        check (silent == 0 && all.factoryPresets().size() == 132, ("all 132 factory presets load and play within bounds " + which).toRawUTF8());
    }

    // ---- 0.3.1: global tuning/octave, octave transpose without stuck notes, no quality parameter
    {
        XAudioProcessor t;
        t.prepareToPlay (48000.0, 256);
        auto* tune = t.state.getParameter ("g_tune");
        tune->setValueNotifyingHost (tune->convertTo0to1 (432.0f));
        t.loadFactoryPreset (xe::presetIndex (t.factoryPresets(), "Low Authority"));
        check (std::abs (tune->convertFrom0to1 (tune->getValue()) - 432.0f) < 0.01f && t.state.getParameter ("g_quality") == nullptr,
               "presets never change Tune (A4 432 Hz kept); no quality parameter exists");
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100), 0);   // key C5
        t.processBlock (buf, m);
        check (t.tap.note.load() == 60, "default octave -1: key C5 plays C4 (and the display shows the sounding note)");
        auto* oct = t.state.getParameter ("g_octave");
        oct->setValueNotifyingHost (oct->convertTo0to1 (1.0f));   // change octave while the key is held
        juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 72), 0);
        t.processBlock (buf, off);
        float peak = 0;
        for (int k = 0; k < 400; ++k) { juce::MidiBuffer none; buf.clear(); t.processBlock (buf, none); if (k > 300) peak = std::max (peak, buf.getMagnitude (0, 256)); }
        check (peak < 1.0e-4f, "octave change while a key is held leaves no stuck note");
    }

    // A state written by an earlier version is not reinterpreted (one engine, no migration): it loads the first factory preset.
    for (int version : { 2, 3, 4, 5 })   // 0.5.2: version 6 (0.5.1) loads, see below
    {
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        xml->setAttribute ("stateVersion", version);
        juce::MemoryBlock v2; juce::AudioProcessor::copyXmlToBinary (*xml, v2);
        XAudioProcessor old;
        old.prepareToPlay (48000.0, 256);
        old.loadFactoryPreset (xe::presetIndex (old.factoryPresets(), "Clean 808"));
        old.setStateInformation (v2.getData(), (int) v2.getSize());
        check (old.currentPresetName() == "Foundation" && std::abs (old.state.getParameter ("vt_pickup")->getValue() - 0.37f) > 1e-3f,
               (juce::String ("older state (version ") + juce::String (version) + ") loads the first factory preset instead of being migrated").toRawUTF8());
        old.prepareToPlay (48000.0, 256);
        const auto r = render (old);
        float peak = 0; for (float x : r) peak = std::max (peak, std::abs (x));
        check (peak > 0.01f, "instance after a rejected old state still plays");
    }
    {   // 0.3.1 power switch: off = silence, saved with the project, never part of presets
        XAudioProcessor pw;
        pw.prepareToPlay (48000.0, 256);
        auto peakOf = [&] (XAudioProcessor& p)
        {
            const auto r = render (p);
            float pk = 0; for (float x : r) pk = std::max (pk, std::abs (x));
            return pk;
        };
        pw.setPowered (false);
        check (peakOf (pw) < 1.0e-6f, "power off: a played note makes no sound");
        juce::MemoryBlock off; pw.getStateInformation (off);
        XAudioProcessor pr;
        pr.prepareToPlay (48000.0, 256);
        pr.setStateInformation (off.getData(), (int) off.getSize());
        check (! pr.isPowered(), "power state is saved with the project");
        pr.loadFactoryPreset (3);
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Clean 808"));
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Modal Finger"));
        check (! pr.isPowered(), "loading a preset (string, 808, SCME) never switches X back on");
        pr.setPowered (true);
        check (peakOf (pr) > 0.01f, "power on again: X plays");
    }
    // ---- 0.5.2 (E6): faceplate RELEASE binds the 12 s Release; a 0.5.1 project keeps its own lane until the user opts in
    {
        XAudioProcessor pr;
        pr.prepareToPlay (48000.0, 256);
        std::unique_ptr<XEditor> ed (static_cast<XEditor*> (pr.createEditor()));
        ed->tickForTest (1.0 / 30.0);
        const bool v0 = ed->releaseParamForTest() == "vt_rel12";
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Modal Finger"));
        ed->tickForTest (1.0 / 30.0);
        const bool s1 = ed->releaseParamForTest() == "sc_release";
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Clean 808"));
        ed->tickForTest (1.0 / 30.0);
        const bool v2 = ed->releaseParamForTest() == "vt_rel12";
        check (v0 && s1 && v2, "RELEASE knob binds vt_rel12 (12 s) on VANTA and sc_release on SCME, and back");

        // a 0.5.1 project (state v6): vt_release 2500 ms, no vt_rel12
        juce::MemoryBlock cur; pr.getStateInformation (cur);
        auto x = juce::AudioProcessor::getXmlFromBinary (cur.getData(), (int) cur.getSize());
        x->setAttribute ("stateVersion", 6); x->removeAttribute ("releaseLegacy");
        for (int i = x->getNumChildElements(); --i >= 0;)
        {
            auto* c = x->getChildElement (i);
            if (c->getStringAttribute ("id") == "vt_rel12" || c->getStringAttribute ("id") == "x_width" || c->getStringAttribute ("id") == "x_width_fc") x->removeChildElement (c, true);
            else if (c->getStringAttribute ("id") == "vt_release") c->setAttribute ("value", 2500.0);
        }
        juce::MemoryBlock v6; juce::AudioProcessor::copyXmlToBinary (*x, v6);
        pr.setStateInformation (v6.getData(), (int) v6.getSize());
        ed->tickForTest (1.0 / 30.0);
        auto* r12 = pr.state.getParameter ("vt_rel12"); auto* r51 = pr.state.getParameter ("vt_release");
        const float ms12 = dynamic_cast<juce::RangedAudioParameter*> (r12)->convertFrom0to1 (r12->getValue());
        check (pr.releaseIsLegacy() && ed->releaseParamForTest() == "vt_release" && std::abs (ms12 - 2500.0f) < 1.0f
                   && std::abs (pr.state.getRawParameterValue ("x_width")->load()) < 1e-6f,
               "0.5.1 project (v6) loads: its vt_release lane drives the sound and the knob; 12 s Release = 2500 ms; Width 0 (mono)");
        r51->setValueNotifyingHost (r51->convertTo0to1 (800.0f));   // old automation keeps working
        const bool stillLegacy = pr.releaseIsLegacy();
        r12->beginChangeGesture(); r12->setValueNotifyingHost (r12->convertTo0to1 (6000.0f)); r12->endChangeGesture();   // the user moves the new Release
        ed->tickForTest (1.0 / 30.0);
        check (stillLegacy && ! pr.releaseIsLegacy() && ed->releaseParamForTest() == "vt_rel12",
               "old vt_release automation keeps the legacy lane; moving the 12 s Release takes over (knob rebinds)");
        juce::MemoryBlock v7; pr.getStateInformation (v7);
        XAudioProcessor re; re.setStateInformation (v7.getData(), (int) v7.getSize());
        check (! re.releaseIsLegacy(), "the choice is saved with the project (state v7)");
    }
    // ---- 0.5.2 (E8): A4 reference gestures on the actual g_tune parameter
    {
        XAudioProcessor pr;
        pr.prepareToPlay (48000.0, 256);
        std::unique_ptr<XEditor> ed (static_cast<XEditor*> (pr.createEditor()));
        auto& tc = ed->tuneForTest();
        int menus = 0; tc.onMenuShownForTest = [&] { ++menus; };
        tc.set (442.0f);
        tc.click();
        const bool pending = tc.menuPendingForTest();
        tc.doubleClick();   // the second click inside the interval
        tc.fireTimerForTest();
        auto* tune = pr.state.getParameter ("g_tune");
        const float hz = dynamic_cast<juce::RangedAudioParameter*> (tune)->convertFrom0to1 (tune->getValue());
        check (pending && ! tc.menuPendingForTest() && menus == 0 && hz == 440.0f, "A4: double-click cancels the pending menu and sets exactly 440.0 Hz");
        tc.click(); tc.fireTimerForTest();
        check (menus == 1, "A4: a single click opens the tuning menu after the double-click interval");
        const auto bad1 = tc.commitText ("39"), bad2 = tc.commitText ("abc"), bad3 = tc.commitText ("inf");
        const auto ok1 = tc.commitText ("442,5");
        const float hz2 = dynamic_cast<juce::RangedAudioParameter*> (tune)->convertFrom0to1 (tune->getValue());
        check (bad1.isNotEmpty() && bad2.isNotEmpty() && bad3.isNotEmpty() && ok1.isEmpty() && std::abs (hz2 - 442.5f) < 1e-3f,
               "A4 typed entry: decimal comma accepted (442,5), out-of-range / non-numeric / non-finite rejected with the range");
        // rendered pitch follows: A3 at 442.5 Hz reference
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Sine Sub"));
        pr.state.getParameter ("g_octave")->setValueNotifyingHost (pr.state.getParameter ("g_octave")->convertTo0to1 (0.0f));
        pr.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buf (2, 256); std::vector<float> y;
        for (int k = 0; k < 160; ++k) { juce::MidiBuffer m; if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0); buf.clear(); pr.processBlock (buf, m); y.insert (y.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 256); }
        int zc = 0; size_t first = 0, last = 0;
        for (size_t i = 24000; i < 40000; ++i) if (y[i - 1] < 0 && y[i] >= 0) { if (zc == 0) first = i; last = i; ++zc; }
        const double f = (zc - 1) * 48000.0 / (double) (last - first);
        check (std::abs (f - 221.25) < 0.3, ("A4 442.5 Hz: A3 renders at " + juce::String (f, 2) + " Hz (expected 221.25)").toRawUTF8());
        juce::MemoryBlock st; pr.getStateInformation (st);
        XAudioProcessor re; re.setStateInformation (st.getData(), (int) st.getSize());
        auto* t2 = re.state.getParameter ("g_tune");
        check (std::abs (dynamic_cast<juce::RangedAudioParameter*> (t2)->convertFrom0to1 (t2->getValue()) - 442.5f) < 1e-3f, "A4 reference persists with the project");
    }
    // ---- 0.5.2 (E9): preset browser origin filter, user-first sort, identity, safe delete (isolated library folder)
    {
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("xuitest_lib_" + juce::String (juce::Time::currentTimeMillis()));
        dir.createDirectory();
        XAudioProcessor::setUserPresetDirectoryForTest (dir);
        XAudioProcessor pr;
        pr.prepareToPlay (48000.0, 256);
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Warm Saw"));
        pr.saveUserPreset ("Zed"); pr.saveUserPreset ("alpha");
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Clean 808"));
        pr.state.getParameter ("m_bite")->setValueNotifyingHost (0.9f);
        pr.saveUserPreset ("Foundation");   // same name as a factory preset
        check (! pr.saveUserPreset ("Zed", false), "saving over an existing user preset needs an explicit overwrite");
        std::unique_ptr<XEditor> ed (static_cast<XEditor*> (pr.createEditor()));
        auto& br = ed->browserForTest();
        br.setOrigin (ui::PresetBrowser::originAll); br.setUserFirst (true);
        const auto rows = br.rowsForTest();
        check (rows.size() == 135 && rows[0] == "U:alpha" && rows[1] == "U:Foundation" && rows[2] == "U:Zed" && rows[3] == "F:Init",
               ("user presets first, by name, then the factory bank (" + rows.joinIntoString (",").substring (0, 60) + "...)").toRawUTF8());
        br.setOrigin (ui::PresetBrowser::originUser);
        check (br.rowsForTest().size() == 3, "User filter lists only user presets");
        br.setOrigin (ui::PresetBrowser::originFactory);
        check (br.rowsForTest().size() == 132 && br.rowsForTest()[0] == "F:Init", "Factory filter lists only factory presets");
        br.setOrigin (ui::PresetBrowser::originAll);
        pr.loadUserPreset (dir.getChildFile ("Foundation.xpreset"));
        ed->tickForTest (1.0 / 30.0);
        check (br.selectedRowForTest() == 1, "a user preset named like a factory preset is selected by identity (file), not by name");
        const float bite = pr.state.getParameter ("m_bite")->getValue();
        check (br.deleteRowForTest (1) && ! dir.getChildFile ("Foundation.xpreset").existsAsFile(), "Delete removes the user preset file");
        ed->tickForTest (1.0 / 30.0);
        check (pr.currentPresetName() == "Foundation *" && std::abs (pr.state.getParameter ("m_bite")->getValue() - bite) < 1e-6f
                   && br.rowsForTest().size() == 134 && br.selectedRowForTest() < 0,
               "deleting the loaded preset keeps its sound as an unsaved snapshot ('Foundation *'); list refreshed, no stale selection");
        check (! br.deleteRowForTest (br.rowsForTest().indexOf ("F:Init")), "factory presets cannot be deleted");
        const auto outside = dir.getParentDirectory().getChildFile ("xuitest_outside.xpreset");
        outside.replaceWithText ("<x/>");
        const auto r1 = pr.deleteUserPreset (outside);
        const auto link = dir.getChildFile ("link.xpreset");
        const bool linked = outside.createSymbolicLink (link, true);
        const auto r2 = pr.deleteUserPreset (link);
        check (r1.failed() && outside.existsAsFile() && (! linked || (r2.failed() && outside.existsAsFile())),
               "delete refuses files outside the user preset folder and symlinks");
        link.deleteFile(); outside.deleteFile();
        // a second editor follows the library
        std::unique_ptr<XEditor> ed2 (static_cast<XEditor*> (pr.createEditor()));
        pr.saveUserPreset ("Beta");
        ed->tickForTest (1.0 / 30.0); ed2->tickForTest (1.0 / 30.0);
        check (ed->browserForTest().rowsForTest().contains ("U:Beta") && ed2->browserForTest().rowsForTest().contains ("U:Beta"),
               "every open editor refreshes after a save or delete");
        ed2.reset(); ed.reset();
        dir.deleteRecursively();
        XAudioProcessor::setUserPresetDirectoryForTest ({});
    }
    // ---- 0.5.2 (U2/U6): V-FLUX tube freezes when idle and moves with audio; ADVANCED drawer closed by default
    {
        XAudioProcessor pr;
        pr.prepareToPlay (48000.0, 256);
        std::unique_ptr<XEditor> ed (static_cast<XEditor*> (pr.createEditor()));
        juce::AudioBuffer<float> buf (2, 256);
        auto run = [&] (double secs, bool note)
        {
            for (int f = 0; f < (int) (secs * 30); ++f)
            {
                for (int k = 0; k < 6; ++k) { juce::MidiBuffer m; if (note && f == 0 && k == 0) m.addEvent (juce::MidiMessage::noteOn (1, 45, (juce::uint8) 110), 0);
                                              buf.clear(); pr.processBlock (buf, m); }
                ed->tickForTest (1.0 / 30.0);
            }
        };
        run (0.5, false);
        const bool idle0 = ed->tubeForTest().frozen() && ed->tubeForTest().speed() == 0.0;
        run (0.4, true);
        const bool moving = ! ed->tubeForTest().frozen() && ed->tubeForTest().speed() > 0.0;
        { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::allNotesOff (1), 0); buf.clear(); pr.processBlock (buf, m); }
        run (2.0, false);
        const bool idle1 = ed->tubeForTest().frozen() && ed->tubeForTest().speed() == 0.0;
        check (idle0 && moving && idle1, "V-FLUX tube: frozen before any note, moves while sounding, freezes to exactly zero speed after the tail");
        check (! ed->advancedForTest(), "ADVANCED drawer (String/Excite/Pickup/Voice/Drive + wave/spectrum) starts collapsed");
        ed->setAdvancedForTest (true); ed->openSection (2); ed->tickForTest (1.0 / 30.0);
        check (ed->advancedForTest(), "ADVANCED drawer opens and its section pages open");
    }
    // ---- 0.5.0: host tail = conservative retirement bound of the patches played (non-decreasing snapshot)
    {
        XAudioProcessor pr;
        pr.prepareToPlay (48000.0, 256);
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Foundation"));
        (void) render (pr);
        const double a = pr.getTailLengthSeconds();
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Vintage Boom"));   // one-shot 808: the body rings out
        (void) render (pr);
        const double b = pr.getTailLengthSeconds();
        pr.loadFactoryPreset (xe::presetIndex (pr.factoryPresets(), "Foundation"));
        (void) render (pr);
        const double c = pr.getTailLengthSeconds();
        check (a > 0.0 && b > a + 1.0 && c == b, ("host tail derived from the patch and never shrinks within a session (" + juce::String (a, 2) + " s -> "
               + juce::String (b, 2) + " s -> " + juce::String (c, 2) + " s)").toRawUTF8());
    }
    return fails;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String mode = argc > 1 ? argv[1] : "snap";
    if (mode == "soak") return soak (argc > 2 ? std::atoi (argv[2]) : 50);
    if (mode == "state") return stateTest();
    return snap (argc > 2 ? argv[2] : "x_ui.png", argc > 3 ? std::atoi (argv[3]) : 2, argc > 4 ? std::atoi (argv[4]) : -1,
                 argc > 5 ? std::atoi (argv[5]) : 1600, argc > 6 ? argv[6] : "");
}
