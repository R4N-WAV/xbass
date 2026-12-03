#include "PluginEditor.h"

using namespace ui;

static juce::String noteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n < 0 ? juce::String ("--") : juce::String (names[n % 12]) + juce::String (n / 12 - 1);   // MIDI 69 = A4
}

static juce::String targetName (xe::Target t)
{
    switch (t)
    {
        case xe::Target::subLevelDb:    return "SUB LEVEL";
        case xe::Target::subHarm:       return "SUB HARMONICS";
        case xe::Target::ampDecayScale: return "AMP DECAY";
        case xe::Target::driveDb:       return "DRIVE";
        case xe::Target::cutoffSemis:   return "CUTOFF";
        case xe::Target::oscALevelDb:   return "OSC A LEVEL";
        case xe::Target::oscBLevelDb:   return "OSC B LEVEL";
        case xe::Target::textureAmount: return "TEXTURE";
        case xe::Target::lfoAmount:     return "LFO AMOUNT";
        case xe::Target::pitchEnvSemis: return "PITCH DROP";
        case xe::Target::detuneCents:   return "DETUNE";
        case xe::Target::resonance:     return "RESONANCE";
        case xe::Target::transientDb:   return "TRANSIENT";
        case xe::Target::width:         return "WIDTH";
        case xe::Target::scAttackTilt:  return "ATTACK TILT";
        case xe::Target::scBodyTilt:    return "BODY TILT";
        case xe::Target::scDecayScale:  return "RING TIME";
        case xe::Target::scDriveDb:     return "MODAL DRIVE";
        case xe::Target::scPluck:       return "PLUCK POS";
        case xe::Target::scCutoffSemis: return "MODAL CUTOFF";
        case xe::Target::none: case xe::Target::count: break;
    }
    return {};
}

static juce::String targetRange (const xe::MacroSlot& s)
{
    auto fmt = [&] (float v)
    {
        switch (s.target)
        {
            case xe::Target::subLevelDb: case xe::Target::driveDb: case xe::Target::oscALevelDb:
            case xe::Target::oscBLevelDb: case xe::Target::transientDb: case xe::Target::scDriveDb:
                return (v > 0 ? "+" : "") + juce::String (v, 0) + " dB";
            case xe::Target::scAttackTilt: case xe::Target::scBodyTilt:
                return (v > 0 ? "+" : "") + juce::String (v, 0) + " dB/oct";
            case xe::Target::cutoffSemis: case xe::Target::pitchEnvSemis: case xe::Target::scCutoffSemis:
                return (v > 0 ? "+" : "") + juce::String (v, 0) + " st";
            case xe::Target::detuneCents:
                return (v > 0 ? "+" : "") + juce::String (v, 0) + " ct";
            case xe::Target::none: case xe::Target::subHarm: case xe::Target::ampDecayScale: case xe::Target::textureAmount:
            case xe::Target::lfoAmount: case xe::Target::resonance: case xe::Target::width: case xe::Target::scDecayScale:
            case xe::Target::scPluck: case xe::Target::count:
                break;
        }
        return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100)) + " %";
    };
    return fmt (s.min) + " > " + fmt (s.max);
}

