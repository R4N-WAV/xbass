#include "Parameters.h"

namespace xp
{
const std::array<Spec, numParams>& specs()
{
    using K = Kind;
    static const std::array<Spec, numParams> s {{
        { mWeight,  "m_weight",  "Weight",  K::real, 0, 100, 50, 0, nullptr, "%" },
        { mBite,    "m_bite",    "Bite",    K::real, 0, 100, 30, 0, nullptr, "%" },
        { mMotion,  "m_motion",  "Motion",  K::real, 0, 100, 0, 0, nullptr, "%" },
        { outGain,  "out_gain",  "Output",  K::real, -24, 6, 0, 0, nullptr, "dB" },
        { vMode,    "v_mode",    "Voice Mode", K::choice, 0, 1, 0, 0, "Mono|Poly", "" },
        { vPoly,    "v_poly",    "Voices",  K::integer, 1, 8, 4, 0, nullptr, "" },
        { vLegato,  "v_legato",  "Legato",  K::toggle, 0, 1, 0, 0, nullptr, "" },
        { vGlide,   "v_glide",   "Glide Time", K::real, 0, 2000, 0, 150, nullptr, "ms" },
        { vGlideMode, "v_glide_mode", "Glide Mode", K::choice, 0, 1, 1, 0, "Always|Legato", "" },
        { vBend,    "v_bend",    "Bend Range", K::integer, 0, 24, 2, 0, nullptr, "st" },
        { vOneShot, "v_oneshot", "One-Shot", K::toggle, 0, 1, 0, 0, nullptr, "" },
        { gTune,    "g_tune",    "Tune (A4)", K::real, 400, 480, 440, 0, nullptr, "Hz" },
        { gOctave,  "g_octave",  "Octave",    K::integer, -2, 2, -1, 0, nullptr, "oct" },
        // ---- VANTA (state version 3)
        { vtSustain,     "vt_sustain",   "Sustain",          K::real, 0.3f, 8, 4.5f, 2.5f, nullptr, "s" },
        { vtDamping,     "vt_damping",   "Damping",          K::real, 0, 100, 30, 0, nullptr, "%" },
        { vtStiffness,   "vt_stiff",     "Stiffness",        K::real, 0, 4, 1, 1, nullptr, "e-4" },
        { vtTension,     "vt_tension",   "Tension",          K::real, 0, 100, 30, 0, nullptr, "%" },
        { vtSettle,      "vt_settle",    "Settle",           K::real, 0, 100, 40, 0, nullptr, "%" },
        { vtSettleTime,  "vt_settle_t",  "Settle Time",      K::real, 5, 300, 60, 60, nullptr, "ms" },
        { vtPluck,       "vt_pluck",     "Pluck Position",   K::real, 3, 50, 23, 0, nullptr, "%" },
        { vtContact,     "vt_contact",   "Contact",          K::real, 0, 100, 35, 0, nullptr, "%" },
        { vtStrike,      "vt_strike",    "Strike",           K::real, 0, 100, 15, 0, nullptr, "%" },
        { vtDynamics,    "vt_dynamics",  "Dynamics",         K::real, 0, 100, 60, 0, nullptr, "%" },
        { vtVelTone,     "vt_veltone",   "Velocity Tone",    K::real, 0, 100, 50, 0, nullptr, "%" },
        { vtNoise,       "vt_noise",     "Contact Noise",    K::real, -60, -6, -40, -30, nullptr, "dB" },
        { vtPickup,      "vt_pickup",    "Pickup Position",  K::real, 3, 35, 15.5f, 0, nullptr, "%" },
        { vtPickupWidth, "vt_pu_width",  "Pickup Width",     K::real, 0, 100, 40, 0, nullptr, "%" },
        { vtPickupTone,  "vt_pu_tone",   "Pickup Tone",      K::real, 1200, 8000, 3500, 3000, nullptr, "Hz" },
        { vtDrive,       "vt_drive",     "Drive",            K::real, 0, 36, 6, 0, nullptr, "dB" },
        { vtRelease,     "vt_release",   "Release",          K::real, 10, 3000, 180, 250, nullptr, "ms" },
        { vtLevel,       "vt_level",     "Level",            K::real, -24, 12, 0, 0, nullptr, "dB" },
        // ---- state version 4 (0.4.0): engine + VANTA source generator (defaults = the 0.3.x sound: VANTA, String)
        { xEngine,       "x_engine",     "Engine",           K::choice, 0, 1, 0, 0, "VANTA|SCME", "" },
        { vtGen,         "vt_gen",       "Source",           K::choice, 0, 3, 0, 0, "String|808|Sustain|Digital", "" },
        { syWave,        "sy_wave",      "Wave",             K::choice, 0, 4, 0, 0, "Sine|Tri|Saw|Square|Pulse", "" },
        { syTable,       "sy_table",     "Digital Table",    K::choice, 0, 4, 0, 0, "Hollow|Wood|Nasal|Glass|Keys", "" },
        { syShape,       "sy_shape",     "Shape",            K::real, 0, 100, 0, 0, nullptr, "%" },
        { syShapeEnv,    "sy_shape_env", "Shape Env",        K::real, -100, 100, 0, 0, nullptr, "%" },
        { syToneTime,    "sy_tone_t",    "Tone Time",        K::real, 5, 3000, 120, 150, nullptr, "ms" },
        { syDrop,        "sy_drop",      "Pitch Drop",       K::real, 0, 36, 0, 0, nullptr, "st" },
        { syDropTime,    "sy_drop_t",    "Drop Time",        K::real, 1, 80, 6, 12, nullptr, "ms" },
        { syTail,        "sy_tail",      "Tail Bend",        K::real, 0, 100, 0, 0, nullptr, "ct" },
        { syTailTime,    "sy_tail_t",    "Tail Time",        K::real, 20, 400, 80, 100, nullptr, "ms" },
        { syPunch,       "sy_punch",     "Punch",            K::real, 0, 100, 25, 0, nullptr, "%" },
        { syPunchTime,   "sy_punch_t",   "Punch Time",       K::real, 10, 500, 120, 100, nullptr, "ms" },
        { syDecay,       "sy_decay",     "Decay",            K::real, 0.05f, 30, 1.5f, 2, nullptr, "s" },
        { sySustain,     "sy_sustain",   "Hold Level",       K::real, 0, 100, 100, 0, nullptr, "%" },
        { syAttack,      "sy_attack",    "Attack",           K::real, 0, 500, 0, 30, nullptr, "ms" },
        { syClick,       "sy_click",     "Click",            K::real, -60, 0, -60, -24, nullptr, "dB" },
        { syAsym,        "sy_asym",      "Asymmetry",        K::real, 0, 100, 0, 0, nullptr, "%" },
        { syFilter,      "sy_filter",    "Filter",           K::choice, 0, 3, 0, 0, "Off|LP12|Ladder|BP", "" },
        { syCutoff,      "sy_cutoff",    "Cutoff",           K::real, 20, 20000, 8000, 1000, nullptr, "Hz" },
        { syReso,        "sy_reso",      "Resonance",        K::real, 0, 100, 0, 0, nullptr, "%" },
        { syFEnv,        "sy_fenv",      "Filter Env",       K::real, 0, 72, 0, 0, nullptr, "st" },
        { syFDecay,      "sy_fdecay",    "Filter Decay",     K::real, 5, 3000, 300, 300, nullptr, "ms" },
        { syKey,         "sy_key",       "Key Track",        K::real, 0, 100, 50, 0, nullptr, "%" },
        { syLock,        "sy_lock",      "Sub Lock",         K::toggle, 0, 1, 0, 0, nullptr, "" },
        { syDetune,      "sy_detune",    "Detune",           K::real, 0, 50, 0, 0, nullptr, "ct" },
        { syLayer,       "sy_layer",     "Layer",            K::real, 0, 100, 0, 0, nullptr, "%" },
        { sySub,         "sy_sub",       "Sub Octave",       K::real, 0, 100, 0, 0, nullptr, "%" },
        { syDrift,       "sy_drift",     "Drift",            K::real, 0, 100, 0, 0, nullptr, "%" },
        { syPhase,       "sy_phase",     "Phase",            K::choice, 0, 1, 0, 0, "Reset|Free", "" },
        { syColor,       "sy_color",     "Color",            K::real, 0, 100, 0, 0, nullptr, "%" },
        // ---- SCME (restored from X 0.2, same IDs, names and ranges)
        { scModes,      "sc_modes",   "Modal Modes",        K::integer, 8, 32, 24, 0, nullptr, "" },
        { scInharm,     "sc_inharm",  "Inharmonicity",      K::real, 0, 5, 0, 1, nullptr, "e-4" },
        { scT60,        "sc_t60",     "Ring Time",          K::real, 0.08f, 8, 2.5f, 1.5f, nullptr, "s" },
        { scT60Min,     "sc_t60min",  "Min Ring Time",      K::real, 0.04f, 4, 0.15f, 0.4f, nullptr, "s" },
        { scDamp,       "sc_damp",    "Damping Spread",     K::real, 0, 4, 0.6f, 0.8f, nullptr, "" },
        { scDampCurve,  "sc_dcurve",  "Damping Curve",      K::real, 0.5f, 3, 1.2f, 0, nullptr, "" },
        { scPluck,      "sc_pluck",   "Modal Pluck",        K::real, 5, 50, 20, 0, nullptr, "%" },
        { scPickup,     "sc_pickup",  "Modal Pickup",       K::real, 2, 35, 12, 0, nullptr, "%" },
        { scVelCurve,   "sc_vcurve",  "Velocity Curve",     K::real, 0.5f, 3, 1.4f, 0, nullptr, "" },
        { scVelBright,  "sc_vbright", "Velocity Brightness", K::real, 0, 100, 50, 0, nullptr, "%" },
        { scAttackTilt, "sc_atilt",   "Attack Tilt",        K::real, -12, 18, 6, 0, nullptr, "dB/oct" },
        { scBodyTilt,   "sc_btilt",   "Body Tilt",          K::real, -18, 12, -6, 0, nullptr, "dB/oct" },
        { scOddEven,    "sc_oddeven", "Odd/Even Balance",   K::real, -12, 12, 0, 0, nullptr, "dB" },
        { scTransient,  "sc_trans",   "Transient Time",     K::real, 2, 250, 40, 40, nullptr, "ms" },
        { scSat,        "sc_sat",     "Saturation",         K::toggle, 0, 1, 1, 0, nullptr, "" },
        { scDrive,      "sc_drive",   "Modal Drive",        K::real, 0, 24, 6, 0, nullptr, "dB" },
        { scFType,      "sc_ftype",   "Modal Filter Type",  K::choice, 0, 2, 0, 0, "LP|BP|HP", "" },
        { scCutoff,     "sc_cutoff",  "Modal Cutoff",       K::real, 20, 20000, 12000, 1000, nullptr, "Hz" },
        { scRes,        "sc_res",     "Modal Resonance",    K::real, 0, 100, 0, 30, nullptr, "%" },
        { scKey,        "sc_key",     "Modal Key Track",    K::real, 0, 100, 0, 0, nullptr, "%" },
        { scAttack,     "sc_attack",  "Modal Attack",       K::real, 0.5f, 100, 1, 10, nullptr, "ms" },
        { scRelease,    "sc_release", "Modal Release",      K::real, 5, 5000, 250, 300, nullptr, "ms" },
        { scLevel,      "sc_level",   "Modal Level",        K::real, -24, 12, 0, 0, nullptr, "dB" },
    }};
    return s;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : specs())
    {
        const juce::ParameterID pid { s.sid, 1 };
        switch (s.kind)
        {
            case Kind::real:
            {
                juce::NormalisableRange<float> r (s.min, s.max);
                if (s.skewCentre > s.min && s.skewCentre < s.max) r.setSkewForCentre (s.skewCentre);
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, r, s.def,
                                juce::AudioParameterFloatAttributes().withLabel (s.unit)));
                break;
            }
            case Kind::choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name,
                                juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.def));
                break;
            case Kind::toggle:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
                break;
            case Kind::integer:
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, s.name, (int) s.min, (int) s.max, (int) s.def,
                                juce::AudioParameterIntAttributes().withLabel (s.unit)));
                break;
        }
    }
    return layout;
}

