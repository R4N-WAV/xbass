// X 0.5.2 faceplate parts drawn natively on the rendered unit (owner feedback E6 / E8 / E11 / U2 / U3 / U6):
//   ValueEntry   typed values (Enter commits, Escape cancels, locale decimal comma accepted, range checked)
//   TuneControl  global A4 reference: click = tuning menu (after the double-click interval), double-click = exactly
//                440 Hz in one gesture, right-click = numeric entry, vertical drag still trims (Shift = fine)
//   PerfKnob     tactile performance knob: matte raised cap, knurled skirt, one high-contrast index, contact shadow
//   TubeView     V-FLUX as a stationary horizontal glass tube; the liquid inside is moved by the audio (level, transients
//                and the shape of the played cycle); it freezes exactly when the output is idle
// Message thread only. The audio thread is never touched: the tube reads the AnalysisTap ring like the other views.
#pragma once
#include "Widgets.h"
#include "../Plugin/AnalysisTap.h"
#include <optional>

namespace ui
{
// ---------------------------------------------------------------- number parsing for typed entry
// Accepts "442", "442.5", "442,5", "442 Hz", "1.5 s" (unitScale for a trailing s), "-3". Rejects anything else.
inline std::optional<double> parseTypedNumber (juce::String s, double secondsScale = 0.0)
{
    s = s.trim().toLowerCase().replaceCharacter (',', '.');
    double scale = 1.0;
    for (const char* u : { "hz", "ms", "%", "db" }) if (s.endsWith (u)) { s = s.dropLastCharacters ((int) std::strlen (u)).trim(); break; }
    if (secondsScale > 0.0 && s.endsWith ("s")) { s = s.dropLastCharacters (1).trim(); scale = secondsScale; }
    if (s.isEmpty()) return std::nullopt;
    const auto t = s.toStdString();
    char* end = nullptr;
    const double v = std::strtod (t.c_str(), &end);
    if (end == t.c_str() || *end != '\0' || ! std::isfinite (v)) return std::nullopt;
    return v * scale;
}

// ---------------------------------------------------------------- typed value entry over a readout
class ValueEntry final : public juce::TextEditor
{
public:
    explicit ValueEntry (const Assets& a)
    {
        setFont (a.font (20.0f, true));
        setJustification (juce::Justification::centredRight);
        setColour (juce::TextEditor::backgroundColourId, col::readoutBlack);
        setColour (juce::TextEditor::outlineColourId, col::select);
        setColour (juce::TextEditor::focusedOutlineColourId, col::select);
        setColour (juce::TextEditor::textColourId, col::amber);
        setColour (juce::TextEditor::highlightColourId, col::amberDim);
        setColour (juce::TextEditor::highlightedTextColourId, col::amber);
        setColour (juce::CaretComponent::caretColourId, col::amber);
        setIndents (6, 4);
        setVisible (false);
        setWantsKeyboardFocus (false);
    }
    // apply returns an error text (empty = accepted)
    std::function<juce::String (const juce::String&)> apply;
    std::function<void (const juce::String&)> onError;

    void begin (juce::Rectangle<int> r, const juce::String& text)
    {
        setBounds (r);
        setText (text, false);
        setVisible (true);
        toFront (false);
        setWantsKeyboardFocus (true);
        grabKeyboardFocus();
        selectAll();
    }
    void end() { setVisible (false); setWantsKeyboardFocus (false); giveAwayKeyboardFocus(); }
    bool commitForTest (const juce::String& t) { setText (t, false); return submit(); }