//==============================================================================
class XEditor::Root final : public juce::Component
{
public:
    Root (XAudioProcessor& p, const Assets& a)
        : proc (p), assets (a), browser (a, p),
          membrane (a, p.tap, p.state.getRawParameterValue ("m_motion")),
          scope (p.tap), spectrum (p.tap),
          voice (a, *p.state.getParameter ("v_mode"), { "MONO", "POLY" }, col::blue),
          quality (a, *p.state.getParameter ("g_quality"), { "ECO", "STD", "HQ" }, col::teal)
    {
        setOpaque (true);
        addAndMakeVisible (browser);
        browser.onLogoClick = [this] { toggleAbout(); };
        addAndMakeVisible (membrane);
        addAndMakeVisible (scope);
        addAndMakeVisible (spectrum);
        addAndMakeVisible (voice);
        addAndMakeVisible (quality);

        const char* ids[3] = { "m_weight", "m_bite", "m_motion" };
        for (int i = 0; i < 3; ++i)
        {
            macros[(size_t) i] = std::make_unique<MacroKnob> (a);
            macros[(size_t) i]->bodyRadius = (float) L::knobR;
            macros[(size_t) i]->onDragStart = [this, i] { selectMacro (i); };
            macros[(size_t) i]->onValueChange = [this, i] { repaint (counterRect (i)); };
            addAndMakeVisible (*macros[(size_t) i]);
            attach[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, ids[i], *macros[(size_t) i]);
        }
        output = std::make_unique<MacroKnob> (a);
        output->bodyRadius = (float) L::outR;
        output->showTicks = false;
        output->onValueChange = [this] { repaint (outputCounterRect()); };
        addAndMakeVisible (*output);
        outAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, "out_gain", *output);
        lastEpoch = -1;
    }

    ~Root() override
    {
        about.reset();
        detail.reset();       // children referencing attachments go first
    }

    // ------------------------------------------------------------------ live update (editor timer)
    void tick (double dt)
    {
        if (detail == nullptr) membrane.advance (dt);
        scope.advance();
        spectrum.advance();
        // meters: peak -> dB, smoothed
        const float pk[2] = { proc.tap.peakL.load(), proc.tap.peakR.load() };
        for (int c = 0; c < 2; ++c)
        {
            const float v = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (pk[c], -60.0f) + 48.0f) / 48.0f);
            meter[c] = v > meter[c] ? v : meter[c] * 0.86f + v * 0.14f;
        }
        repaint (meterRect().expanded (2));
        const int note = proc.tap.note.load();
        if (note != shownNote) { shownNote = note; repaint (noteRect()); }
        // engine switched (key on the SOURCE page, preset, automation): key captions change and an open page is
        // rebuilt for the new engine. Runs from the timer, never inside the clicked control's own callback.
        if (isScme() != shownScme)
        {
            shownScme = isScme();
            if (detail != nullptr && detail->isScmePage() != shownScme) openSection (activeSection);
            repaint();
        }
        const int epoch = proc.presetEpoch.load();
        if (epoch != lastEpoch)
        {
            lastEpoch = epoch;
            maps = proc.macroMaps();
            browser.refresh();
            repaint();
        }
    }

    void openSection (int s)
    {
        detail.reset();
        activeSection = s;
        if (s >= 0)
        {
            detail = std::make_unique<DetailPanel> (assets, proc.state, s);
            detail->onClose = [safe = juce::Component::SafePointer<Root> (this)]
            {
                juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->openSection (-1); });
            };
            addAndMakeVisible (*detail);
            detail->setBounds (L::detail);
        }
        membrane.setVisible (s < 0);
        repaint();
    }

    void resized() override
    {
        browser.setBounds (L::browser);
        membrane.setBounds (juce::Rectangle<int> (L::poolR * 2, L::poolR * 2).withCentre (L::poolC));
        scope.setBounds (L::scopeGlass (L::wave));
        spectrum.setBounds (L::scopeGlass (L::spec));
        const auto& h = L::header;
        voice.setBounds (h.getX() + 520, h.getY() + 28, 132, 28);
        quality.setBounds (h.getX() + 682, h.getY() + 28, 140, 28);
        for (int i = 0; i < 3; ++i)
            macros[(size_t) i]->setBounds (juce::Rectangle<int> ((L::knobR + 30) * 2, (L::knobR + 30) * 2).withCentre ({ L::knobX, L::knobY[(size_t) i] }));
        output->setBounds (juce::Rectangle<int> ((L::outR + 18) * 2, (L::outR + 18) * 2).withCentre (L::outC));
        if (detail != nullptr) detail->setBounds (L::detail);
    }

    // ------------------------------------------------------------------ paint: chassis bitmap + native text
    void paint (juce::Graphics& g) override
    {
        drawBackground (g);
        const auto& h = L::header;
        // readout strip
        drawLabel (g, assets, "PRESET", { (float) h.getX() + 18, (float) h.getY() + 6, 120, 14 }, col::inkDark);
        const auto name = proc.currentPresetName().toUpperCase();
        g.setFont (assets.slab (19.0f));
        g.setColour (col::inkDark);
        const float nameW = juce::jmin (230.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name) + 2.0f);
        g.drawText (name, juce::Rectangle<float> ((float) h.getX() + 18, (float) h.getY() + 28, nameW, 28), juce::Justification::centredLeft, true);
        const auto cat = currentCategory();
        if (cat.isNotEmpty())
        {
            const juce::Rectangle<float> tag ((float) h.getX() + 18 + nameW + 10, (float) h.getY() + 32, 14.0f + 7.0f * (float) cat.length(), 20);
            g.setColour (col::red); g.fillRect (tag);
            g.setColour (col::white); g.setFont (assets.mono (10.0f, 2)); g.drawText (cat, tag, juce::Justification::centred, false);
        }
        drawLabel (g, assets, "NOTE", { (float) h.getX() + 300, (float) h.getY() + 6, 80, 14 }, col::inkDark);
        drawCounter (g, assets, noteRect().toFloat(), noteText(), 14.0f);
        drawLabel (g, assets, "VOICE", { (float) h.getX() + 520, (float) h.getY() + 6, 80, 14 }, col::inkDark);
        drawLabel (g, assets, "QUALITY", { (float) h.getX() + 682, (float) h.getY() + 6, 80, 14 }, col::inkDark);
        // scope captions
        drawLabel (g, assets, "WAVE", { (float) L::wave.getX() + 12, (float) L::wave.getY() + 6, 120, 14 }, col::inkDark);
        drawLabel (g, assets, "SPECTRUM", { (float) L::spec.getX() + 12, (float) L::spec.getY() + 6, 120, 14 }, col::inkDark);
        drawLabel (g, assets, "SUB", { (float) L::spec.getRight() - 52, (float) L::spec.getY() + 6, 40, 14 }, col::red, 10.0f, juce::Justification::centredRight);
        // section keys (pressed key = crop of the Blender "down" render)
        static const bool darkText[5] = { true, false, false, false, false };
        for (int i = 0; i < 5; ++i)
        {
            const auto r = L::sectionKey (i);
            const bool on = i == activeSection;
            if (on && assets.keyDown (i).isValid()) g.drawImage (assets.keyDown (i), r.toFloat());
            g.setColour (darkText[i] ? col::inkDark : col::white);
            g.setFont (assets.mono (11.0f, 2).withExtraKerningFactor (0.15f));
            g.drawText (DetailPanel::sectionNames (isScme())[i], r.toFloat().translated (8.0f, on ? 1.0f : -1.0f), juce::Justification::centred, false);
        }
        // macros
        drawLabel (g, assets, "MACROS", { (float) L::controls.getX() + 22, 24, 120, 14 }, col::inkDark);
        const char* mn[3] = { "WEIGHT", "BITE", "MOTION" };
        for (int i = 0; i < 3; ++i)
        {
            const float y = (float) L::knobY[(size_t) i];
            g.setColour (i == selMacro ? col::red : col::inkDark);
            g.setFont (assets.slab (18.0f).withExtraKerningFactor (0.05f));
            g.drawText (mn[i], juce::Rectangle<float> (1380, y - 20, 180, 24), juce::Justification::centredLeft, false);
            drawCounter (g, assets, counterRect (i).toFloat(), juce::String (juce::roundToInt (macros[(size_t) i]->getValue())).paddedLeft (' ', 3) + "%", 16.0f);
        }
        // output + meters
        drawLabel (g, assets, "OUTPUT", { (float) L::controls.getX() + 22, 572, 120, 14 }, col::inkDark);
        const double od = output->getValue();
        drawCounter (g, assets, outputCounterRect().toFloat(), (od >= 0 ? "+" : "") + juce::String (od, 1) + "dB", 14.0f);
        for (int c = 0; c < 2; ++c)
        {
            auto r = juce::Rectangle<float> (1440, 630.0f + (float) c * 12.0f, 124, 6);
            g.setColour (col::meterTrack); g.fillRect (r);
            g.setColour (col::inkDark); g.fillRect (r.withWidth (r.getWidth() * meter[c]));
        }
        // macro mapping sheet
        const auto& m = L::mapping;
        drawLabel (g, assets, juce::String (mn[selMacro]) + "  CONTROLS", { (float) m.getX() + 14, (float) m.getY() + 6, 300, 14 }, col::inkDark);
        g.setColour (col::ink);
        g.fillRect ((float) m.getX() + 14, (float) m.getY() + 33, (float) m.getWidth() - 28, 1.5f);
        int k = 0;
        for (const auto& s : maps[(size_t) selMacro])
        {
            if (s.target == xe::Target::none) continue;
            const float yy = (float) m.getY() + 60 + (float) k * 38;
            g.setColour (col::ink); g.setFont (assets.mono (11.5f, 1).withExtraKerningFactor (0.05f));
            g.drawText (targetName (s.target), juce::Rectangle<float> ((float) m.getX() + 14, yy - 10, 180, 20), juce::Justification::centredLeft, false);
            g.setColour (col::inkDark); g.setFont (assets.mono (12.0f, 2));
            g.drawText (targetRange (s), juce::Rectangle<float> ((float) m.getRight() - 194, yy - 10, 180, 20), juce::Justification::centredRight, false);
            g.setColour (col::rule);
            g.drawHorizontalLine ((int) yy + 19, (float) m.getX() + 14, (float) m.getRight() - 14);
            if (++k == 3) break;
        }
        if (k == 0)
        {
            g.setColour (col::inkSoft); g.setFont (assets.mono (11.0f, 1));
            g.drawText ("NO MAPPING IN THIS PRESET", juce::Rectangle<float> ((float) m.getX() + 14, (float) m.getY() + 50, 300, 20), juce::Justification::centredLeft, false);
        }
        g.setColour (col::red); g.fillRect (resetRect());
        g.setColour (col::white); g.setFont (assets.mono (10.0f, 2).withExtraKerningFactor (0.12f));
        g.drawText ("RESET MACRO", resetRect().toFloat(), juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        for (int i = 0; i < 5; ++i)
            if (L::sectionKey (i).contains (p)) { openSection (activeSection == i ? -1 : i); return; }
        if (resetRect().contains (p))
        {
            const char* ids[3] = { "m_weight", "m_bite", "m_motion" };
            if (auto* prm = proc.state.getParameter (ids[selMacro]))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 (proc.macroDefault (selMacro)));
                prm->endChangeGesture();
            }
            return;
        }
    }

    struct About final : juce::Component
    {
        explicit About (const Assets& a) : assets (a) {}
        std::function<void()> onClose;
        void mouseDown (const juce::MouseEvent&) override { if (onClose) onClose(); }
        void paint (juce::Graphics& g) override
        {
        g.fillAll (juce::Colours::black.withAlpha (0.35f));
        auto card = juce::Rectangle<float> (520, 300).withCentre ({ 800, 500 });
        g.setColour (col::paper); g.fillRect (card);
        g.setColour (col::ink); g.drawRect (card, 2.0f);
        g.setColour (col::inkDark); g.setFont (assets.slab (64.0f));
        g.drawText ("X", card.removeFromTop (110), juce::Justification::centred, false);
        g.setFont (assets.mono (11.0f, 1));
        g.drawFittedText ("BASS INSTRUMENT  -  VERSION " + juce::String (JucePlugin_VersionString) + "\n\n"
                          "Built with JUCE 9 (AGPLv3 / commercial licence) and the Steinberg VST3 SDK (MIT).\n"
                          "Typefaces: Alfa Slab One, IBM Plex Mono (SIL Open Font Licence).\n\nCLICK ANYWHERE TO CLOSE",
                          card.reduced (30, 10).toNearestInt(), juce::Justification::centredTop, 8);
        }
        const Assets& assets;
    };

    void toggleAbout()
    {
        if (about != nullptr) { about.reset(); return; }
        about = std::make_unique<About> (assets);
        about->onClose = [safe = juce::Component::SafePointer<Root> (this)]
        {
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->about.reset(); });
        };
        addAndMakeVisible (*about);
        about->setBounds (getLocalBounds());
    }