ParamReader::ParamReader (juce::AudioProcessorValueTreeState& st)
{
    for (const auto& s : specs())
    {
        ptr[(size_t) s.id] = st.getRawParameterValue (s.sid);
        jassert (ptr[(size_t) s.id] != nullptr);
    }
}

void ParamReader::read (xe::Patch& p) const noexcept
{
    using namespace xe;
    p.weight = v (mWeight) * 0.01f; p.bite = v (mBite) * 0.01f; p.motion = v (mMotion) * 0.01f; p.outputDb = v (outGain);
    p.poly = v (vMode) > 0.5f; p.polyVoices = (int) v (vPoly); p.legato = v (vLegato) > 0.5f;
    p.glideMs = v (vGlide); p.glideAlways = v (vGlideMode) < 0.5f; p.bendRange = v (vBend); p.oneShot = v (vOneShot) > 0.5f;
    p.quality = Quality::high;   // always High (0.3.1: no quality choice in the plugin)
    p.tuningSemis = 12.0 * std::log2 (std::clamp ((double) v (gTune), 400.0, 480.0) / 440.0);
    auto& t = p.vt;
    t.sustainS = v (vtSustain); t.damping = v (vtDamping) * 0.01f; t.stiffness = v (vtStiffness);
    t.tension = v (vtTension) * 0.01f; t.settle = v (vtSettle) * 0.01f; t.settleMs = v (vtSettleTime);
    t.pluck = v (vtPluck) * 0.01f; t.contact = v (vtContact) * 0.01f; t.strike = v (vtStrike) * 0.01f;
    t.dynamics = v (vtDynamics) * 0.01f; t.velTone = v (vtVelTone) * 0.01f; t.noiseDb = v (vtNoise);
    t.pickup = v (vtPickup) * 0.01f; t.pickupWidth = v (vtPickupWidth) * 0.01f; t.pickupToneHz = v (vtPickupTone);
    t.driveDb = v (vtDrive); t.releaseMs = v (vtRelease); t.levelDb = v (vtLevel);
    p.engine = v (xEngine) > 0.5f ? EngineKind::scme : EngineKind::vanta;
    p.generator = (Generator) std::clamp ((int) std::lround (v (vtGen)), 0, 3);
    auto& y = p.sy;
    y.wave = (SynthWave) std::clamp ((int) std::lround (v (syWave)), 0, 4); y.table = (DigitalTable) std::clamp ((int) std::lround (v (syTable)), 0, 4);
    y.shape = v (syShape) * 0.01f; y.shapeEnv = v (syShapeEnv) * 0.01f; y.toneMs = v (syToneTime);
    y.dropSemis = v (syDrop); y.dropMs = v (syDropTime); y.tailCents = v (syTail); y.tailMs = v (syTailTime);
    y.punch = v (syPunch) * 0.01f; y.punchMs = v (syPunchTime); y.decayS = v (syDecay); y.sustain = v (sySustain) * 0.01f;
    y.attackMs = v (syAttack); y.clickDb = v (syClick); y.asym = v (syAsym) * 0.01f;
    y.filter = (SynthFilter) std::clamp ((int) std::lround (v (syFilter)), 0, 3);
    y.cutoffHz = v (syCutoff); y.reso = v (syReso) * 0.01f; y.fenvSemis = v (syFEnv); y.fdecayMs = v (syFDecay); y.keyTrack = v (syKey) * 0.01f;
    y.subLock = v (syLock) > 0.5f; y.detuneCents = v (syDetune); y.layer = v (syLayer) * 0.01f; y.sub = v (sySub) * 0.01f;
    y.drift = v (syDrift) * 0.01f; y.phase = v (syPhase) > 0.5f ? PhasePolicy::free : PhasePolicy::reset; y.color = v (syColor) * 0.01f;
    auto& c = p.sc;
    c.modes = (int) std::lround (v (scModes)); c.inharmonicity = v (scInharm) * 1.0e-4f;
    c.t60Base = v (scT60); c.t60Min = v (scT60Min); c.damping = v (scDamp); c.dampingCurve = v (scDampCurve);
    c.pluck = v (scPluck) * 0.01f; c.pickup = v (scPickup) * 0.01f; c.velCurve = v (scVelCurve); c.velBright = v (scVelBright) * 0.01f;
    c.attackTiltDb = v (scAttackTilt); c.bodyTiltDb = v (scBodyTilt); c.oddEvenDb = v (scOddEven); c.transientMs = v (scTransient);
    c.saturation = v (scSat) > 0.5f; c.driveDb = v (scDrive); c.filter = (ScmeFilter) std::clamp ((int) std::lround (v (scFType)), 0, 2);
    c.cutoffHz = v (scCutoff); c.resonance = v (scRes) * 0.01f; c.keyTrack = v (scKey) * 0.01f;
    c.attackMs = v (scAttack); c.releaseMs = v (scRelease); c.levelDb = v (scLevel);
}