    void returnPressed() override { submit(); }
    void escapePressed() override { end(); }
    void focusLost (FocusChangeType t) override { juce::TextEditor::focusLost (t); if (isVisible()) end(); }

private:
    bool submit()
    {
        const auto err = apply ? apply (getText()) : juce::String();
        if (err.isEmpty()) { end(); return true; }
        if (onError) onError (err);
        selectAll();
        return false;
    }
};

// ---------------------------------------------------------------- global A4 reference (E8)
class TuneControl final : public juce::Component, private juce::Timer
{
public:
    TuneControl (const Assets& a, juce::RangedAudioParameter& p)
        : assets (a), param (p), attachment (p, [this] (float) { repaint(); if (onValueChange) onValueChange(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTitle ("A4 reference (Hz)");
        setDescription ("Click: tuning menu. Double-click: 440 Hz. Right-click: type a value.");
    }
    ~TuneControl() override { stopTimer(); }   // a pending menu never opens after the editor closed

    bool lit = true;
    std::function<void()> onValueChange;
    std::function<void()> openEntry;            // owner shows the ValueEntry over this readout
    static constexpr float kChoices[7] = { 415.0f, 432.0f, 440.0f, 441.0f, 442.0f, 443.0f, 444.0f };

    float hz() const { return param.convertFrom0to1 (param.getValue()); }
    void set (float v) { attachment.setValueAsCompleteGesture (juce::jlimit (minHz(), maxHz(), v)); }
    float minHz() const { return param.getNormalisableRange().start; }
    float maxHz() const { return param.getNormalisableRange().end; }
    juce::String commitText (const juce::String& t)   // typed entry
    {
        const auto v = parseTypedNumber (t);
        if (! v || *v < minHz() || *v > maxHz())
            return "A4 " + juce::String (minHz(), 1) + " - " + juce::String (maxHz(), 1) + " HZ";
        set ((float) *v);
        return {};
    }

    void paint (juce::Graphics& g) override
    {
        if (! lit) return;
        const auto b = getLocalBounds().toFloat();
        const float v = hz();
        drawAmber (g, juce::String (v, std::abs (v * 10.0f - std::round (v * 10.0f)) > 0.01f ? 2 : 1), b.withTrimmedLeft (12).withTrimmedBottom (4),
                   assets.font (27.0f, true));
        drawAmber (g, "HZ", b.withTrimmedRight (10).withTrimmedBottom (8), assets.font (11.0f, false), col::amberDim, juce::Justification::bottomRight);
        if (std::abs (v - 440.0f) > 1.0e-3f)   // off the default: a small orange-red lamp
        {
            g.setColour (col::select); g.fillEllipse (juce::Rectangle<float> (5, 5).withCentre ({ b.getRight() - 12.0f, b.getY() + 12.0f }));
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        stopTimer();
        menuPending = false;
        if (e.mods.isPopupMenu()) { rightGesture = true; if (openEntry) openEntry(); return; }
        rightGesture = false;
        dragging = false; startHz = hz(); downY = e.position.y;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (rightGesture) return;
        if (! dragging && std::abs (e.position.y - downY) < 4.0f) return;
        if (! dragging) { dragging = true; attachment.beginGesture(); }
        const float per = e.mods.isShiftDown() ? 0.01f : 0.1f;
        attachment.setValueAsPartOfGesture (juce::jlimit (minHz(), maxHz(), startHz + (downY - e.position.y) * per));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (rightGesture) { rightGesture = false; return; }
        if (dragging) { dragging = false; attachment.endGesture(); return; }
        if (e.getNumberOfClicks() == 1) click();   // a second click within the interval cancels it (mouseDoubleClick)
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        doubleClick();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::returnKey) { showMenu(); return true; }
        return false;
    }

    // gesture logic (also driven by the UI tests)
    void click() { menuPending = true; startTimer (juce::jmax (150, juce::MouseEvent::getDoubleClickTimeout())); }
    void doubleClick() { stopTimer(); menuPending = false; set (440.0f); }
    bool menuPendingForTest() const noexcept { return menuPending; }
    void fireTimerForTest() { if (menuPending) timerCallback(); }
    std::function<void()> onMenuShownForTest;

private:
    void timerCallback() override { stopTimer(); menuPending = false; showMenu(); }
    void showMenu()
    {
        if (onMenuShownForTest) { onMenuShownForTest(); return; }
        juce::PopupMenu m;
        m.addSectionHeader ("A4 REFERENCE");
        const float cur = hz();
        for (int i = 0; i < 7; ++i)
        {
            const float c = kChoices[i];
            if (c < minHz() || c > maxHz()) continue;
            m.addItem (i + 1, juce::String (c, 0) + " Hz" + (c == 440.0f ? "  (default)" : ""), true, std::abs (cur - c) < 1.0e-3f);
        }
        m.addSeparator();
        m.addItem (100, "Enter value...");
        juce::Component::SafePointer<TuneControl> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 100) { if (safe->openEntry) safe->openEntry(); return; }
            safe->set (kChoices[r - 1]);
        });
    }