private:
    void selectMacro (int i) { selMacro = i; repaint(); }
    juce::String currentCategory() const
    {
        const int idx = proc.currentFactoryIndex();
        return juce::isPositiveAndBelow (idx, (int) proc.factoryPresets().size()) ? juce::String (proc.factoryPresets()[(size_t) idx].category) : juce::String ("USER");
    }
    juce::String noteText() const
    {
        if (shownNote < 0) return "-- ---.-Hz";
        const double hz = 440.0 * std::pow (2.0, (shownNote - 69) / 12.0);
        return noteName (shownNote).paddedRight (' ', 3) + juce::String (hz, 1).paddedLeft (' ', 5) + "Hz";
    }
    static juce::Rectangle<int> noteRect() { return { L::header.getX() + 300, L::header.getY() + 28, 170, 28 }; }
    static juce::Rectangle<int> counterRect (int i) { return { 1380, L::knobY[(size_t) i] + 6, 96, 30 }; }
    static juce::Rectangle<int> outputCounterRect() { return { 1320, 626, 104, 28 }; }
    static juce::Rectangle<int> meterRect() { return { 1440, 630, 124, 18 }; }
    static juce::Rectangle<int> resetRect() { return { L::mapping.getX() + 14, L::mapping.getBottom() - 48, 130, 32 }; }

    void drawBackground (juce::Graphics& g)
    {
        const auto& bg = assets.background();
        if (! bg.isValid()) { g.fillAll (col::paper); return; }
        // cache the chassis at the physical pixel size so per-frame repaints are plain blits
        const float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int w = juce::jlimit (400, bg.getWidth(), juce::roundToInt (L::W * phys));
        if (! cache.isValid() || cache.getWidth() != w)
            cache = w == bg.getWidth() ? bg : bg.rescaled (w, juce::roundToInt ((float) w * L::H / (float) L::W), juce::Graphics::highResamplingQuality);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (cache, juce::Rectangle<float> (0, 0, (float) L::W, (float) L::H));
    }

    bool isScme() const { return engineParam != nullptr && engineParam->load() > 0.5f; }

    XAudioProcessor& proc;
    const Assets& assets;
    std::atomic<float>* engineParam = proc.state.getRawParameterValue ("g_engine");
    bool shownScme = isScme();
    PresetBrowser browser;
    MembraneView membrane;
    ScopeView scope;
    SpectrumView spectrum;
    KeySelector voice, quality;
    std::array<std::unique_ptr<MacroKnob>, 3> macros;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> attach;
    std::unique_ptr<MacroKnob> output;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outAttach;
    std::unique_ptr<DetailPanel> detail;
    std::array<xe::MacroMap, 3> maps {};
    juce::Image cache;
    float meter[2] {};
    int shownNote = -2, lastEpoch = -1, activeSection = -1, selMacro = 0;
    std::unique_ptr<About> about;
};

//==============================================================================
XEditor::XEditor (XAudioProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    root = std::make_unique<Root> (p, *assets);
    addAndMakeVisible (*root);
    root->setBounds (0, 0, L::W, L::H);
    setResizable (true, true);
    setResizeLimits (800, 500, 2400, 1500);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) L::W / L::H);
    setSize (1280, 800);
    proc.tap.editorOpen.store (true);
    startTimerHz (30);
}

XEditor::~XEditor()
{
    stopTimer();                       // 1. no more callbacks into components
    proc.tap.editorOpen.store (false); // 2. audio thread stops feeding the tap
    root.reset();                      // 3. components (and their attachments) go before the editor base
}

void XEditor::resized()
{
    const float s = (float) getWidth() / (float) L::W;
    root->setTransform (juce::AffineTransform::scale (s));
}

void XEditor::tick (double dt) { root->tick (dt); }
void XEditor::openSection (int s) { root->openSection (s); }
