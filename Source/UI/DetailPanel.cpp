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
        grp.units.push_back (juce::jmax (1, (caps.size() * 62 + 95) / 96));   // ~62 px per key so captions never truncate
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
    const int unitW = 96, rowH = 96, titleH = 22, gapX = 26;
    auto area = getLocalBounds().reduced (28, 0).withTrimmedTop (72).withTrimmedBottom (16);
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
    }
    closeR = { getWidth() - 58, 18, 36, 36 };
}

void DetailPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (b.translated (3, 4));
    g.setColour (col::paper);
    g.fillRect (b);
    g.setColour (col::ink);
    g.drawRect (b, 2.0f);
    g.drawRect (b.reduced (6), 1.0f);
    // header: FILE number + section name in heavy slab, like the poster
    g.setColour (col::inkDark);
    g.setFont (assets.slab (30.0f));
    g.drawText (sectionNames()[section], juce::Rectangle<float> (28, 14, 500, 44), juce::Justification::centredLeft, false);
    drawLabel (g, assets, "FILE 0" + juce::String (section + 1) + "  /  PROJECT X", { 300, 26, 300, 20 }, col::ink, 10.0f);
    for (int k = 0; k < 6; ++k)
        drawTrefoil (g, { b.getRight() - 120.0f - (float) k * 20.0f, 36.0f }, 11.0f, col::ink);
    g.setColour (col::ink);
    g.fillRect (b.withTrimmedLeft (28).withTrimmedRight (28).withY (62).withHeight (2));
    for (auto& grp : groups)
    {
        drawLabel (g, assets, grp.title, grp.area.toFloat().withHeight (18), col::inkDark, 10.0f);
        g.setColour (col::rule);
        g.drawHorizontalLine (grp.area.getY() + 18, (float) grp.area.getX(), (float) grp.area.getRight() - 10);
    }
    // close key
    g.setColour (col::ink);
    g.fillRect (closeR);
    g.setColour (col::paper);
    const auto c = closeR.toFloat().getCentre();
    g.drawLine (c.x - 7, c.y - 7, c.x + 7, c.y + 7, 2.0f);
    g.drawLine (c.x - 7, c.y + 7, c.x + 7, c.y - 7, 2.0f);
}

void DetailPanel::mouseDown (const juce::MouseEvent& e)
{
    if (closeR.contains (e.getPosition()) && onClose) onClose();
}
} // namespace ui
