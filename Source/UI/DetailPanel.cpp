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

DetailPanel::DetailPanel (const Assets& a, juce::AudioProcessorValueTreeState& st, int sec, const char* releaseId)
    : assets (a), state (st), section (sec)
{
    using G = Group;
    auto g = [this] (const char* t) -> Group& { groups.push_back (G { t, {}, {}, {} }); return groups.back(); };
    const int engine = (int) std::lround (st.getRawParameterValue ("x_engine")->load());
    const int source = (int) std::lround (st.getRawParameterValue ("vt_gen")->load());   // 0 String, 1 808, 2 Sustain, 3 Digital
    const bool scme = engine == 1;
    sourceName = scme ? "SCME" : juce::StringArray { "STRING", "808", "SUSTAIN", "DIGITAL" }[juce::jlimit (0, 3, source)];
    const juce::String names[5][5] = {   // page titles: [key][String, 808, Sustain, Digital, SCME]
        { "STRING", "808 / BODY", "SUSTAIN / SOURCE", "DIGITAL / SOURCE", "SCME / MODES" },
        { "EXCITE", "808 / PITCH", "SUSTAIN / ENVELOPE", "DIGITAL / ENVELOPE", "SCME / EXCITE" },
        { "PICKUP", "808 / FILTER", "SUSTAIN / FILTER", "DIGITAL / FILTER", "SCME / FILTER" },
        { "VOICE", "VOICE", "VOICE", "VOICE", "VOICE" },
        { "DRIVE", "DRIVE", "DRIVE", "DRIVE", "DRIVE" } };
    pageTitle = names[juce::jlimit (0, 4, section)][scme ? 4 : juce::jlimit (0, 3, source)];
    auto engineGroup = [&]
    {
        auto& E = g ("ENGINE");
        add (E, "x_engine", "ENGINE");
        if (! scme) add (E, "vt_gen", "SOURCE");
    };
    // VANTA pages (Documentation/VANTA_DSP_ARCHITECTURE.md). STRING: string -> excitation -> pickup -> voice -> source drive
    auto synthFilter = [&]
    {
        auto& F = g ("FILTER");
        add (F, "sy_filter", "FILTER"); add (F, "sy_cutoff", "CUTOFF"); add (F, "sy_reso", "RESONANCE"); add (F, "sy_fenv", "ENV AMOUNT");
        add (F, "sy_fdecay", "ENV DECAY"); add (F, "sy_key", "KEY TRACK"); add (F, "sy_lock", "SUB LOCK");
        auto& B = g ("BASS");   // 0.5.1
        add (B, "sy_ladder", "LADDER"); add (B, "sy_lock_mode", "LOCK RANGE");
        auto& V = g ("VELOCITY");
        add (V, "sy_vel_cut", "> CUTOFF"); add (V, "sy_vel_fenv", "> ENV");
    };
    auto velocity = [&] { auto& V = g ("VELOCITY"); add (V, "vt_dynamics", "DYNAMICS"); add (V, "vt_veltone", "VEL TONE"); };
    switch (section)
    {
        case 0:
        {
            engineGroup();
            if (scme)
            {
                auto& M = g ("MODES");
                add (M, "sc_modes", "MODES"); add (M, "sc_inharm", "INHARM"); add (M, "sc_t60", "RING"); add (M, "sc_t60min", "MIN RING");
                add (M, "sc_damp", "DAMP SPREAD"); add (M, "sc_dcurve", "DAMP CURVE");
            }
            else if (source == 0)
            {
                auto& S = g ("STRING");
                add (S, "vt_sustain", "SUSTAIN"); add (S, "vt_damping", "DAMPING"); add (S, "vt_stiff", "STIFFNESS");
                add (S, "vt_tension", "TENSION"); add (S, "vt_settle", "SETTLE"); add (S, "vt_settle_t", "SETTLE TIME");
            }
            else if (source == 1)
            {
                auto& B = g ("BODY");
                add (B, "sy_decay", "DECAY"); add (B, "sy_sustain", "HOLD LEVEL"); add (B, "sy_punch", "PUNCH"); add (B, "sy_punch_t", "PUNCH TIME");
                auto& T = g ("TONE");
                add (T, "sy_wave", "RESIDUAL"); add (T, "sy_shape", "GROWL"); add (T, "sy_shape_env", "BRIGHT ATK"); add (T, "sy_tone_t", "TONE TIME");
                auto& X = g ("CHARACTER");   // 0.5.1
                add (X, "sy_body", "BODY SAT"); add (X, "sy_lvl_bend", "LEVEL BEND");
            }
            else
            {
                auto& S = g ("SOURCE");
                if (source == 2) add (S, "sy_wave", "WAVE"); else add (S, "sy_table", "TABLE");
                add (S, "sy_shape", source == 2 ? "SHAPE" : "SUSTAIN TONE"); add (S, "sy_shape_env", "SHAPE ENV"); add (S, "sy_tone_t", "TONE TIME");
                if (source == 3) { add (S, "sy_color", "COLOR"); add (S, "sy_formant", "FORMANT"); }
                auto& L = g ("LAYERS");
                add (L, "sy_layer", "LAYER"); add (L, "sy_detune", "DETUNE"); add (L, "sy_sub", "SUB OCT"); add (L, "sy_drift", "DRIFT");
            }
            break;
        }
        case 1:
        {
            if (scme)
            {
                auto& X = g ("EXCITATION");
                add (X, "sc_pluck", "PLUCK POS"); add (X, "sc_pickup", "PICKUP POS"); add (X, "sc_vcurve", "VEL CURVE"); add (X, "sc_vbright", "VEL BRIGHT");
                auto& H = g ("HARMONIC STATE");
                add (H, "sc_atilt", "ATTACK TILT"); add (H, "sc_btilt", "BODY TILT"); add (H, "sc_oddeven", "ODD/EVEN"); add (H, "sc_trans", "TRANSIENT");
            }
            else if (source == 0)
            {
                auto& X = g ("EXCITATION");
                add (X, "vt_pluck", "PLUCK POS"); add (X, "vt_contact", "CONTACT"); add (X, "vt_strike", "STRIKE"); add (X, "vt_noise", "NOISE");
                auto& F = g ("FINGERS");   // 0.5.1
                add (F, "vt_finger", "VARIATION"); add (F, "vt_rel_noise", "RELEASE NOISE");
                velocity();
            }
            else
            {
                auto& P = g ("PITCH");
                add (P, "sy_drop", "DROP"); add (P, "sy_drop_t", "DROP TIME"); add (P, "sy_tail", "TAIL BEND"); add (P, "sy_tail_t", "TAIL TIME");
                if (source != 1)
                {
                    auto& A = g ("ENVELOPE");
                    add (A, "sy_attack", "ATTACK"); add (A, "sy_decay", "DECAY"); add (A, "sy_sustain", "SUSTAIN"); add (A, "sy_punch", "PUNCH");
                    add (A, "sy_punch_t", "PUNCH TIME");
                }
                auto& C = g ("STRIKE");
                add (C, "sy_click", "CLICK"); if (source == 1) add (C, "sy_attack", "ATTACK");
                add (C, "sy_trans", "TRANSIENT"); add (C, "sy_trans_t", "TRANS TIME"); add (C, "sy_trans_tone", "TRANS TONE");
                velocity();
            }
            break;
        }
        case 2:
        {
            if (scme)
            {
                auto& F = g ("MODAL FILTER");
                add (F, "sc_ftype", "TYPE"); add (F, "sc_cutoff", "CUTOFF"); add (F, "sc_res", "RESONANCE"); add (F, "sc_key", "KEY TRACK");
                auto& A = g ("AMP");
                add (A, "sc_attack", "ATTACK"); add (A, "sc_release", "RELEASE"); add (A, "sc_level", "LEVEL");
            }
            else if (source == 0)
            {
                auto& P = g ("PICKUP");
                add (P, "vt_pickup", "POSITION"); add (P, "vt_pu_width", "WIDTH"); add (P, "vt_pu_tone", "TONE");
            }
            else synthFilter();
            break;
        }
        case 3:
        {
            auto& V = g ("VOICE");
            add (V, "v_glide", "GLIDE"); add (V, "v_bend", "BEND"); add (V, "v_poly", "VOICES"); add (V, "v_glide_mode", "GLIDE MODE");
            add (V, "v_legato", "LEGATO"); add (V, "v_oneshot", "ONE-SHOT");
            add (V, scme ? "sc_release" : releaseId, "RELEASE");   // 0.5.2: the 12 s Release, or a 0.5.1 project's own lane
            if (! scme && source != 0) add (V, "sy_phase", "PHASE");
            add (V, "v_glide_curve", "GLIDE CURVE");
            if (! scme && source != 0)
            {   // 0.5.1 modulation (synth sources)
                auto& L = g ("LFO");
                add (L, "m_lfo_rate", "RATE"); add (L, "m_lfo_delay", "DELAY"); add (L, "m_lfo_fade", "FADE"); add (L, "m_lfo_pitch", "> PITCH");
                add (L, "m_lfo_cut", "> CUTOFF"); add (L, "m_lfo_growl", "> GROWL"); add (L, "m_lfo_drive", "> DRIVE");
                add (L, "m_lfo_shape", "SHAPE"); add (L, "m_lfo_sync", "SYNC");
                auto& X = g ("EXPRESSION");
                add (X, "m_press_cut", "PRESS > CUT"); add (X, "m_press_vib", "PRESS > VIB"); add (X, "m_wheel", "MOD WHEEL");
            }
            break;
        }
        default:
        {
            auto& D = g (scme ? "MODAL DRIVE" : source == 0 ? "SOURCE DRIVE" : "HARMONIC DRIVE");
            if (scme) { add (D, "sc_sat", "SATURATION"); add (D, "sc_drive", "DRIVE"); }
            else
            {
                add (D, "vt_drive", "DRIVE");
                if (source != 0)
                {
                    add (D, "sy_asym", "ASYMMETRY"); add (D, "sy_asym_mode", "ASYM MODE");
                    add (D, "sy_drive_type", "TYPE"); add (D, "sy_drive_pos", "POSITION");
                }
            }
            auto& O = g ("OUTPUT");
            add (O, scme ? "sc_level" : "vt_level", "LEVEL"); add (O, "out_gain", "OUTPUT"); add (O, "v_mode", "VOICE MODE");
            add (O, "x_width", "WIDTH"); add (O, "x_width_fc", "WIDTH CUTOFF");   // 0.5.2: also on the faceplate
            auto& T = g ("TUNING");
            add (T, "g_tune", "A4 TUNE"); add (T, "g_octave", "OCTAVE");
            break;
        }
    }
    st.addParameterListener ("x_engine", this);
    st.addParameterListener ("vt_gen", this);
}