    const Assets& assets;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    bool dragging = false, rightGesture = false, menuPending = false;
    float startHz = 440.0f, downY = 0.0f;
};

// ---------------------------------------------------------------- tactile performance knob (U3)
class PerfKnob final : public juce::Slider
{
public:
    PerfKnob (float radius) : r (radius)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        configureDrag (*this, 520);
        setPaintingIsUnclipped (true);
    }
    std::function<void()> onRightClick;
    bool lit = true;

    bool skin = false;   // the knob itself is in the 3D render (0.5.2): draw only the index, on the cap's depth plane

    void paint (juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float prop = (float) valueToProportionOfLength (getValue());
        auto pt = [&] (float ang, float rad) { return c + juce::Point<float> (std::cos (ang), std::sin (ang)) * rad; };
        if (skin)
        {
            const float a = knobAngle (prop), rc = r * 0.74f;
            const auto cf = getBounds().toFloat().getCentre();          // in the faceplate's coordinates
            const juce::Point<float> d (std::cos (a), std::sin (a));
            auto local = [&] (float rad) { return skin::lift (cf + d * rad, skin::capTop) - getPosition().toFloat(); };
            const juce::Line<float> ln (local (rc * 0.18f), local (rc * 0.95f));
            const float w = juce::jmax (2.4f, r * 0.06f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawLine (ln.getStartX() + 0.8f, ln.getStartY() + 1.0f, ln.getEndX() + 0.8f, ln.getEndY() + 1.0f, w + 0.6f);
            g.setColour (col::pointer);
            g.drawLine (ln, w);
            if (hasKeyboardFocus (false)) { g.setColour (col::select.withAlpha (0.7f)); g.drawEllipse (juce::Rectangle<float> (r * 2.2f, r * 2.2f).withCentre (c), 1.5f); }
            return;
        }
        // scale printed on the chassis
        for (int k = 0; k <= 20; ++k)
        {
            const float a = knobAngle ((float) k / 20.0f);
            const bool major = k % 5 == 0;
            g.setColour (col::legend.withAlpha (major ? 0.85f : 0.5f));
            g.drawLine ({ pt (a, r * 1.18f), pt (a, r * (major ? 1.36f : 1.28f)) }, major ? 1.6f : 1.0f);
        }
        // cast contact shadow (light from the top-left, as in the render)
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.07f));
            g.fillEllipse (juce::Rectangle<float> (r * 2.0f + (float) i * 3.0f, r * 2.0f + (float) i * 3.0f).withCentre (c.translated (r * 0.10f + (float) i, r * 0.16f + (float) i * 1.4f)));
        }
        // knurled skirt: dark side wall with radial grip ridges
        const auto skirt = juce::Rectangle<float> (r * 2, r * 2).withCentre (c);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3B342D), c.x - r, c.y - r, juce::Colour (0xff0D0B09), c.x + r, c.y + r, false));
        g.fillEllipse (skirt);
        const int ridges = juce::roundToInt (r * 1.15f);
        for (int k = 0; k < ridges; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / (float) ridges;
            const float lightness = 0.5f + 0.5f * std::cos (a + 2.3f);   // ridges facing the light catch it
            g.setColour (juce::Colour (0xff8A8075).withAlpha (0.10f + 0.35f * lightness));
            g.drawLine ({ pt (a, r * 0.80f), pt (a, r * 0.985f) }, 1.3f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (skirt, 1.2f);
        // raised matte cap
        const float rc = r * 0.74f;
        const auto cap = juce::Rectangle<float> (rc * 2, rc * 2).withCentre (c);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (cap.translated (0.8f, 1.6f));
        juce::ColourGradient cg (juce::Colour (0xff4A433C), c.x - rc * 0.7f, c.y - rc * 0.8f, juce::Colour (0xff181512), c.x + rc * 0.8f, c.y + rc, true);
        g.setGradientFill (cg); g.fillEllipse (cap);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawEllipse (cap.reduced (1.0f), 1.0f);
        // the index: one high-contrast line on the cap, aligned with the value
        const float a = knobAngle (prop);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawLine ({ pt (a, rc * 0.18f).translated (0.6f, 0.9f), pt (a, rc * 0.95f).translated (0.6f, 0.9f) }, juce::jmax (2.6f, r * 0.07f));
        g.setColour (col::ivory);
        g.drawLine ({ pt (a, rc * 0.18f), pt (a, rc * 0.95f) }, juce::jmax (2.4f, r * 0.06f));
        if (hasKeyboardFocus (false)) { g.setColour (col::select.withAlpha (0.7f)); g.drawEllipse (skirt.expanded (3.0f), 1.5f); }
    }
    bool hitTest (int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= r * 1.2f; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick) { rightGesture = true; onRightClick(); return; }
        rightGesture = false; juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! rightGesture) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (rightGesture) { rightGesture = false; return; } juce::Slider::mouseUp (e); }

