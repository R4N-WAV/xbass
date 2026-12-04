#include "DetailPanel.h"
#include "../Plugin/Parameters.h"

namespace ui
{
static const xp::Spec* findSpec (const char* id)
{
    for (const auto& s : xp::specs())
        if (juce::String (s.sid) == id) return &s;
    return nullptr;
}

DetailPanel::DetailPanel (const Assets& a, juce::AudioProcessorValueTreeState& st, int sec)
    : assets (a), state (st), section (sec)
{
    using G = Group;
    auto g = [this] (const char* t) -> Group& { groups.push_back (G { t, {}, {}, {} }); return groups.back(); };
    // VANTA pages (Documentation/VANTA_DSP_ARCHITECTURE.md): string -> excitation -> pickup -> voice -> source drive
    switch (section)
    {
        case 0:
        {
            auto& S = g ("STRING");
            add (S, "vt_sustain", "SUSTAIN"); add (S, "vt_damping", "DAMPING"); add (S, "vt_stiff", "STIFFNESS");
            add (S, "vt_tension", "TENSION"); add (S, "vt_settle", "SETTLE"); add (S, "vt_settle_t", "SETTLE TIME");
            break;
        }
        case 1:
        {
            auto& X = g ("EXCITATION");
            add (X, "vt_pluck", "PLUCK POS"); add (X, "vt_contact", "CONTACT"); add (X, "vt_strike", "STRIKE"); add (X, "vt_noise", "NOISE");
            auto& V = g ("VELOCITY");
            add (V, "vt_dynamics", "DYNAMICS"); add (V, "vt_veltone", "VEL TONE");
            break;
        }
        case 2:
        {
            auto& P = g ("PICKUP");
            add (P, "vt_pickup", "POSITION"); add (P, "vt_pu_width", "WIDTH"); add (P, "vt_pu_tone", "TONE");
            break;
        }
        case 3:
        {
            auto& V = g ("VOICE");
            add (V, "v_glide", "GLIDE"); add (V, "v_bend", "BEND"); add (V, "v_poly", "VOICES"); add (V, "v_glide_mode", "GLIDE MODE");
            add (V, "v_legato", "LEGATO"); add (V, "v_oneshot", "ONE-SHOT"); add (V, "vt_release", "RELEASE");
            break;
        }
        default:
        {
            auto& D = g ("SOURCE DRIVE");
            add (D, "vt_drive", "DRIVE");
            auto& O = g ("OUTPUT");
            add (O, "vt_level", "LEVEL"); add (O, "out_gain", "OUTPUT"); add (O, "v_mode", "VOICE MODE");
            auto& T = g ("TUNING");
            add (T, "g_tune", "A4 TUNE"); add (T, "g_octave", "OCTAVE");
            break;
        }
    }
}

void DetailPanel::add (Group& grp, const char* id, const char* shortLabel)
{
    const auto* spec = findSpec (id);
    auto* param = state.getParameter (id);
    if (spec == nullptr || param == nullptr) { jassertfalse; return; }
    if (spec->kind == xp::Kind::choice || spec->kind == xp::Kind::toggle)
    {
        juce::StringArray caps;
        if (spec->kind == xp::Kind::toggle) caps = { "OFF", "ON" };
        else for (auto& c : juce::StringArray::fromTokens (spec->choices, "|", "")) caps.add (keyCaption (c));
        auto key = std::make_unique<KeySelector> (assets, *param, caps, col::teal, shortLabel);
        grp.items.push_back (key.get());
        grp.units.push_back (juce::jmax (1, (caps.size() * 62 + 111) / 112));   // ~62 px per key so captions never truncate
        addAndMakeVisible (*key);
        owned.push_back (std::move (key));
        return;
    }
    auto knob = std::make_unique<SmallKnob> (assets, shortLabel);
    auto* raw = knob.get();
    attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *knob));
    knob->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    knob->valueText = [raw, param, unit = juce::String (spec->unit)]
    {
        juce::ignoreUnused (raw);
        auto t = param->getCurrentValueAsText();
        if (t.containsChar ('.')) t = juce::String (t.getFloatValue(), std::abs (t.getFloatValue()) >= 100 ? 0 : 1);
        return t + (unit.isNotEmpty() ? " " + unit : juce::String());
    };
    knob->onValueChange = [raw] { raw->repaint(); };
    grp.items.push_back (knob.get());
    grp.units.push_back (1);
    addAndMakeVisible (*knob);
    owned.push_back (std::move (knob));
}