DetailPanel::~DetailPanel()
{
    state.removeParameterListener ("x_engine", this);
    state.removeParameterListener ("vt_gen", this);
}

void DetailPanel::parameterChanged (const juce::String&, float)
{
    // may arrive on any thread (host automation): rebuild on the message thread, only if this page still exists
    juce::MessageManager::callAsync ([safe = self] { if (safe != nullptr && safe->onSourceChanged) safe->onSourceChanged(); });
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
    maxHeight = juce::jmax (maxHeight, getHeight());   // the owner first lays out at full height, then fits the height
    auto area = getLocalBounds().withHeight (maxHeight).reduced (34, 0).withTrimmedTop (80).withTrimmedBottom (20);
    int x = area.getX(), y = area.getY(), lineH = 0, sh = 0; bool first = true;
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
        if (! first && y + gh > area.getBottom()) { ++sh; x = area.getX(); y = area.getY(); lineH = 0; }   // next sheet
        first = false;
        g.area = { x, y, gw, gh }; g.sheet = sh;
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
    sheets = sh + 1; sheet = juce::jlimit (0, sheets - 1, sheet);
    for (auto& g : groups) for (auto* c : g.items) c->setVisible (g.sheet == sheet);
    closeR = { getWidth() - 66, 22, 34, 34 };
    moreR = sheets > 1 ? juce::Rectangle<int> (getWidth() - 186, 22, 110, 34) : juce::Rectangle<int>();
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

    drawAmber (g, pageTitle, juce::Rectangle<float> (34, 20, 520, 40), assets.font (30.0f, true).withExtraKerningFactor (0.06f));
    drawAmber (g, "PAGE 0" + juce::String (section + 1) + "  /  " + (sourceName == "SCME" ? juce::String ("SCME") : "VANTA " + sourceName),
               { sheets > 1 ? 440.0f : 560.0f, 30.0f, 360.0f, 20.0f }, assets.font (11.0f, true).withExtraKerningFactor (0.2f), col::amberDim);
    g.setColour (col::amberDim);
    g.fillRect (b.withTrimmedLeft (34).withTrimmedRight (34).withY (64).withHeight (1.5f));
    for (auto& grp : groups)
    {
        if (grp.sheet != sheet) continue;
        drawAmber (g, grp.title, grp.area.toFloat().withHeight (18), assets.font (12.0f, true).withExtraKerningFactor (0.2f), col::amber);
        g.setColour (col::amberFaint);
        g.drawHorizontalLine (grp.area.getY() + 19, (float) grp.area.getX(), (float) grp.area.getRight() - 10);
    }
    if (sheets > 1)
    {   // MORE key: same steel as the close key, engraved caption with the sheet number
        const auto k = moreR.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (k.translated (0, 2), 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffE4E2DC), 0, k.getY(), juce::Colour (0xffA6A39C), 0, k.getBottom(), false));
        g.fillRoundedRectangle (k, 4.0f);
        g.setColour (col::legend); g.setFont (assets.font (12.0f, true));
        g.drawText ("MORE  " + juce::String (sheet + 1) + "/" + juce::String (sheets), moreR, juce::Justification::centred, false);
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
    if (closeR.contains (e.getPosition()) && onClose) { onClose(); return; }
    if (moreR.contains (e.getPosition())) { sheet = (sheet + 1) % sheets; resized(); repaint(); }
}
} // namespace ui