private:
    float r;
    bool rightGesture = false;
};

// ---------------------------------------------------------------- V-FLUX tube (U2)
// Display mapping (an original visual mapping; transport intuition from advection):
//   activity A      = output RMS mapped from -72 dBFS (0) to -12 dBFS (1), smoothed 10 ms up / 80 ms down
//   cycle shape z   = signed, RMS-normalised average of the output over 32 phase bins of the played note's period
//                     (several whole cycles); unpitched / polyphonic output: chronological bins over 20 ms
//   velocity        v(x, r) = A v0 (1 - 0.6 r^2) (1 + 0.35 z(x)) + transient, z mapped three times along the tube
//   idle            below -72 dBFS for 120 ms: velocity ramps to exactly 0 within 100 ms, then the liquid freezes
//                   (no repaints). Nothing moves with no sound; the idle state is never derived from the wall clock.
class TubeView final : public juce::Component
{
public:
    explicit TubeView (AnalysisTap& t) : tap (t)
    {
        setInterceptsMouseClicks (false, false);
        dye.assign ((size_t) (GW * GH), 0.0f);
        // the resting liquid: uneven dye parcels laid down once (seeded, deterministic)
        for (int x = 0; x < GW; ++x) inject (x, (double) x * 0.9);
        renderLiquid();
    }
    bool lit = true;
    bool reducedMotion = false;
    bool frozen() const noexcept { return isFrozen; }
    double speed() const noexcept { return vel; }
    juce::Rectangle<float> tubeBody() const { return bodyLocal.isEmpty() ? getLocalBounds().toFloat().reduced (endW, padY) : bodyLocal; }
    // 3D skin (0.5.2 render): the glass tube, its end fittings and clamps are rendered in Blender. The view then draws only the
    // liquid in the bore and lays the rendered front layer (glass reflections, clamps; straight alpha) over it.
    void setSkin (const juce::Image* front, juce::Rectangle<float> frontLocal, juce::Rectangle<float> body)
    {
        glassImg = front; glassLocal = frontLocal; bodyLocal = body; repaint();
    }

