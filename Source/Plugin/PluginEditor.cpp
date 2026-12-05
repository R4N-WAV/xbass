#include "PluginEditor.h"
#include "../UI/VantaAbout.h"
#include "../UI/Instrument052.h"

using namespace ui;

// X 0.3.1 editor: the rendered 3D unit (Resources/UI/skin_*.jpg, design/concepts_031/x_unit.py) with a native live layer.
// Root covers the plugin window (1600 x 1000 units). Face is the faceplate: it is laid out in panel px (Theme.h, the
// scene's own coordinates) and mapped onto the rendered faceplate by one scale + offset (Source/UI/SkinGeometry.h), so
// every native control, readout and hit area sits exactly on the rendered part.

static juce::String noteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n < 0 ? juce::String ("--") : juce::String (names[n % 12]) + juce::String (n / 12 - 1);   // MIDI 69 = A4
}

static juce::String targetName (xe::Target t)
{
    switch (t)
    {
        case xe::Target::sustain:    return "SUSTAIN";
        case xe::Target::damping:    return "DAMPING";
        case xe::Target::pluck:      return "PLUCK POS";
        case xe::Target::pickup:     return "PICKUP POS";
        case xe::Target::contact:    return "CONTACT";
        case xe::Target::strike:     return "STRIKE";
        case xe::Target::driveDb:    return "DRIVE";
        case xe::Target::settle:     return "SETTLE";
        case xe::Target::tension:    return "TENSION";
        case xe::Target::pickupTone: return "PICKUP TONE";
        case xe::Target::noiseDb:    return "CONTACT NOISE";
        case xe::Target::syCutoff:   return "CUTOFF";
        case xe::Target::syShape:    return "SHAPE";
        case xe::Target::syDecay:    return "DECAY";
        case xe::Target::syDrop:     return "PITCH DROP";
        case xe::Target::syPunch:    return "PUNCH";
        case xe::Target::syReso:     return "RESONANCE";
        case xe::Target::scAttackTilt: return "ATTACK TILT";
        case xe::Target::scBodyTilt: return "BODY TILT";
        case xe::Target::scDecayScale: return "RING TIME";
        case xe::Target::scDriveDb:  return "MODAL DRIVE";
        case xe::Target::scPluck:    return "PLUCK POS";
        case xe::Target::scCutoffSemis: return "MODAL CUTOFF";
        case xe::Target::syWeight:   return "DENSITY";
        case xe::Target::syBite:     return "EDGE";
        case xe::Target::syMotion:   return "TAPE";
        case xe::Target::none: case xe::Target::count: break;
    }
    return {};
}

static juce::String targetRange (const xe::MacroSlot& s)
{
    auto sign = [] (float v) { return juce::String (v > 0 ? "+" : ""); };
    auto fmt = [&] (float v)
    {
        switch (s.target)
        {
            case xe::Target::driveDb: case xe::Target::noiseDb: case xe::Target::scDriveDb: return sign (v) + juce::String (v, 1) + " DB";
            case xe::Target::pickupTone: case xe::Target::syCutoff: case xe::Target::syDrop: case xe::Target::scCutoffSemis:
                return sign (v) + juce::String (v, 0) + " ST";
            case xe::Target::scAttackTilt: case xe::Target::scBodyTilt: return sign (v) + juce::String (v, 0) + " DB/OCT";
            case xe::Target::pluck: case xe::Target::pickup: case xe::Target::scPluck: return sign (v) + juce::String (v * 100, 1) + " %L";
            case xe::Target::none: case xe::Target::sustain: case xe::Target::damping: case xe::Target::contact:
            case xe::Target::strike: case xe::Target::settle: case xe::Target::tension: case xe::Target::count:
            case xe::Target::syShape: case xe::Target::syDecay: case xe::Target::syPunch: case xe::Target::syReso: case xe::Target::scDecayScale:
            case xe::Target::syWeight: case xe::Target::syBite: case xe::Target::syMotion:
                break;
        }
        return sign (v) + juce::String (juce::roundToInt (v * 100)) + " %";
    };
    return fmt (s.min) + "  >  " + fmt (s.max);
}

//==============================================================================
class XEditor::Root final : public juce::Component
{
    class Face;
public:
    Root (XAudioProcessor& p, const Assets& a) : proc (p), assets (a), face (*this)
    {
        setOpaque (true);
        addAndMakeVisible (face);
        face.setBounds (0, 0, L::W, L::H);
        face.setTransform (skin::transform (skin::panel));
    }

    ~Root() override { about.reset(); }

    void tick (double dt) { face.tick (dt); }
    void openSection (int s) { face.openSection (s); }
    const char* releaseParamId() const noexcept { return face.releaseParamId(); }
    Face& faceForTest() { return face; }
    const Face& faceForTest() const { return face; }

