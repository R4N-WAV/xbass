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
    if (auto* e = st.getRawParameterValue ("g_engine")) scme = e->load() > 0.5f;
    if (scme)
    {
        // SCME pages (Documentation/DSP_ARCHITECTURE.md). Shared voice/output parameters appear here too.
        switch (section)
        {
            case 0:
            {
                auto& E = g ("ENGINE");
                add (E, "g_engine", "ENGINE");
                auto& M = g ("MODAL STRING");
                add (M, "sc_modes", "MODES"); add (M, "sc_inharm", "STIFFNESS"); add (M, "sc_t60", "RING");
                add (M, "sc_t60min", "MIN RING"); add (M, "sc_damp", "DAMP SPREAD"); add (M, "sc_dcurve", "DAMP CURVE");
                auto& X = g ("EXCITATION");
                add (X, "sc_pluck", "PLUCK POS"); add (X, "sc_pickup", "PICKUP POS"); add (X, "sc_vcurve", "VEL CURVE"); add (X, "sc_vbright", "VEL BRIGHT");
                break;
            }
            case 1:
            {
                auto& H = g ("HARMONIC STATE");
                add (H, "sc_atilt", "ATTACK TILT"); add (H, "sc_btilt", "BODY TILT"); add (H, "sc_trans", "TRANSIENT"); add (H, "sc_oddeven", "ODD/EVEN");
                break;
            }
            case 2:
            {
                auto& F = g ("FILTER");
                add (F, "sc_ftype", "TYPE"); add (F, "sc_cutoff", "CUTOFF"); add (F, "sc_res", "RES"); add (F, "sc_key", "KEY");
                auto& Am = g ("ENVELOPE");
                add (Am, "sc_attack", "ATTACK"); add (Am, "sc_release", "RELEASE"); add (Am, "sc_level", "LEVEL");
                break;
            }
            case 3:
            {
                auto& V = g ("VOICE");
                add (V, "v_glide", "GLIDE"); add (V, "v_bend", "BEND"); add (V, "v_poly", "VOICES"); add (V, "v_glide_mode", "GLIDE MODE");
                add (V, "v_legato", "LEGATO"); add (V, "v_oneshot", "ONE-SHOT");
                break;
            }
            default:
            {
                auto& D = g ("SATURATION");
                add (D, "sc_sat", "SATURATE"); add (D, "sc_drive", "DRIVE");
                auto& O = g ("OUTPUT");
                add (O, "out_gain", "OUTPUT"); add (O, "g_quality", "QUALITY"); add (O, "v_mode", "VOICE MODE");
                break;
            }
        }
        return;
    }
    switch (section)
    {
        case 0:
        {
            auto& E = g ("ENGINE");
            add (E, "g_engine", "ENGINE");
            auto& A = g ("OSC A");
            add (A, "a_wave", "WAVE"); add (A, "a_oct", "OCT"); add (A, "a_semi", "SEMI"); add (A, "a_fine", "FINE");
            add (A, "a_level", "LEVEL"); add (A, "a_pw", "PW");
            auto& B = g ("OSC B");
            add (B, "b_wave", "WAVE"); add (B, "b_oct", "OCT"); add (B, "b_semi", "SEMI"); add (B, "b_level", "LEVEL");
            add (B, "b_detune", "DETUNE"); add (B, "b_width", "WIDTH");
            auto& T = g ("TEXTURE");
            add (T, "t_mode", "MODE"); add (T, "t_ratio", "RATIO"); add (T, "t_amount", "AMOUNT"); add (T, "t_env", "ENV"); add (T, "t_fb", "FDBK");
            auto& P = g ("PHASE");
            add (P, "a_phase", "OSC A"); add (P, "b_phase", "OSC B");
            break;
        }
        case 1:
        {
            auto& S = g ("SUB FOUNDATION");
            add (S, "s_wave", "WAVE"); add (S, "s_oct", "OCTAVE"); add (S, "s_level", "LEVEL"); add (S, "s_harm", "HARMONICS");
            auto& X = g ("TRANSIENT");
            add (X, "x_level", "LEVEL"); add (X, "x_decay", "DECAY"); add (X, "x_tone", "TONE"); add (X, "x_pitch", "CLICK");
            break;
        }
        case 2:
        {
            auto& F = g ("FILTER");
            add (F, "f_type", "TYPE"); add (F, "f_cutoff", "CUTOFF"); add (F, "f_res", "RES"); add (F, "f_env", "ENV"); add (F, "f_key", "KEY");
            auto& Am = g ("AMP ENVELOPE");
            add (Am, "ea_a", "ATTACK"); add (Am, "ea_d", "DECAY"); add (Am, "ea_s", "SUSTAIN"); add (Am, "ea_r", "RELEASE");
            auto& Fe = g ("FILTER ENVELOPE");
            add (Fe, "ef_a", "ATTACK"); add (Fe, "ef_d", "DECAY"); add (Fe, "ef_s", "SUSTAIN"); add (Fe, "ef_r", "RELEASE");
            break;
        }
        case 3:
        {
            auto& Lf = g ("LFO");
            add (Lf, "l_rate", "RATE"); add (Lf, "l_amt", "AMOUNT"); add (Lf, "l_shape", "SHAPE"); add (Lf, "l_dest", "DEST");
            auto& Pe = g ("PITCH ENVELOPE");
            add (Pe, "ep_amt", "AMOUNT"); add (Pe, "ep_time", "TIME"); add (Pe, "ep_curve", "CURVE");
            auto& V = g ("VOICE");
            add (V, "v_glide", "GLIDE"); add (V, "v_bend", "BEND"); add (V, "v_poly", "VOICES"); add (V, "v_glide_mode", "GLIDE MODE");
            add (V, "v_legato", "LEGATO"); add (V, "v_oneshot", "ONE-SHOT");
            auto& Me = g ("MOD ENVELOPE");
            add (Me, "em_a", "ATTACK"); add (Me, "em_d", "DECAY"); add (Me, "em_s", "SUSTAIN"); add (Me, "em_r", "RELEASE");
            break;
        }
        default:
        {
            auto& D = g ("DRIVE");
            add (D, "d_type", "TYPE"); add (D, "d_amount", "DRIVE"); add (D, "d_tone", "TONE"); add (D, "d_mix", "MIX"); add (D, "d_route", "ROUTING");
            auto& O = g ("OUTPUT");
            add (O, "out_gain", "OUTPUT"); add (O, "g_quality", "QUALITY"); add (O, "v_mode", "VOICE MODE");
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
    g.drawText (sectionNames (scme)[section], juce::Rectangle<float> (28, 14, 500, 44), juce::Justification::centredLeft, false);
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