    void advance (double dt)
    {
        dt = juce::jlimit (0.0, 0.1, dt);   // bounded step after a stalled window
        tap.readLatest (buf.data(), (int) buf.size());
        double e = 0; for (int i = (int) buf.size() - 960; i < (int) buf.size(); ++i) e += (double) buf[(size_t) i] * buf[(size_t) i];
        const double rmsDb = 10.0 * std::log10 (e / 960.0 + 1e-30);
        const double target = lit ? juce::jlimit (0.0, 1.0, (rmsDb + 72.0) / 60.0) : 0.0;
        act += (target - act) * (1.0 - std::exp (-dt / (target > act ? 0.010 : 0.080)));
        quietFor = (rmsDb < -72.0 || ! lit) ? quietFor + dt : 0.0;
        const bool idle = quietFor >= 0.120;
        updateShape();
        const float tr = juce::jlimit (0.0f, 1.0f, tap.transient.load (std::memory_order_relaxed) * 10.0f);
        double vTarget = idle ? 0.0 : act * (1.0 + 0.8 * tr);
        if (reducedMotion) vTarget *= 0.25;
        if (idle) vel = std::max (0.0, vel - dt / 0.100 * std::max (velAtIdle, 1e-6));   // to exactly 0 within 100 ms
        else { vel += (vTarget - vel) * (1.0 - std::exp (-dt / 0.05)); velAtIdle = vel; }
        if (vel <= 0.0) { vel = 0.0; if (! isFrozen) { isFrozen = true; renderLiquid(); repaint(); } return; }
        isFrozen = false;
        convect (dt);
        renderLiquid();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto body = tubeBody();
        const float rr = body.getHeight() * 0.5f;
        if (glassImg != nullptr && glassImg->isValid())
        {
            // the bore seen from above is a rectangle (the cylinder's silhouette); the liquid fills the core, 5 px inside the wall
            const float wall = 5.0f * body.getHeight() / 168.0f;
            g.saveState();
            g.reduceClipRegion (body.toNearestInt());
            g.setColour (juce::Colour (0xff120C07)); g.fillRect (body);
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.setOpacity (lit ? 1.0f : 0.35f);
            g.drawImage (liquid, body.reduced (0, wall));
            g.setOpacity (1.0f);
            juce::ColourGradient occl (juce::Colours::black.withAlpha (0.60f), 0, body.getY(), juce::Colours::black.withAlpha (0.60f), 0, body.getBottom(), false);
            occl.addColour (0.28, juce::Colours::transparentBlack); occl.addColour (0.72, juce::Colours::transparentBlack);
            g.setGradientFill (occl); g.fillRect (body);
            g.restoreState();
            g.drawImage (*glassImg, glassLocal, juce::RectanglePlacement::stretchToFit);
            return;
        }
        // contact shadow on the plate
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.fillRoundedRectangle (body.translated (6, 14).expanded (4, 0), rr);
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.fillRoundedRectangle (body.translated (3, 7), rr);
        // liquid (seen through the glass) and the dark tube bore
        juce::Path bore; bore.addRoundedRectangle (body.reduced (0, 5), rr - 5);
        g.saveState();
        g.reduceClipRegion (bore);
        g.setColour (juce::Colour (0xff120C07)); g.fillPath (bore);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.setOpacity (lit ? 1.0f : 0.35f);
        g.drawImage (liquid, body.reduced (0, 5));
        g.setOpacity (1.0f);
        // depth: the liquid is occluded towards the walls
        juce::ColourGradient occl (juce::Colours::black.withAlpha (0.55f), 0, body.getY(), juce::Colours::black.withAlpha (0.55f), 0, body.getBottom(), false);
        occl.addColour (0.30, juce::Colours::transparentBlack); occl.addColour (0.70, juce::Colours::transparentBlack);
        g.setGradientFill (occl); g.fillPath (bore);
        g.restoreState();
        // stationary glass: wall, a restrained highlight band and a soft lower reflection (they never move)
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (body, rr, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (body.expanded (1.5f), rr + 1.5f, 1.2f);
        auto band = body.reduced (rr * 0.6f, 0).withHeight (body.getHeight() * 0.07f).translated (0, body.getHeight() * 0.18f);
        {
            juce::ColourGradient hl (juce::Colours::white.withAlpha (0.0f), band.getX(), 0, juce::Colours::white.withAlpha (0.0f), band.getRight(), 0, false);
            hl.addColour (0.15, juce::Colours::white.withAlpha (0.30f)); hl.addColour (0.85, juce::Colours::white.withAlpha (0.30f));
            g.setGradientFill (hl); g.fillRoundedRectangle (band, band.getHeight() * 0.5f);
        }
        auto low = body.reduced (rr * 0.9f, 0).withHeight (body.getHeight() * 0.05f).withY (body.getBottom() - body.getHeight() * 0.17f);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (low, low.getHeight() * 0.5f);
        // end fittings (brushed steel, grooved) and two clamps screwed to the plate
        for (int side = 0; side < 2; ++side)
        {
            const auto cap = side == 0 ? juce::Rectangle<float> (b.getX(), body.getY() - 8, endW + rr * 0.35f, body.getHeight() + 16)
                                       : juce::Rectangle<float> (b.getRight() - endW - rr * 0.35f, body.getY() - 8, endW + rr * 0.35f, body.getHeight() + 16);
            g.setColour (juce::Colours::black.withAlpha (0.22f)); g.fillRoundedRectangle (cap.translated (3, 6), 6.0f);
            juce::ColourGradient st (juce::Colour (0xffC9C4BC), 0, cap.getY(), juce::Colour (0xff6E6961), 0, cap.getBottom(), false);
            st.addColour (0.35, juce::Colour (0xffE9E5DE)); st.addColour (0.55, juce::Colour (0xff9C978F));
            g.setGradientFill (st); g.fillRoundedRectangle (cap, 6.0f);
            for (int k = 1; k <= 3; ++k)
            {
                const float x = side == 0 ? cap.getX() + cap.getWidth() * (0.25f * (float) k) : cap.getRight() - cap.getWidth() * (0.25f * (float) k);
                g.setColour (juce::Colours::black.withAlpha (0.28f)); g.drawLine (x, cap.getY() + 2, x, cap.getBottom() - 2, 1.2f);
                g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawLine (x + 1.2f, cap.getY() + 2, x + 1.2f, cap.getBottom() - 2, 0.8f);
            }
            g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawRoundedRectangle (cap, 6.0f, 1.0f);
        }
        for (float f : { 0.30f, 0.70f })
        {
            const float x = body.getX() + body.getWidth() * f;
            const auto strap = juce::Rectangle<float> (x - 9, body.getY() - 12, 18, body.getHeight() + 24);
            g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (strap.translated (2, 5), 3.0f);
            juce::ColourGradient sg (juce::Colour (0xff4B463F), strap.getX(), 0, juce::Colour (0xff1C1A17), strap.getRight(), 0, false);
            sg.addColour (0.4, juce::Colour (0xff6A645B));
            g.setGradientFill (sg); g.fillRoundedRectangle (strap, 3.0f);
            for (float y : { strap.getY() + 6.0f, strap.getBottom() - 6.0f })
            {
                g.setColour (juce::Colour (0xff0E0C0A)); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre ({ x, y }));
                g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (2.2f, 2.2f).withCentre ({ x - 1.2f, y - 1.2f }));
            }
        }
    }

