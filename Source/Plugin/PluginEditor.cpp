#include "PluginEditor.h"
#include "../UI/VantaAbout.h"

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
// A4 TUNE window: drag up/down (Shift = fine), double-click = 440 Hz. Project setting, presets never change it.
class TuneReadout final : public juce::Slider
{
public:
    explicit TuneReadout (const Assets& a) : assets (a)
    {
        setSliderStyle (juce::Slider::LinearBarVertical);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        configureDrag (*this, 800);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    bool lit = true;
    void paint (juce::Graphics& g) override
    {
        if (! lit) return;
        const auto b = getLocalBounds().toFloat();
        drawAmber (g, juce::String (getValue(), 1), b.withTrimmedLeft (12).withTrimmedBottom (4), assets.font (27.0f, true));
        drawAmber (g, "HZ", b.withTrimmedRight (10).withTrimmedBottom (8), assets.font (11.0f, false), col::amberDim,
                   juce::Justification::bottomRight);
    }
private:
    const Assets& assets;
};

// the V-FLUX dome glass: what the glass reflects, rendered once (vflux_glass.png), laid over the live liquid
struct GlassOverlay final : juce::Component
{
    explicit GlassOverlay (const juce::Image& i) : img (i) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { if (img.isValid()) g.drawImage (img, getLocalBounds().toFloat()); }
    const juce::Image& img;
};

//==============================================================================
class XEditor::Root final : public juce::Component
{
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
        explicit Face (Root& r)
            : root (r), proc (r.proc), assets (r.assets), browser (assets, proc),
              liquid (assets, proc.tap, proc.state.getRawParameterValue ("m_motion")), glass (assets.glassOverlay()),
              scope (proc.tap), spectrum (proc.tap), tune (assets)
        {
            setPaintingIsUnclipped (true);
            addAndMakeVisible (browser);
            addAndMakeVisible (liquid);
            addAndMakeVisible (glass);
            addAndMakeVisible (scope);
            addAndMakeVisible (spectrum);
            addAndMakeVisible (tune);
            tuneAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, "g_tune", tune);
            tune.setDoubleClickReturnValue (true, 440.0);
            tune.onValueChange = [this] { repaint (L::note.toNearestInt()); };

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
            const char* smallIds[2] = { "vt_release", "out_gain" };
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
            powerChanged();
        }

        ~Face() override { detail.reset(); }

        void resized() override
        {
            browser.setBounds (PresetBrowser::area());
            auto square = [] (juce::Point<float> c, float r, int plane)
            {
                const auto cc = skin::lift (c, plane);
                const float rr = r * skin::plane (plane).scale / skin::plane (skin::panel).scale;
                return juce::Rectangle<float> (rr * 2, rr * 2).withCentre (cc).toNearestInt();
            };
            liquid.setBounds (square (L::dome, L::liquidR, skin::liquid));
            glass.setBounds (skin::fromWindow (skin::glassOverlay()).toNearestInt());
            scope.setBounds (square (L::crt1, L::crtR, skin::crt));
            spectrum.setBounds (square (L::crt2, L::crtR, skin::crt));
            tune.setBounds (L::tune);
            for (int i = 0; i < 3; ++i)
                macros[(size_t) i]->setBounds (juce::Rectangle<float> (L::macroR * 3, L::macroR * 3).withCentre ({ L::macroX, L::macroY[(size_t) i] }).toNearestInt());
            small[0]->setBounds (juce::Rectangle<float> (L::smallR * 3, L::smallR * 3).withCentre (L::rel).toNearestInt());
            small[1]->setBounds (juce::Rectangle<float> (L::smallR * 3, L::smallR * 3).withCentre (L::out).toNearestInt());
            if (detail != nullptr) detail->setBounds (L::detail.withHeight (juce::jlimit (240, L::detail.getHeight(), detail->contentHeight())));
        }

        void powerChanged()
        {
            const bool on = proc.isPowered();
            liquid.lit = scope.lit = spectrum.lit = tune.lit = on;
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
                detail = std::make_unique<DetailPanel> (assets, proc.state, s);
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

        void tick (double dt)
        {
            const bool on = proc.isPowered();
            bindRelease();
            if (detail == nullptr) liquid.advance (dt);
            if (on) { scope.advance(); spectrum.advance(); }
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
        }

        void paint (juce::Graphics& g) override
        {
            const bool on = proc.isPowered();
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
            // ---- section keys: pressed key (crop of the "down" render) + its lamp
            if (activeSection >= 0)
            {
                const auto& c = assets.keyDown (activeSection);
                if (c.isValid()) g.drawImage (c.img, skin::fromWindow (c.rect));
                if (on)
                {
                    const auto lp = skin::lift (L::sectionLamp (activeSection), skin::panel);
                    g.setColour (col::amber.withAlpha (0.25f)); g.fillEllipse (juce::Rectangle<float> (16, 16).withCentre (lp));
                    g.setColour (juce::Colour (0xffFFD9A0)); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (lp));
                }
            }
            // ---- MONO / POLY toggle
            if (voiceMode() == 1 && assets.voicePoly().isValid()) g.drawImage (assets.voicePoly().img, skin::fromWindow (assets.voicePoly().rect));
            // ---- VU meter: backlight + needle (the needle floats above the printed card)
            drawVu (g, on);
            // ---- printed macro card
            drawCard (g);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto p = e.position;
            if (L::logo.toFloat().contains (p)) { root.toggleAbout(); return; }
            for (int i = 0; i < 5; ++i)
                if (L::sectionKey (i).expanded (4).contains (p)) { openSection (activeSection == i ? -1 : i); return; }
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

        // 0.5.0: the faceplate RELEASE knob drives the selected engine's release (VANTA vt_release, SCME sc_release).
        // Message thread only. The attachment is replaced only while no gesture is open on the knob, so a host never
        // sees a begin without its end or a gesture on the wrong parameter.
        void bindRelease()
        {
            const bool scme = std::lround (proc.state.getRawParameterValue ("x_engine")->load()) == 1;
            const char* id = scme ? "sc_release" : "vt_release";
            if (releaseId == id || small[0] == nullptr || small[0]->isMouseButtonDown()) return;
            smallAttach[0].reset();   // destroyed before the new one: no two attachments on one slider
            smallAttach[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, *small[0]);
            if (auto* prm = proc.state.getParameter (id)) small[0]->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
            releaseId = id;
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
                drawLabel (g, assets, rel ? "RELEASE" : "OUTPUT", card.withHeight (22), ink, 11.0f);
                g.setColour (ink); g.setFont (assets.font (24.0f, true));
                g.drawText (rel ? juce::String (juce::roundToInt (v)) + " MS" : (v >= 0 ? "+" : "") + juce::String (v, 1) + " DB",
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
        MembraneView liquid;
        GlassOverlay glass;
        ScopeView scope;
        SpectrumView spectrum;
        TuneReadout tune;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tuneAttach;
        std::array<std::unique_ptr<MacroKnob>, 3> macros;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> attach;
        std::array<std::unique_ptr<MacroKnob>, 2> small;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 2> smallAttach;
        std::unique_ptr<DetailPanel> detail;
        std::array<xe::MacroMap, 3> maps {};
        float vu = 0.0f;
        int shownNote = -2, lastEpoch = -1, activeSection = -1, selMacro = 0, cardKnob = -1;
        double cardUntil = 0;
        const char* releaseId = "vt_release";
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