    void paint (juce::Graphics& g) override
    {
        const auto& bg = assets.background();
        if (! bg.isValid()) { g.fillAll (juce::Colours::black); return; }
        // cache the unit at the physical pixel size so per-frame repaints are plain blits
        const float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int w = juce::jlimit (400, bg.getWidth(), juce::roundToInt (L::W * phys));
        if (! cache.isValid() || cache.getWidth() != w)
            cache = w == bg.getWidth() ? bg : bg.rescaled (w, juce::roundToInt ((float) w * L::H / (float) L::W), juce::Graphics::highResamplingQuality);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (cache, juce::Rectangle<float> (0, 0, (float) L::W, (float) L::H));
        if (! proc.isPowered() && assets.powerOff().isValid())
            g.drawImage (assets.powerOff().img, assets.powerOff().rect);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (skin::powerSwitch().getUnion (skin::pilot()).expanded (6).contains (e.position)) setPower (! proc.isPowered());
    }

    void setPower (bool on)
    {
        proc.setPowered (on);
        face.powerChanged();
        repaint();
    }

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
    //--------------------------------------------------------------------------
    struct About final : juce::Component
    {
        explicit About (const Assets& a) : assets (a) { setWantsKeyboardFocus (false); }
        std::function<void()> onClose;
        void mouseDown (const juce::MouseEvent&) override { if (onClose) onClose(); }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black.withAlpha (0.68f));
            const auto holder = juce::Rectangle<float> (820, 610).withCentre ({ 800, 500 });
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (holder.translated (3, 8), 12.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffDAD8D3), 0, holder.getY(), juce::Colour (0xff8E8B85), 0, holder.getBottom(), false));
            g.fillRoundedRectangle (holder, 12.0f);
            auto card = holder.reduced (14);
            g.setColour (col::card); g.fillRoundedRectangle (card, 4.0f);
            for (auto c : { holder.getTopLeft() + juce::Point<float> (7, 7), holder.getTopRight() + juce::Point<float> (-7, 7),
                            holder.getBottomLeft() + juce::Point<float> (7, -7), holder.getBottomRight() + juce::Point<float> (-7, -7) })
            { g.setColour (juce::Colour (0xffB8B6B0)); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (c)); }

            auto r = card.reduced (36, 28);
            g.setColour (col::legend); g.setFont (assets.font (34.0f, true).withExtraKerningFactor (0.12f));
            g.drawText (about::title(), r.removeFromTop (44), juce::Justification::centredLeft, false);
            drawLabel (g, assets, "X  " + juce::String (JucePlugin_VersionString) + "   /   R4N", r.removeFromTop (20), col::legendSoft, 11.0f);
            r.removeFromTop (8);
            g.setColour (col::legend); g.fillRect (r.removeFromTop (2.0f)); r.removeFromTop (16);
            g.setColour (col::legend); g.setFont (assets.font (14.0f, false));
            g.drawFittedText (about::overview(), r.removeFromTop (124).toNearestInt(), juce::Justification::topLeft, 8, 1.0f);
            r.removeFromTop (14);
            drawLabel (g, assets, "SPECIFICATIONS", r.removeFromTop (18), col::legend, 11.0f);
            g.setColour (col::legendSoft); g.fillRect (r.removeFromTop (1.0f)); r.removeFromTop (8);
            for (const auto& [k, v] : about::specs())
            {
                auto row = r.removeFromTop (24);
                drawLabel (g, assets, k, row.removeFromLeft (150), col::legend, 11.0f);
                g.setColour (col::legend); g.setFont (assets.font (12.5f, false));
                g.drawText (v, row, juce::Justification::centredLeft, true);
            }
            drawLabel (g, assets, "CLICK ANYWHERE TO CLOSE", card.removeFromBottom (30).reduced (36, 0), col::legendSoft, 9.5f,
                       juce::Justification::centredRight);
        }
        const Assets& assets;
    };

    //--------------------------------------------------------------------------
    // the faceplate: everything here is in panel px
    class Face final : public juce::Component
    {
    public:
        // 0.5.2 centre plate (panel px): the dome, the two CRTs and the five section keys of the 0.3.1 render are covered by
        // a plain plate carrying the V-FLUX tube, WIDTH / WIDTH CUTOFF and the ADVANCED key; the five section keys and the
        // wave / spectrum views live in the ADVANCED drawer (U2 / U6, diagnostics kept until the owner approves the tube)
        static juce::Rectangle<float> plate() { return { 346, 160, 876, 792 }; }
        static juce::Rectangle<int> tubeArea() { return { 404, 226, 760, 196 }; }
        static juce::Point<float> widthC() { return { 604, 588 }; }
        static juce::Point<float> cutC() { return { 964, 588 }; }
        static constexpr float widthR = 54, cutR = 44;
        static juce::Rectangle<float> widthWin() { return juce::Rectangle<float> (128, 36).withCentre (widthC().translated (0, 92)); }
        static juce::Rectangle<float> cutWin() { return juce::Rectangle<float> (128, 36).withCentre (cutC().translated (0, 92)); }
        static juce::Rectangle<float> advKey() { return { 700, 884, 168, 44 }; }
        static juce::Rectangle<float> drawer() { return { 372, 724, 824, 140 }; }
        static juce::Rectangle<float> drawerKey (int i) { return { 392.0f + (float) i * 76.0f, 752.0f, 64.0f, 44.0f }; }
        static juce::Rectangle<int> drawerScope (int i) { return { 790 + i * 204, 740, 190, 108 }; }

        explicit Face (Root& r)
            : root (r), proc (r.proc), assets (r.assets), browser (assets, proc),
              tube (proc.tap), scope (proc.tap), spectrum (proc.tap),
              tune (assets, *proc.state.getParameter ("g_tune")), entry (assets)
        {
            setPaintingIsUnclipped (true);
            addAndMakeVisible (browser);
            addAndMakeVisible (tube);
            scope.round = spectrum.round = false;
            addChildComponent (scope);
            addChildComponent (spectrum);
            addAndMakeVisible (tune);
            tune.onValueChange = [this] { repaint (L::note.toNearestInt()); };
            tune.openEntry = [this] { beginEntry (L::tune.reduced (6, 10), juce::String (tune.hz(), 2), [this] (const juce::String& t) { return tune.commitText (t); }); };

            const char* ids[3] = { "m_weight", "m_bite", "m_motion" };
            for (int i = 0; i < 3; ++i)
            {
                auto k = std::make_unique<MacroKnob> (assets, L::macroR);
                k->onDragStart = [this, i] { selectMacro (i); };
                k->onValueChange = [this, i] { repaint (L::macroWin (i)); };
                addAndMakeVisible (*k);
                attach[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[i], *k);
                macros[(size_t) i] = std::move (k);
            }
            const char* smallIds[2] = { "vt_rel12", "out_gain" };
            for (int i = 0; i < 2; ++i)
            {
                auto k = std::make_unique<MacroKnob> (assets, L::smallR);
                auto* raw = k.get();
                k->onValueChange = [this, i, raw] { if (raw->isMouseButtonDown()) showOnCard (i); };   // only while the player turns it
                addAndMakeVisible (*k);
                smallAttach[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, smallIds[i], *k);
                if (auto* prm = proc.state.getParameter (smallIds[i])) k->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
                small[(size_t) i] = std::move (k);
            }
            small[0]->onRightClick = [this] { releaseMenu(); };
            // WIDTH / WIDTH CUTOFF (E11): performance-size knobs on the centre plate, with readouts
            const char* wIds[2] = { "x_width", "x_width_fc" };
            for (int i = 0; i < 2; ++i)
            {
                auto k = std::make_unique<PerfKnob> (i == 0 ? widthR : cutR);
                k->onValueChange = [this, i] { repaint ((i == 0 ? widthWin() : cutWin()).toNearestInt().expanded (4)); };
                addAndMakeVisible (*k);
                wAttach[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, wIds[i], *k);
                if (auto* prm = proc.state.getParameter (wIds[i])) k->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
                k->onRightClick = [this, i]
                {
                    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (i == 0 ? "x_width" : "x_width_fc"));
                    const float lo = prm->getNormalisableRange().start, hi = prm->getNormalisableRange().end;
                    beginEntry ((i == 0 ? widthWin() : cutWin()).toNearestInt(), juce::String (prm->convertFrom0to1 (prm->getValue()), 0),
                                [prm, lo, hi, i] (const juce::String& t)
                                {
                                    const auto v = parseTypedNumber (t);
                                    if (! v || *v < lo || *v > hi) return juce::String (i == 0 ? "WIDTH 0 - 100 %" : "CUTOFF 80 - 1200 HZ");
                                    prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) *v)); prm->endChangeGesture();
                                    return juce::String();
                                });
                };
                wKnobs[(size_t) i] = std::move (k);
            }
            entry.onError = [this] (const juce::String& e) { entryError = e; entryErrorUntil = juce::Time::getMillisecondCounterHiRes() + 2500.0; repaint(); };
            addChildComponent (entry);
            powerChanged();
        }

        ~Face() override { detail.reset(); }

        void resized() override
        {
            browser.setBounds (PresetBrowser::area());
            tube.setBounds (tubeArea());
            scope.setBounds (drawerScope (0));
            spectrum.setBounds (drawerScope (1));
            tune.setBounds (L::tune);
            for (int i = 0; i < 3; ++i)
                macros[(size_t) i]->setBounds (juce::Rectangle<float> (L::macroR * 3, L::macroR * 3).withCentre ({ L::macroX, L::macroY[(size_t) i] }).toNearestInt());
            small[0]->setBounds (juce::Rectangle<float> (L::smallR * 3, L::smallR * 3).withCentre (L::rel).toNearestInt());
            small[1]->setBounds (juce::Rectangle<float> (L::smallR * 3, L::smallR * 3).withCentre (L::out).toNearestInt());
            wKnobs[0]->setBounds (juce::Rectangle<float> (widthR * 3, widthR * 3).withCentre (widthC()).toNearestInt());
            wKnobs[1]->setBounds (juce::Rectangle<float> (cutR * 3, cutR * 3).withCentre (cutC()).toNearestInt());
            if (detail != nullptr) detail->setBounds (L::detail.withHeight (juce::jlimit (240, L::detail.getHeight(), detail->contentHeight())));
        }

        void powerChanged()
        {
            const bool on = proc.isPowered();
            tube.lit = scope.lit = spectrum.lit = tune.lit = on;
            for (auto& k : wKnobs) k->lit = on;
            browser.setLit (on);
            if (! on) { vu = 0.0f; }
            repaint();
        }

        void openSection (int s)
        {
            detail.reset();
            activeSection = s;
            if (s >= 0)
            {
                detail = std::make_unique<DetailPanel> (assets, proc.state, s, std::strcmp (releaseId, "sc_release") == 0 ? "vt_rel12" : releaseId);
                detail->onClose = [safe = juce::Component::SafePointer<Face> (this)]
                {
                    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->openSection (-1); });
                };
                detail->onSourceChanged = [safe = juce::Component::SafePointer<Face> (this), s]   // page follows the selected source
                {
                    juce::MessageManager::callAsync ([safe, s] { if (safe != nullptr && safe->activeSection == s) safe->openSection (s); });
                };
                addAndMakeVisible (*detail);
                detail->setBounds (L::detail);
                detail->setBounds (L::detail.withHeight (juce::jlimit (240, L::detail.getHeight(), detail->contentHeight())));   // fit its page
            }
            repaint();
        }

        void setAdvanced (bool open)
        {
            advancedOpen = open;
            scope.setVisible (open); spectrum.setVisible (open);
            if (! open && activeSection >= 0) openSection (-1);
            repaint (drawer().getUnion (advKey()).expanded (24).toNearestInt());
        }

        void tick (double dt)
        {
            const bool on = proc.isPowered();
            bindRelease();
            browser.tick();
            if (detail == nullptr) tube.advance (dt);
            if (on && advancedOpen) { scope.advance(); spectrum.advance(); }
            // VU ballistics: ~300 ms integration; 0 VU = -18 dBFS
            const float pk = juce::jmax (proc.tap.peakL.load(), proc.tap.peakR.load());
            const float target = on ? juce::Decibels::decibelsToGain (juce::Decibels::gainToDecibels (pk, -80.0f) + 18.0f) : 0.0f;
            vu += (target - vu) * (float) juce::jmin (1.0, dt / 0.30);
            repaint (L::vu);
            const int note = proc.tap.note.load();
            if (note != shownNote) { shownNote = note; repaint (L::note); }
            const int epoch = proc.presetEpoch.load();
            if (epoch != lastEpoch)
            {
                lastEpoch = epoch;
                maps = proc.macroMaps();
                for (int i = 0; i < 3; ++i) macros[(size_t) i]->setDoubleClickReturnValue (true, proc.macroDefault (i));   // = the preset's own setting
                browser.refresh();
                repaint();
            }
            if (cardUntil > 0 && juce::Time::getMillisecondCounterHiRes() > cardUntil) { cardUntil = 0; cardKnob = -1; repaint (L::map); }
            if (entryErrorUntil > 0 && juce::Time::getMillisecondCounterHiRes() > entryErrorUntil) { entryErrorUntil = 0; entryError.clear(); repaint(); }
        }

        void paint (juce::Graphics& g) override
        {
            const bool on = proc.isPowered();
            drawPlate (g, on);
            // ---- readouts behind smoked glass
            if (on)
            {
                const auto& h = L::header.toFloat();
                const auto cat = currentCategory();
                float tagW = 0;
                if (cat.isNotEmpty())
                {
                    const auto f = assets.font (12.0f, true).withExtraKerningFactor (0.1f);
                    tagW = juce::GlyphArrangement::getStringWidth (f, cat) + 18.0f;
                    const auto tag = juce::Rectangle<float> (h.getRight() - 14 - tagW, h.getCentreY() - 12, tagW, 24);
                    g.setColour (col::amber.withAlpha (0.2f)); g.drawRoundedRectangle (tag.expanded (1), 3.0f, 3.0f);
                    g.setColour (col::amber); g.drawRoundedRectangle (tag, 3.0f, 1.6f);
                    drawAmber (g, cat, tag, f, col::amber, juce::Justification::centred);
                }
                drawAmber (g, proc.currentPresetName().toUpperCase(), h.withTrimmedLeft (16).withTrimmedRight (tagW + 28),
                           assets.font (28.0f, true).withExtraKerningFactor (0.03f));
                const auto& n = L::note.toFloat();
                drawAmber (g, noteName (shownNote), n.withTrimmedLeft (12).withTrimmedBottom (4), assets.font (27.0f, true));
                drawAmber (g, shownNote < 0 ? juce::String ("--- HZ") : juce::String (noteHz (shownNote), 1) + " HZ",
                           n.withTrimmedRight (8).withTrimmedBottom (8), assets.font (10.5f, false), col::amberDim, juce::Justification::bottomRight);
                for (int i = 0; i < 3; ++i)
                    drawAmber (g, juce::String (juce::roundToInt (macros[(size_t) i]->getValue())) + " %", L::macroWin (i).toFloat().withTrimmedRight (12),
                               assets.font (23.0f, true), col::amber, juce::Justification::centredRight);
            }
            // ---- MONO / POLY toggle
            if (voiceMode() == 1 && assets.voicePoly().isValid()) g.drawImage (assets.voicePoly().img, skin::fromWindow (assets.voicePoly().rect));
            // ---- VU meter: backlight + needle (the needle floats above the printed card)
            drawVu (g, on);
            // ---- printed macro card
            drawCard (g);
            if (entryError.isNotEmpty())
            {
                const auto r = entry.isVisible() ? entry.getBounds().toFloat().translated (0, entry.getHeight() + 4.0f).withHeight (18) : L::map.toFloat().withHeight (18);
                g.setColour (col::readoutBlack); g.fillRoundedRectangle (r.expanded (40, 2), 3.0f);
                drawAmber (g, entryError, r.expanded (40, 0), assets.font (10.5f, true), col::select, juce::Justification::centred);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto p = e.position;
            if (L::logo.toFloat().contains (p)) { root.toggleAbout(); return; }
            if (advKey().contains (p)) { setAdvanced (! advancedOpen); return; }
            if (advancedOpen)
                for (int i = 0; i < 5; ++i)
                    if (drawerKey (i).expanded (4).contains (p)) { openSection (activeSection == i ? -1 : i); return; }
            if (L::voiceToggle().contains (p))
            {
                if (auto* prm = proc.state.getParameter ("v_mode"))
                {
                    prm->beginChangeGesture();
                    prm->setValueNotifyingHost (voiceMode() == 1 ? 0.0f : 1.0f);
                    prm->endChangeGesture();
                }
                repaint (L::voiceToggle().expanded (20).toNearestInt());
            }
        }

        // ---- test hooks
        TuneControl& tuneControl() { return tune; }
        ValueEntry& valueEntry() { return entry; }
        PresetBrowser& presetBrowser() { return browser; }
        TubeView& tubeView() { return tube; }
        bool advanced() const { return advancedOpen; }

    private:
        void selectMacro (int i) { selMacro = i; cardKnob = -1; repaint (L::map); }
        void showOnCard (int knob) { cardKnob = knob; cardUntil = juce::Time::getMillisecondCounterHiRes() + 1500.0; repaint (L::map); }
        int voiceMode() const { auto* v = proc.state.getRawParameterValue ("v_mode"); return v != nullptr ? juce::roundToInt (v->load()) : 0; }
        double noteHz (int n) const
        {
            auto* t = proc.state.getRawParameterValue ("g_tune");
            return (t != nullptr ? t->load() : 440.0f) * std::pow (2.0, (n - 69) / 12.0);
        }
        juce::String currentCategory() const
        {
            const int idx = proc.currentFactoryIndex();
            return juce::isPositiveAndBelow (idx, (int) proc.factoryPresets().size()) ? juce::String (proc.factoryPresets()[(size_t) idx].category) : juce::String ("USER");
        }
        static juce::String formatMs (double v)
        {
            if (v >= 10000.0) return juce::String (v / 1000.0, 1) + " S";
            if (v >= 1000.0) return juce::String (v / 1000.0, 2) + " S";
            if (v < 10.0) return juce::String (v, 1) + " MS";
            return juce::String (juce::roundToInt (v)) + " MS";
        }

        void beginEntry (juce::Rectangle<int> r, const juce::String& text, std::function<juce::String (const juce::String&)> apply)
        {
            entryError.clear();
            entry.apply = std::move (apply);
            entry.begin (r, text);
        }

        void releaseMenu()
        {
            juce::PopupMenu m;
            const bool legacy = std::strcmp (releaseId, "vt_release") == 0;
            m.addSectionHeader (legacy ? "RELEASE  (0.5.1 PROJECT LANE, 10 MS - 3 S)" : "RELEASE");
            m.addItem (1, "Enter value...");
            m.addItem (2, "Default");
            if (legacy) m.addItem (3, "Use the 12 s Release (moves the value, one undo step)");
            juce::Component::SafePointer<Face> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (small[0].get()), [safe] (int r)
            {
                if (safe == nullptr || r == 0) return;
                auto* prm = dynamic_cast<juce::RangedAudioParameter*> (safe->proc.state.getParameter (safe->releaseId));
                if (prm == nullptr) return;
                if (r == 2) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture(); }
                if (r == 3) safe->proc.adoptModernRelease();
                if (r == 1)
                {
                    const float lo = prm->getNormalisableRange().start, hi = prm->getNormalisableRange().end;
                    safe->beginEntry (L::map.reduced (20, 24).withTrimmedLeft (120), juce::String (prm->convertFrom0to1 (prm->getValue()), 1),
                                      [prm, lo, hi] (const juce::String& t)
                                      {
                                          const auto v = parseTypedNumber (t, 1000.0);   // "1.5 s" = 1500 ms
                                          if (! v || *v < lo || *v > hi) return "RELEASE " + juce::String (lo, 0) + " - " + juce::String (hi, 0) + " MS";
                                          prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) *v)); prm->endChangeGesture();
                                          return juce::String();
                                      });
                }
            });
        }

        void drawPlate (juce::Graphics& g, bool on)
        {
            const auto pl = plate();
            // the plain centre plate (warm ivory, sampled from the render) with a shallow bevel and a fine grain
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffE3D9CF), pl.getX(), pl.getY(), juce::Colour (0xffD8CEC4), pl.getX(), pl.getBottom(), false));
            g.fillRoundedRectangle (pl, 6.0f);
            if (! grain.isValid())
            {
                grain = juce::Image (juce::Image::ARGB, 256, 256, true);
                juce::Random rng (52);
                for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x)
                {
                    const float v = rng.nextFloat();
                    grain.setPixelAt (x, y, (v > 0.5f ? juce::Colours::white : juce::Colours::black).withAlpha (0.018f + 0.02f * std::abs (v - 0.5f)));
                }
            }
            g.saveState();
            g.reduceClipRegion (pl.toNearestInt());
            g.setTiledImageFill (grain, 0, 0, 1.0f);
            g.fillRect (pl);
            g.restoreState();
            g.setColour (juce::Colours::white.withAlpha (0.45f)); g.drawLine (pl.getX() + 6, pl.getY() + 1, pl.getRight() - 6, pl.getY() + 1, 1.2f);
            g.setColour (juce::Colours::black.withAlpha (0.18f)); g.drawRoundedRectangle (pl, 6.0f, 1.4f);
            // legends, engraved in the plate ink (amber stays for readouts, orange-red for selection)
            drawLabel (g, assets, "V - F L U X", juce::Rectangle<float> (0, 0, 300, 18).withCentre ({ 784, 436 }), col::legend, 11.0f, juce::Justification::centred);
            drawLabel (g, assets, "WIDTH", juce::Rectangle<float> (0, 0, 200, 18).withCentre (widthC().translated (0, -widthR * 1.55f)), col::legend, 12.0f, juce::Justification::centred);
            drawLabel (g, assets, "WIDTH CUTOFF", juce::Rectangle<float> (0, 0, 220, 18).withCentre (cutC().translated (0, -widthR * 1.55f)), col::legend, 12.0f, juce::Justification::centred);
            // the pair is one stereo group: a printed bracket with the rule it follows
            g.setColour (col::legendSoft);
            const float yb = widthC().y;
            g.drawLine (widthC().x + widthR * 1.55f, yb, cutC().x - cutR * 1.75f, yb, 1.0f);
            drawLabel (g, assets, "MONO BELOW", juce::Rectangle<float> (0, 0, 180, 14).withCentre ({ 784, yb - 12 }), col::legendSoft, 9.0f, juce::Justification::centred);
            drawLabel (g, assets, "THE CUTOFF", juce::Rectangle<float> (0, 0, 180, 14).withCentre ({ 784, yb + 12 }), col::legendSoft, 9.0f, juce::Justification::centred);
            // readout windows (readout black, amber text)
            for (int i = 0; i < 2; ++i)
            {
                const auto w = i == 0 ? widthWin() : cutWin();
                g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (w.expanded (3).translated (0, 1), 4.0f, 1.0f);
                g.setColour (col::readoutBlack); g.fillRoundedRectangle (w, 3.0f);
                g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (w, 3.0f, 1.2f);
                if (on)
                {
                    const double v = wKnobs[(size_t) i]->getValue();
                    drawAmber (g, i == 0 ? juce::String (juce::roundToInt (v)) + " %" : juce::String (juce::roundToInt (v)) + " HZ", w.withTrimmedRight (10),
                               assets.font (21.0f, true), col::amber, juce::Justification::centredRight);
                }
            }
            // ADVANCED key (cream key with a lamp) and its drawer
            const auto k = advKey().translated (0, advancedOpen ? 1.5f : 0.0f);
            if (! advancedOpen) { g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (k.translated (0, 3), 3.0f); }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffF1EADA), k.getX(), k.getY(), juce::Colour (0xffDCD2BE), k.getX(), k.getBottom(), false));
            g.fillRoundedRectangle (k, 3.0f);
            g.setColour (juce::Colour (0xff8E897E)); g.drawRoundedRectangle (k, 3.0f, 1.0f);
            drawLabel (g, assets, "ADVANCED", k, col::legend, 11.5f, juce::Justification::centred);
            const juce::Point<float> lamp { k.getCentreX(), k.getY() - 12 };
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (lamp));
            if (on && advancedOpen)
            {
                g.setColour (col::select.withAlpha (0.3f)); g.fillEllipse (juce::Rectangle<float> (16, 16).withCentre (lamp));
                g.setColour (col::select); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (lamp));
            }
            if (! advancedOpen) return;
            const auto d = drawer();
            g.setColour (juce::Colours::black.withAlpha (0.20f)); g.fillRoundedRectangle (d.translated (0, 4), 6.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffCFC4B8), d.getX(), d.getY(), juce::Colour (0xffE0D6CB), d.getX(), d.getBottom(), false));
            g.fillRoundedRectangle (d, 6.0f);
            g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawRoundedRectangle (d, 6.0f, 1.2f);
            static const juce::uint32 keyCol[5] = { 0xffEAE2C8, 0xff3FA096, 0xff5C8DC8, 0xff2E6D50, 0xffC8413A };
            const auto names = DetailPanel::sectionNames();
            for (int i = 0; i < 5; ++i)
            {
                const bool down = activeSection == i;
                const auto r = drawerKey (i).translated (0, down ? 1.5f : 0.0f);
                if (! down) { g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (r.translated (0, 3), 3.0f); }
                g.setColour (juce::Colour (keyCol[i]).darker (down ? 0.15f : 0.0f)); g.fillRoundedRectangle (r, 3.0f);
                g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
                drawLabel (g, assets, names[i], juce::Rectangle<float> (r.getX() - 8, r.getBottom() + 6, r.getWidth() + 16, 14), col::legend, 9.5f, juce::Justification::centred);
                if (down && on)
                {
                    const juce::Point<float> lp { r.getCentreX(), r.getY() - 9 };
                    g.setColour (col::select.withAlpha (0.3f)); g.fillEllipse (juce::Rectangle<float> (14, 14).withCentre (lp));
                    g.setColour (col::select); g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre (lp));
                }
            }
            for (int i = 0; i < 2; ++i)
            {
                const auto w = drawerScope (i).toFloat();
                g.setColour (juce::Colour (0xff07100B)); g.fillRoundedRectangle (w, 4.0f);
                g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (w, 4.0f, 1.5f);
                drawLabel (g, assets, i == 0 ? "WAVE" : "SPECTRUM", juce::Rectangle<float> (w.getX() + 6, w.getY() + 4, 120, 12), col::phosphor.withAlpha (0.5f), 8.5f);
            }
        }

        void drawVu (juce::Graphics& g, bool on)
        {
            const auto dial = L::vu.toFloat().reduced (15);
            if (! on) { g.setColour (juce::Colours::black.withAlpha (0.42f)); g.fillRoundedRectangle (dial, 4.0f); }   // backlight off
            const float a = juce::degreesToRadians (L::vuAngleDeg (vu));
            const juce::Point<float> d (std::cos (a), -std::sin (a));
            const auto p0 = skin::lift (L::vuPivot + d * 52.0f, skin::vuNeedle), p1 = skin::lift (L::vuPivot + d * 114.0f, skin::vuNeedle);
            g.saveState();
            g.reduceClipRegion (dial.toNearestInt());
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.drawLine (p0.x + 2.0f, p0.y + 2.5f, p1.x + 2.0f, p1.y + 2.5f, 1.8f);   // shadow on the card
            g.setColour (juce::Colour (0xff1B1A18));
            g.drawLine ({ p0, p1 }, 1.7f);
            g.restoreState();
        }

        // The faceplate RELEASE knob drives the selected engine's release: SCME sc_release; VANTA the 12 s Release (vt_rel12),
        // or, in a 0.5.1 project that still runs on its recorded lane, vt_release (0.5.2, D-045). Message thread only. The
        // attachment is replaced only while no gesture is open on the knob, so a host never sees a begin without its end.
        void bindRelease()
        {
            const bool scme = std::lround (proc.state.getRawParameterValue ("x_engine")->load()) == 1;
            const char* id = scme ? "sc_release" : proc.releaseIsLegacy() ? "vt_release" : "vt_rel12";
            if (std::strcmp (releaseId, id) == 0 || small[0] == nullptr || small[0]->isMouseButtonDown()) return;
            smallAttach[0].reset();   // destroyed before the new one: no two attachments on one slider
            smallAttach[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, *small[0]);
            if (auto* prm = proc.state.getParameter (id)) small[0]->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
            releaseId = id;
            if (detail != nullptr && activeSection == 3) openSection (3);   // the VOICE page shows the same lane
        }
    public:
        const char* releaseParamId() const noexcept { return releaseId; }   // test hook
    private:

        void drawCard (juce::Graphics& g)
        {
            const auto card = L::map.toFloat().reduced (16, 8);
            const auto ink = col::legend;
            if (cardKnob >= 0)   // a rotary was just moved: the card shows its value
            {
                const bool rel = cardKnob == 0;
                const double v = small[(size_t) cardKnob]->getValue();
                const bool legacy = rel && std::strcmp (releaseId, "vt_release") == 0;
                drawLabel (g, assets, rel ? (legacy ? "RELEASE  (0.5.1 LANE)" : "RELEASE") : "OUTPUT", card.withHeight (22), ink, 11.0f);
                g.setColour (ink); g.setFont (assets.font (24.0f, true));
                g.drawText (rel ? formatMs (v) : (v >= 0 ? "+" : "") + juce::String (v, 1) + " DB",
                            card.withTrimmedTop (20), juce::Justification::centredLeft, false);
                return;
            }
            static const char* mn[3] = { "WEIGHT", "BITE", "MOTION" };
            drawLabel (g, assets, juce::String (mn[selMacro]) + "  CONTROLS", card.withHeight (20), ink, 10.5f);
            int k = 0;
            for (const auto& s : maps[(size_t) selMacro])
            {
                if (s.target == xe::Target::none) continue;
                const auto row = juce::Rectangle<float> (card.getX(), card.getY() + 22.0f + (float) k * 21.0f, card.getWidth(), 20);
                g.setColour (ink); g.setFont (assets.font (12.0f, false));
                g.drawText (targetName (s.target), row, juce::Justification::centredLeft, false);
                g.drawText (targetRange (s), row, juce::Justification::centredRight, false);
                if (++k == 2) break;
            }
            if (k == 0)
            {
                g.setColour (col::legendSoft); g.setFont (assets.font (11.5f, false));
                g.drawText ("NO MAPPING IN THIS PRESET", card.withTrimmedTop (24).withHeight (20), juce::Justification::centredLeft, false);
            }
        }

        Root& root;
        XAudioProcessor& proc;
        const Assets& assets;
        PresetBrowser browser;
        TubeView tube;
        ScopeView scope;
        SpectrumView spectrum;
        TuneControl tune;
        ValueEntry entry;
        std::array<std::unique_ptr<MacroKnob>, 3> macros;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> attach;
        std::array<std::unique_ptr<MacroKnob>, 2> small;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 2> smallAttach;
        std::array<std::unique_ptr<PerfKnob>, 2> wKnobs;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 2> wAttach;
        std::unique_ptr<DetailPanel> detail;
        std::array<xe::MacroMap, 3> maps {};
        juce::Image grain;
        juce::String entryError;
        double entryErrorUntil = 0;
        float vu = 0.0f;
        int shownNote = -2, lastEpoch = -1, activeSection = -1, selMacro = 0, cardKnob = -1;
        bool advancedOpen = false;
        double cardUntil = 0;
        const char* releaseId = "vt_rel12";
    };

    XAudioProcessor& proc;
    const Assets& assets;
    Face face;
    juce::Image cache;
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
void XEditor::setPowerForTest (bool on) { root->setPower (on); }
void XEditor::openAboutForTest() { root->toggleAbout(); }
juce::String XEditor::releaseParamForTest() const { return root->releaseParamId(); }
ui::TuneControl& XEditor::tuneForTest() { return root->faceForTest().tuneControl(); }
ui::ValueEntry& XEditor::entryForTest() { return root->faceForTest().valueEntry(); }
ui::PresetBrowser& XEditor::browserForTest() { return root->faceForTest().presetBrowser(); }
ui::TubeView& XEditor::tubeForTest() { return root->faceForTest().tubeView(); }
void XEditor::setAdvancedForTest (bool open) { root->faceForTest().setAdvanced (open); }
bool XEditor::advancedForTest() const { return root->faceForTest().advanced(); }
