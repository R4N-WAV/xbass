// PROJECT X widgets. All drawing is native (scalable, no baked text). Parameter binding uses JUCE
// attachments, which marshal to the message thread; nothing here touches audio-thread state.
#pragma once
#include "Assets.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

namespace ui
{
// ---------------------------------------------------------------- amber readout text behind smoked glass (soft glow)
inline void drawAmber (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, const juce::Font& f,
                       juce::Colour c = col::amber, juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f);
    g.setColour (c.withAlpha (0.16f));
    for (auto d : { juce::Point<float> (-1.2f, 0), { 1.2f, 0 }, { 0, -1.2f }, { 0, 1.2f } })
        g.drawText (t, r.translated (d.x, d.y), j, false);
    g.setColour (c);
    g.drawText (t, r, j, false);
}

inline void drawLabel (juce::Graphics& g, const Assets& a, const juce::String& t, juce::Rectangle<float> r,
                       juce::Colour c = col::legend, float px = 10.0f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (a.font (px, true).withExtraKerningFactor (0.2f));
    g.drawText (t, r, j, false);
}

// Knob feel (0.3.1): half the former drag speed; Shift-drag = fine control (4x slower); double-click = default
// (set by whoever attaches the parameter, via setDoubleClickReturnValue).
inline void configureDrag (juce::Slider& s, int pixelsForFullTurn)
{
    s.setMouseDragSensitivity (pixelsForFullTurn);
    s.setVelocityBasedMode (false);
    s.setVelocityModeParameters (0.25, 1, 0.0, true, juce::ModifierKeys::shiftModifier);   // Shift: slow, precise
}

// ---------------------------------------------------------------- rendered bakelite knob: only the pointer is live
// The knob body, scale and cap are in the skin. The component sits on the faceplate (panel px); the pointer is drawn
// on the cap's top face, which is nearer the camera, so its points are lifted to that depth plane.
class MacroKnob final : public juce::Slider
{
public:
    explicit MacroKnob (const Assets& a, float radius) : assets (a), bodyRadius (radius)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        configureDrag (*this, 520);
        setPaintingIsUnclipped (true);
    }
    float bodyRadius;
    bool lit = true;
    std::function<void()> onRightClick;   // 0.5.2: right-click menu (typed value, ...) instead of a drag
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick) { rightGesture = true; onRightClick(); return; }
        rightGesture = false; juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! rightGesture) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (rightGesture) { rightGesture = false; return; } juce::Slider::mouseUp (e); }

    void paint (juce::Graphics& g) override
    {
        const auto c = getBounds().toFloat().getCentre();   // in the faceplate's coordinates
        const float ang = knobAngle ((float) valueToProportionOfLength (getValue()));
        const juce::Point<float> d (std::cos (ang), std::sin (ang));
        auto local = [&] (float rad) { return skin::lift (c + d * rad, skin::capTop) - getPosition().toFloat(); };
        const juce::Line<float> ln (local (bodyRadius * 0.13f), local (bodyRadius * 0.70f));   // on the matte cap (0.74 r, U3)
        const float w = juce::jmax (2.4f, bodyRadius * 0.058f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawLine (ln.getStartX() + 0.8f, ln.getStartY() + 1.0f, ln.getEndX() + 0.8f, ln.getEndY() + 1.0f, w + 0.6f);   // soft shadow
        g.setColour (col::pointer);
        g.drawLine (ln, w);
        juce::ignoreUnused (assets);
    }

    bool hitTest (int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= bodyRadius * 1.2f;
    }

private:
    const Assets& assets;
    bool rightGesture = false;
};