std::array<float, numParams> ParamReader::fromPatch (const xe::Patch& p)
{
    using namespace xe;
    std::array<float, numParams> a {};
    auto set = [&] (Id i, float x) { a[(size_t) i] = x; };
    set (mWeight, p.weight * 100); set (mBite, p.bite * 100); set (mMotion, p.motion * 100); set (outGain, p.outputDb);
    set (vMode, p.poly ? 1.f : 0.f); set (vPoly, (float) p.polyVoices); set (vLegato, p.legato ? 1.f : 0.f);
    set (vGlide, p.glideMs); set (vGlideMode, p.glideAlways ? 0.f : 1.f); set (vBend, p.bendRange); set (vOneShot, p.oneShot ? 1.f : 0.f);
    set (gTune, 440.0f); set (gOctave, -1.0f);   // globals: ignored when a preset is applied
    const auto& t = p.vt;
    set (vtSustain, t.sustainS); set (vtDamping, t.damping * 100); set (vtStiffness, t.stiffness);
    set (vtTension, t.tension * 100); set (vtSettle, t.settle * 100); set (vtSettleTime, t.settleMs);
    set (vtPluck, t.pluck * 100); set (vtContact, t.contact * 100); set (vtStrike, t.strike * 100);
    set (vtDynamics, t.dynamics * 100); set (vtVelTone, t.velTone * 100); set (vtNoise, t.noiseDb);
    set (vtPickup, t.pickup * 100); set (vtPickupWidth, t.pickupWidth * 100); set (vtPickupTone, t.pickupToneHz);
    set (vtDrive, t.driveDb); set (vtRelease, t.releaseMs); set (vtLevel, t.levelDb);
    set (xEngine, p.engine == EngineKind::scme ? 1.f : 0.f); set (vtGen, (float) (int) p.generator);
    const auto& y = p.sy;
    set (syWave, (float) (int) y.wave); set (syTable, (float) (int) y.table); set (syShape, y.shape * 100); set (syShapeEnv, y.shapeEnv * 100);
    set (syToneTime, y.toneMs); set (syDrop, y.dropSemis); set (syDropTime, y.dropMs); set (syTail, y.tailCents); set (syTailTime, y.tailMs);
    set (syPunch, y.punch * 100); set (syPunchTime, y.punchMs); set (syDecay, y.decayS); set (sySustain, y.sustain * 100);
    set (syAttack, y.attackMs); set (syClick, y.clickDb); set (syAsym, y.asym * 100); set (syFilter, (float) (int) y.filter);
    set (syCutoff, y.cutoffHz); set (syReso, y.reso * 100); set (syFEnv, y.fenvSemis); set (syFDecay, y.fdecayMs); set (syKey, y.keyTrack * 100);
    set (syLock, y.subLock ? 1.f : 0.f); set (syDetune, y.detuneCents); set (syLayer, y.layer * 100); set (sySub, y.sub * 100);
    set (syDrift, y.drift * 100); set (syPhase, y.phase == PhasePolicy::free ? 1.f : 0.f); set (syColor, y.color * 100);
    const auto& c = p.sc;
    set (scModes, (float) c.modes); set (scInharm, c.inharmonicity * 1.0e4f);
    set (scT60, c.t60Base); set (scT60Min, c.t60Min); set (scDamp, c.damping); set (scDampCurve, c.dampingCurve);
    set (scPluck, c.pluck * 100); set (scPickup, c.pickup * 100); set (scVelCurve, c.velCurve); set (scVelBright, c.velBright * 100);
    set (scAttackTilt, c.attackTiltDb); set (scBodyTilt, c.bodyTiltDb); set (scOddEven, c.oddEvenDb); set (scTransient, c.transientMs);
    set (scSat, c.saturation ? 1.f : 0.f); set (scDrive, c.driveDb); set (scFType, (float) (int) c.filter);
    set (scCutoff, c.cutoffHz); set (scRes, c.resonance * 100); set (scKey, c.keyTrack * 100);
    set (scAttack, c.attackMs); set (scRelease, c.releaseMs); set (scLevel, c.levelDb);
    return a;
}
} // namespace xp