private:
    static constexpr int GW = 240, GH = 44, bins = 32;
    static constexpr float endW = 26.0f, padY = 14.0f;
    AnalysisTap& tap;
    std::array<float, 4096> buf {};
    std::vector<float> dye;
    std::array<double, bins> z {};
    juce::Image liquid { juce::Image::RGB, GW, GH, true };
    const juce::Image* glassImg = nullptr;
    juce::Rectangle<float> glassLocal, bodyLocal;
    double act = 0, vel = 0, velAtIdle = 0, quietFor = 1.0, inflow = 0;
    bool isFrozen = true;

    static float hash (int a, int b) { uint32_t h = (uint32_t) a * 374761393u + (uint32_t) b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
    static float vnoise (double x, double y)
    {
        const int xi = (int) std::floor (x), yi = (int) std::floor (y); const float fx = (float) (x - xi), fy = (float) (y - yi);
        const float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
        const float a = hash (xi, yi), b = hash (xi + 1, yi), c = hash (xi, yi + 1), d = hash (xi + 1, yi + 1);
        return a + (b - a) * sx + (c - a) * sy + (a - b - c + d) * sx * sy;
    }
    void inject (int x, double s)   // a column of dye at the inlet, from the transported distance s (not the clock)
    {
        for (int y = 0; y < GH; ++y)
        {
            const double yy = (double) y / GH;
            float d = 0.55f * vnoise (s * 0.045, yy * 3.0) + 0.30f * vnoise (s * 0.11 + 17.0, yy * 7.0) + 0.15f * vnoise (s * 0.31 + 5.0, yy * 13.0);
            d = juce::jlimit (0.0f, 1.0f, (d - 0.38f) * 2.3f);
            dye[(size_t) (y * GW + x)] = d;
        }
    }
    void updateShape()
    {
        const int note = tap.note.load (std::memory_order_relaxed);
        const double fs = tap.sampleRate.load (std::memory_order_relaxed);
        std::array<double, bins> acc {}; std::array<int, bins> cnt {};
        double rmsAcc = 0; int n = 0;
        if (note >= 0)
        {
            const double period = fs / (440.0 * std::pow (2.0, (note - 69) / 12.0));
            const int cycles = juce::jlimit (1, 12, (int) (2048.0 / period));
            const int len = (int) (cycles * period);
            int end = (int) buf.size() - 1;
            for (int i = end; i > end - (int) period && i > 1; --i) if (buf[(size_t) i - 1] < 0.0f && buf[(size_t) i] >= 0.0f) { end = i; break; }   // whole cycles
            for (int i = 0; i < len; ++i)
            {
                const int idx = end - len + i; if (idx < 0) continue;
                const double ph = std::fmod ((double) i / period, 1.0);
                const int k = juce::jlimit (0, bins - 1, (int) (ph * bins));
                acc[(size_t) k] += buf[(size_t) idx]; ++cnt[(size_t) k]; rmsAcc += (double) buf[(size_t) idx] * buf[(size_t) idx]; ++n;
            }
        }
        else
        {   // chronological bins over the last 20 ms
            const int len = (int) (0.020 * fs);
            for (int i = 0; i < len; ++i)
            {
                const int idx = (int) buf.size() - len + i; const int k = juce::jlimit (0, bins - 1, i * bins / len);
                acc[(size_t) k] += buf[(size_t) idx]; ++cnt[(size_t) k]; rmsAcc += (double) buf[(size_t) idx] * buf[(size_t) idx]; ++n;
            }
        }
        double mean = 0; for (int k = 0; k < bins; ++k) { acc[(size_t) k] = cnt[(size_t) k] ? acc[(size_t) k] / cnt[(size_t) k] : 0.0; mean += acc[(size_t) k]; }
        mean /= bins;
        const double rms = std::max (1.0e-4, std::sqrt (rmsAcc / std::max (1, n)));
        for (int k = 0; k < bins; ++k)
        {
            const double v = juce::jlimit (-1.0, 1.0, (acc[(size_t) k] - mean) / (1.6 * rms));
            z[(size_t) k] += 0.35 * (v - z[(size_t) k]);   // smoothed across frames
        }
    }
    void convect (double dt)
    {
        // semi-Lagrangian transport along the tube; parcels enter only at the inlet (left) and leave at the outlet
        const double v0 = 0.55 * GW;   // cells per second at full activity on the axis
        std::vector<float> next (dye.size());
        for (int y = 0; y < GH; ++y)
        {
            const double r = std::abs ((y + 0.5) / GH * 2.0 - 1.0);
            const double prof = 1.0 - 0.6 * r * r;
            for (int x = 0; x < GW; ++x)
            {
                const double zx = z[(size_t) ((x * bins * 3 / GW) % bins)];
                const double v = vel * v0 * prof * (1.0 + 0.35 * zx);
                const double src = (double) x - v * dt;
                float val;
                if (src < 0.0) val = -1.0f;   // from the inlet
                else { const int i0 = (int) src; const float f = (float) (src - i0); const int i1 = std::min (GW - 1, i0 + 1);
                       val = dye[(size_t) (y * GW + i0)] * (1.0f - f) + dye[(size_t) (y * GW + i1)] * f; }
                next[(size_t) (y * GW + x)] = val;
            }
        }
        dye.swap (next);
        const double adv = vel * v0 * dt;
        inflow += adv;
        // fill the cells that came from the inlet with new parcels
        for (int x = 0; x < GW; ++x)
        {
            bool any = false;
            for (int y = 0; y < GH && ! any; ++y) any = dye[(size_t) (y * GW + x)] < 0.0f;
            if (! any) break;
            for (int y = 0; y < GH; ++y)
                if (dye[(size_t) (y * GW + x)] < 0.0f)
                {
                    const double yy = (double) y / GH; const double s = inflow - x;
                    float d = 0.55f * vnoise (s * 0.045, yy * 3.0) + 0.30f * vnoise (s * 0.11 + 17.0, yy * 7.0) + 0.15f * vnoise (s * 0.31 + 5.0, yy * 13.0);
                    dye[(size_t) (y * GW + x)] = juce::jlimit (0.0f, 1.0f, (d - 0.38f) * 2.3f);
                }
        }
    }
    void renderLiquid()
    {
        const juce::Image::BitmapData bd (liquid, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < GH; ++y)
        {
            auto* row = bd.getLinePointer (y);
            const float r = std::abs ((y + 0.5f) / (float) GH * 2.0f - 1.0f);
            const float depth = 1.0f - 0.45f * r * r;
            for (int x = 0; x < GW; ++x)
            {
                const float d = dye[(size_t) (y * GW + x)];
                const float dd = d * d * (3.0f - 2.0f * d);
                const float R = (38.0f + 196.0f * dd) * depth, G = (24.0f + 118.0f * dd) * depth, B = (14.0f + 46.0f * dd) * depth;
                reinterpret_cast<juce::PixelRGB*> (row + x * bd.pixelStride)->setARGB (255, (juce::uint8) R, (juce::uint8) G, (juce::uint8) B);
            }
        }
    }
};
} // namespace ui