// ---------------------------------------------------------------- small Bakelite knob for the detail sheets
class SmallKnob final : public juce::Slider
{
public:
    SmallKnob (const Assets& a, juce::String labelText) : assets (a), label (std::move (labelText))
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        configureDrag (*this, 440);
    }
    std::function<juce::String()> valueText;

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const float r = 25.0f;
        const juce::Point<float> c { b.getCentreX(), b.getY() + 36.0f };
        const float prop = (float) valueToProportionOfLength (getValue());
        auto pt = [&] (float ang, float rad) { return c + juce::Point<float> (std::cos (ang), std::sin (ang)) * rad; };
        for (int k = 0; k < 11; ++k)
        {
            const float ang = knobAngle ((float) k / 10.0f);
            g.setColour (col::amberDim);
            g.drawLine ({ pt (ang, r + 4), pt (ang, r + (k % 5 == 0 ? 9.0f : 7.0f)) }, 1.2f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c).translated (1.5f, 2.5f));
        juce::ColourGradient body (juce::Colour (0xff3A3632), c.x - r * 0.6f, c.y - r * 0.7f, juce::Colour (0xff0E0D0C), c.x + r, c.y + r, true);
        g.setGradientFill (body);
        g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
        juce::ColourGradient cap (juce::Colour (0xffDAD7CF), c.x - 6, c.y - 8, juce::Colour (0xff8F8C85), c.x + 8, c.y + 8, false);
        g.setGradientFill (cap);
        g.fillEllipse (juce::Rectangle<float> (r * 1.15f, r * 1.15f).withCentre (c));
        const float ang = knobAngle (prop);
        g.setColour (juce::Colour (0xff1A1816));
        g.drawLine ({ pt (ang, 2.0f), pt (ang, r * 0.56f) }, 2.0f);
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r + 2.5f, r + 2.5f, 0, knobAngle (0) + juce::MathConstants<float>::halfPi,
                           knobAngle (prop) + juce::MathConstants<float>::halfPi, true);
        g.setColour (col::amber);
        g.strokePath (arc, juce::PathStrokeType (1.8f));

        drawAmber (g, label, juce::Rectangle<float> (b.getX(), c.y + r + 10, b.getWidth(), 14), assets.font (11.0f, true).withExtraKerningFactor (0.12f),
                   col::amber, juce::Justification::centred);
        drawAmber (g, valueText ? valueText() : getTextFromValue (getValue()), juce::Rectangle<float> (b.getX(), c.y + r + 26, b.getWidth(), 14),
                   assets.font (11.0f, false), col::amber.withAlpha (0.75f), juce::Justification::centred);
    }

private:
    const Assets& assets;
    juce::String label;
};

// ---------------------------------------------------------------- square IBM-style selector keys bound to a choice/bool parameter
class KeySelector final : public juce::Component
{
public:
    KeySelector (const Assets& a, juce::RangedAudioParameter& p, juce::StringArray labelsIn, juce::Colour onColour,
                 juce::String titleText = {})
        : assets (a), param (p), labels (std::move (labelsIn)), on (onColour), title (std::move (titleText)),
          attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
    }

    int selected() const
    {
        const auto& r = param.getNormalisableRange();
        return juce::roundToInt (r.convertFrom0to1 (param.getValue()) - r.start);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        if (title.isNotEmpty())
        {
            drawAmber (g, title, b.removeFromTop (16), assets.font (11.0f, true).withExtraKerningFactor (0.15f), col::amber);
            b.removeFromTop (4);
        }
        const int n = labels.size();
        const float gap = 4.0f, w = (b.getWidth() - gap * (float) (n - 1)) / (float) n;
        const float h = juce::jmin (b.getHeight(), 28.0f);
        for (int i = 0; i < n; ++i)
        {
            auto r = juce::Rectangle<float> (b.getX() + (float) i * (w + gap), b.getY(), w, h);
            const bool isOn = i == selected();
            if (! isOn)   // raised key: drop shadow + light top edge
            {
                g.setColour (juce::Colours::black.withAlpha (0.22f));
                g.fillRoundedRectangle (r.translated (0, 2), 2.0f);
            }
            g.setColour (isOn ? col::amber : col::cream);
            g.fillRoundedRectangle (r.translated (0, isOn ? 1.0f : 0.0f), 2.0f);
            g.setColour (juce::Colour (0xff8E897E));
            g.drawRoundedRectangle (r.translated (0, isOn ? 1.0f : 0.0f), 2.0f, 1.0f);
            g.setColour (col::legend);
            g.setFont (assets.font (11.0f, true).withExtraKerningFactor (0.06f));
            g.drawText (labels[i], r.translated (0, isOn ? 1.0f : 0.0f), juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto b = getLocalBounds().toFloat();
        if (title.isNotEmpty()) b.removeFromTop (20);
        const int n = labels.size();
        const int i = juce::jlimit (0, n - 1, (int) ((e.position.x - b.getX()) / b.getWidth() * (float) n));
        const auto& r = param.getNormalisableRange();
        attachment.setValueAsCompleteGesture (r.start + (float) i);
    }

private:
    const Assets& assets;
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    juce::Colour on;
    juce::String title;
    juce::ParameterAttachment attachment;
};

// short key captions for choice parameters
inline juce::String keyCaption (const juce::String& s)
{
    static const std::map<juce::String, juce::String> m {
        { "Normal", "NORM" }, { "Always", "ALWAYS" } };
    if (auto it = m.find (s); it != m.end()) return it->second;
    return s.toUpperCase();
}
} // namespace ui
