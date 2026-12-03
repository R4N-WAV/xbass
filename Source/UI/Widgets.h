// PROJECT X widgets. All drawing is native (scalable, no baked text). Parameter binding uses JUCE
// attachments, which marshal to the message thread; nothing here touches audio-thread state.
#pragma once
#include "Assets.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

namespace ui
{
// ---------------------------------------------------------------- mechanical counter window
inline void drawCounter (juce::Graphics& g, const Assets& a, juce::Rectangle<float> r, const juce::String& text, float px)
{
    g.setColour (col::counter);
    g.fillRect (r);
    g.setColour (juce::Colours::black);
    g.drawRect (r, 1.0f);
    const int n = juce::jmax (1, text.length());
    const float cw = (r.getWidth() - 8.0f) / (float) n;
    g.setFont (a.mono (px, 1));
    for (int k = 0; k < n; ++k)
    {
        const float x = r.getX() + 4.0f + (float) k * cw;
        if (k > 0)
        {
            g.setColour (juce::Colour (0xff2E2B27));
            g.drawVerticalLine ((int) x, r.getY() + 3.0f, r.getBottom() - 3.0f);
        }
        g.setColour (col::counterTxt);
        g.drawText (juce::String::charToString (text[k]), juce::Rectangle<float> (x, r.getY(), cw, r.getHeight()),
                    juce::Justification::centred, false);
    }
}

inline void drawLabel (juce::Graphics& g, const Assets& a, const juce::String& t, juce::Rectangle<float> r,
                       juce::Colour c = col::inkDark, float px = 10.0f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (a.mono (px, 2).withExtraKerningFactor (0.2f));
    g.drawText (t, r, j, false);
}

inline void drawTrefoil (juce::Graphics& g, juce::Point<float> c, float size, juce::Colour colour)
{
    const float r = size * 0.5f;
    g.setColour (colour);
    g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), juce::jmax (1.0f, size * 0.07f));
    for (int i = 0; i < 3; ++i)
    {
        juce::Path p;
        const float start = juce::degreesToRadians (-30.0f + 120.0f * (float) i);   // JUCE angles: 0 = 12 o'clock
        p.addPieSegment (juce::Rectangle<float> (r * 1.64f, r * 1.64f).withCentre (c), start, start + juce::MathConstants<float>::pi / 3.0f, 0.0f);
        g.fillPath (p);
    }
    g.fillEllipse (juce::Rectangle<float> (r * 0.4f, r * 0.4f).withCentre (c));
}

// Knob feel (0.3.1): half the former drag speed; Shift-drag = fine control (4x slower); double-click = default
// (set by whoever attaches the parameter, via setDoubleClickReturnValue).
inline void configureDrag (juce::Slider& s, int pixelsForFullTurn)
{
    s.setMouseDragSensitivity (pixelsForFullTurn);
    s.setVelocityBasedMode (false);
    s.setVelocityModeParameters (0.25, 1, 0.0, true, juce::ModifierKeys::shiftModifier);   // Shift: slow, precise
}

// ---------------------------------------------------------------- big macro knob (the Bakelite body is in the bitmap)
class MacroKnob final : public juce::Slider
{
public:
    explicit MacroKnob (const Assets& a) : assets (a)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        configureDrag (*this, 520);
        setPaintingIsUnclipped (true);
    }
    float bodyRadius = 52.0f;
    bool showTicks = true;
    juce::Colour arcColour = col::red;

    void paint (juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float prop = (float) valueToProportionOfLength (getValue());
        auto pt = [&] (float ang, float rad) { return c + juce::Point<float> (std::cos (ang), std::sin (ang)) * rad; };
        if (showTicks)
            for (int k = 0; k < 11; ++k)
            {
                const float ang = knobAngle ((float) k / 10.0f);
                g.setColour (col::inkDark);
                g.drawLine ({ pt (ang, bodyRadius + 16), pt (ang, bodyRadius + (k % 5 == 0 ? 26.0f : 21.0f)) }, 1.6f);
            }
        juce::Path arc;
        const float ra = bodyRadius + (showTicks ? 19.0f : 14.0f);
        arc.addCentredArc (c.x, c.y, ra, ra, 0.0f, knobAngle (0) + juce::MathConstants<float>::halfPi,
                           knobAngle (prop) + juce::MathConstants<float>::halfPi, true);
        g.setColour (arcColour);
        g.strokePath (arc, juce::PathStrokeType (showTicks ? 2.6f : 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // pointer on the aluminium cap (cap radius = 0.62 x body)
        const float ang = knobAngle (prop), cap = bodyRadius * 0.62f;
        g.setColour (juce::Colour (0xff1A1816));
        g.drawLine ({ pt (ang, cap * 0.15f), pt (ang, cap * 0.95f) }, juce::jmax (2.0f, bodyRadius * 0.045f));
        juce::ignoreUnused (assets);
    }

    bool hitTest (int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= bodyRadius + 22.0f;
    }

private:
    const Assets& assets;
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
        const float r = 20.0f;
        const juce::Point<float> c { b.getCentreX(), b.getY() + 30.0f };
        const float prop = (float) valueToProportionOfLength (getValue());
        auto pt = [&] (float ang, float rad) { return c + juce::Point<float> (std::cos (ang), std::sin (ang)) * rad; };
        for (int k = 0; k < 11; ++k)
        {
            const float ang = knobAngle ((float) k / 10.0f);
            g.setColour (col::ink);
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
        g.setColour (col::red);
        g.strokePath (arc, juce::PathStrokeType (1.8f));

        g.setColour (col::inkDark);
        g.setFont (assets.mono (9.5f, 2).withExtraKerningFactor (0.12f));
        g.drawText (label, juce::Rectangle<float> (b.getX(), c.y + r + 10, b.getWidth(), 14), juce::Justification::centred, false);
        g.setColour (col::ink);
        g.setFont (assets.mono (10.0f, 1));
        g.drawText (valueText ? valueText() : getTextFromValue (getValue()),
                    juce::Rectangle<float> (b.getX(), c.y + r + 24, b.getWidth(), 14), juce::Justification::centred, false);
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
            drawLabel (g, assets, title, b.removeFromTop (16), col::inkDark, 9.5f);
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
            g.setColour (isOn ? on : col::white);
            g.fillRoundedRectangle (r.translated (0, isOn ? 1.0f : 0.0f), 2.0f);
            g.setColour (juce::Colour (0xff8E897E));
            g.drawRoundedRectangle (r.translated (0, isOn ? 1.0f : 0.0f), 2.0f, 1.0f);
            g.setColour (isOn ? col::white : col::inkDark);
            g.setFont (assets.mono (10.0f, 2).withExtraKerningFactor (0.06f));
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