void DetailPanel::resized()
{
    // flow layout: groups sit side by side while they fit, then wrap
    contentBottom = 0;
    const int unitW = 112, rowH = 112, titleH = 26, gapX = 30;
    auto area = getLocalBounds().reduced (34, 0).withTrimmedTop (80).withTrimmedBottom (20);
    int x = area.getX(), y = area.getY(), lineH = 0;
    for (auto& g : groups)
    {
        // pack this group's items into rows of up to 8 units
        int units = 0;
        for (int u : g.units) units += u;
        const int maxUnits = (area.getWidth()) / unitW;
        const int groupUnits = juce::jmin (units, maxUnits);
        const int groupRows = (units + maxUnits - 1) / maxUnits;
        const int gw = groupUnits * unitW, gh = titleH + groupRows * rowH;
        if (x > area.getX() && x + gw > area.getRight()) { x = area.getX(); y += lineH + 14; lineH = 0; }
        g.area = { x, y, gw, gh };
        int cx = x, cy = y + titleH;
        for (size_t i = 0; i < g.items.size(); ++i)
        {
            const int w = g.units[i] * unitW;
            if (cx + w > x + gw) { cx = x; cy += rowH; }
            const bool isKey = dynamic_cast<KeySelector*> (g.items[i]) != nullptr;
            g.items[i]->setBounds (isKey ? juce::Rectangle<int> (cx + 6, cy + 12, w - 12, 52) : juce::Rectangle<int> (cx, cy, w, rowH));
            cx += w;
        }
        x += gw + gapX;
        lineH = juce::jmax (lineH, gh);
        contentBottom = juce::jmax (contentBottom, y + gh);
    }
    closeR = { getWidth() - 66, 22, 34, 34 };
}

void DetailPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // steel frame, then the smoked glass (same materials as the readout windows of the unit)
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (b.translated (2, 5), 12.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffD9D7D2), 0, 0, juce::Colour (0xff8F8C86), 0, b.getHeight(), false));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (juce::Colour (0xff5E5B56)); g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);
    const auto glassR = b.reduced (10);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17140F), 0, glassR.getY(), col::glass, 0, glassR.getBottom(), false));
    g.fillRoundedRectangle (glassR, 6.0f);
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    g.fillRoundedRectangle (glassR.withHeight (glassR.getHeight() * 0.35f), 6.0f);
    for (auto [x, y] : { std::pair { 20.0f, 20.0f }, std::pair { b.getRight() - 20.0f, 20.0f } })   // screws in the frame
    {
        g.setColour (juce::Colour (0xffB8B6B0)); g.fillEllipse (x - 4, y - 4, 8, 8);
        g.setColour (juce::Colour (0xff3A3835)); g.drawLine (x - 3, y, x + 3, y, 1.0f); g.drawLine (x, y - 3, x, y + 3, 1.0f);
    }

    drawAmber (g, sectionNames()[section], juce::Rectangle<float> (34, 20, 400, 40), assets.font (30.0f, true).withExtraKerningFactor (0.06f));
    drawAmber (g, "PAGE 0" + juce::String (section + 1) + "  /  VANTA", { 300, 30, 300, 20 }, assets.font (11.0f, true).withExtraKerningFactor (0.2f), col::amberDim);
    g.setColour (col::amberDim);
    g.fillRect (b.withTrimmedLeft (34).withTrimmedRight (34).withY (64).withHeight (1.5f));
    for (auto& grp : groups)
    {
        drawAmber (g, grp.title, grp.area.toFloat().withHeight (18), assets.font (12.0f, true).withExtraKerningFactor (0.2f), col::amber);
        g.setColour (col::amberFaint);
        g.drawHorizontalLine (grp.area.getY() + 19, (float) grp.area.getX(), (float) grp.area.getRight() - 10);
    }
    // close key: a small steel key with an engraved X
    const auto c = closeR.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (c.translated (0, 2), 4.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffE4E2DC), 0, c.getY(), juce::Colour (0xffA6A39C), 0, c.getBottom(), false));
    g.fillRoundedRectangle (c, 4.0f);
    g.setColour (col::legend);
    const auto m = c.getCentre();
    g.drawLine (m.x - 6, m.y - 6, m.x + 6, m.y + 6, 2.2f);
    g.drawLine (m.x - 6, m.y + 6, m.x + 6, m.y - 6, 2.2f);
}

void DetailPanel::mouseDown (const juce::MouseEvent& e)
{
    if (closeR.contains (e.getPosition()) && onClose) onClose();
}
} // namespace ui
