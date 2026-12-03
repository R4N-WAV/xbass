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
        { vLegato,  "v_legato",  "Legato",  K::toggle, 0, 1, 1, 0, nullptr, "" },
        { vGlide,   "v_glide",   "Glide Time", K::real, 0, 2000, 0, 150, nullptr, "ms" },
        { vGlideMode, "v_glide_mode", "Glide Mode", K::choice, 0, 1, 1, 0, "Always|Legato", "" },
        { vBend,    "v_bend",    "Bend Range", K::integer, 0, 24, 2, 0, nullptr, "st" },
        { vOneShot, "v_oneshot", "One-Shot", K::toggle, 0, 1, 0, 0, nullptr, "" },
        { aWave,  "a_wave",  "Osc A Wave",   K::choice, 0, 3, 2, 0, "Sine|Triangle|Saw|Pulse", "" },
        { aOct,   "a_oct",   "Osc A Octave", K::integer, -3, 3, 0, 0, nullptr, "oct" },
        { aSemi,  "a_semi",  "Osc A Semi",   K::integer, -12, 12, 0, 0, nullptr, "st" },
        { aFine,  "a_fine",  "Osc A Fine",   K::real, -100, 100, 0, 0, nullptr, "ct" },
        { aLevel, "a_level", "Osc A Level",  K::real, -96, 0, -6, -12, nullptr, "dB" },
        { aPw,    "a_pw",    "Osc A Pulse Width", K::real, 5, 95, 50, 0, nullptr, "%" },
        { aPhase, "a_phase", "Osc A Phase",  K::choice, 0, 1, 0, 0, "Reset|Free", "" },
        { bWave,  "b_wave",  "Osc B Wave",   K::choice, 0, 3, 2, 0, "Sine|Triangle|Saw|Pulse", "" },
        { bOct,   "b_oct",   "Osc B Octave", K::integer, -3, 3, 0, 0, nullptr, "oct" },
        { bSemi,  "b_semi",  "Osc B Semi",   K::integer, -12, 12, 0, 0, nullptr, "st" },
        { bFine,  "b_fine",  "Osc B Fine",   K::real, -100, 100, 0, 0, nullptr, "ct" },
        { bLevel, "b_level", "Osc B Level",  K::real, -96, 0, -96, -12, nullptr, "dB" },
        { bPw,    "b_pw",    "Osc B Pulse Width", K::real, 5, 95, 50, 0, nullptr, "%" },
        { bPhase, "b_phase", "Osc B Phase",  K::choice, 0, 1, 0, 0, "Reset|Free", "" },
        { bDetune, "b_detune", "Osc B Detune", K::real, 0, 50, 0, 0, nullptr, "ct" },
        { bWidth,  "b_width",  "Osc B Width",  K::real, 0, 100, 0, 0, nullptr, "%" },
        { tMode,   "t_mode",   "Texture",       K::choice, 0, 3, 0, 0, "Off|PM|Phase Dist|Fold", "" },
        { tRatio,  "t_ratio",  "Texture Ratio", K::real, 0.5f, 8, 2, 2, nullptr, "x" },
        { tAmount, "t_amount", "Texture Amount", K::real, 0, 100, 0, 0, nullptr, "%" },
        { tEnv,    "t_env",    "Texture Env",   K::real, 0, 100, 0, 0, nullptr, "%" },
        { tFb,     "t_fb",     "Texture Feedback", K::real, 0, 100, 0, 0, nullptr, "%" },
        { sWave,  "s_wave",  "Sub Wave",   K::choice, 0, 2, 0, 0, "Sine|Triangle|Round", "" },
        { sOct,   "s_oct",   "Sub Octave", K::choice, 0, 2, 1, 0, "0|-1|-2", "" },
        { sLevel, "s_level", "Sub Level",  K::real, -96, 6, 0, -12, nullptr, "dB" },
        { sHarm,  "s_harm",  "Sub Harmonics", K::real, 0, 100, 0, 0, nullptr, "%" },
        { xLevel, "x_level", "Transient Level", K::real, -96, 0, -96, -18, nullptr, "dB" },
        { xDecay, "x_decay", "Transient Decay", K::real, 2, 80, 12, 15, nullptr, "ms" },
        { xTone,  "x_tone",  "Transient Tone",  K::real, 0, 100, 50, 0, nullptr, "%" },
        { xClick, "x_pitch", "Transient Click", K::real, 0, 100, 0, 0, nullptr, "%" },
        { fType,   "f_type",   "Filter Type", K::choice, 0, 3, 1, 0, "LP12|LP24|BP12|HP12", "" },
        { fCutoff, "f_cutoff", "Cutoff",      K::real, 20, 20000, 2000, 600, nullptr, "Hz" },
        { fRes,    "f_res",    "Resonance",   K::real, 0, 100, 10, 30, nullptr, "%" },
        { fEnv,    "f_env",    "Filter Env",  K::real, -96, 96, 0, 0, nullptr, "st" },
        { fKey,    "f_key",    "Key Track",   K::real, 0, 100, 50, 0, nullptr, "%" },
        { eaA, "ea_a", "Amp Attack",  K::real, 0.5f, 5000, 2, 60, nullptr, "ms" },
        { eaD, "ea_d", "Amp Decay",   K::real, 1, 10000, 300, 400, nullptr, "ms" },
        { eaS, "ea_s", "Amp Sustain", K::real, 0, 100, 80, 0, nullptr, "%" },
        { eaR, "ea_r", "Amp Release", K::real, 1, 10000, 150, 400, nullptr, "ms" },
        { efA, "ef_a", "Filter Attack",  K::real, 0.5f, 5000, 1, 60, nullptr, "ms" },
        { efD, "ef_d", "Filter Decay",   K::real, 1, 10000, 200, 400, nullptr, "ms" },
        { efS, "ef_s", "Filter Sustain", K::real, 0, 100, 0, 0, nullptr, "%" },
        { efR, "ef_r", "Filter Release", K::real, 1, 10000, 150, 400, nullptr, "ms" },
        { emA, "em_a", "Mod Attack",  K::real, 0.5f, 5000, 1, 60, nullptr, "ms" },
        { emD, "em_d", "Mod Decay",   K::real, 1, 10000, 150, 400, nullptr, "ms" },
        { emS, "em_s", "Mod Sustain", K::real, 0, 100, 0, 0, nullptr, "%" },
        { emR, "em_r", "Mod Release", K::real, 1, 10000, 100, 400, nullptr, "ms" },
        { epAmt,   "ep_amt",   "Pitch Env Amount", K::real, -48, 48, 0, 0, nullptr, "st" },
        { epTime,  "ep_time",  "Pitch Env Time",   K::real, 1, 1000, 60, 80, nullptr, "ms" },
        { epCurve, "ep_curve", "Pitch Env Curve",  K::real, 0, 100, 70, 0, nullptr, "%" },
        { lRate,  "l_rate",  "LFO Rate",   K::real, 0.01f, 40, 1, 2, nullptr, "Hz" },
        { lShape, "l_shape", "LFO Shape",  K::choice, 0, 3, 0, 0, "Sine|Triangle|Square|Saw", "" },
        { lAmt,   "l_amt",   "LFO Amount", K::real, 0, 100, 0, 0, nullptr, "%" },
        { lDest,  "l_dest",  "LFO Destination", K::choice, 0, 3, 0, 0, "Filter|Pitch|Texture|Pulse Width", "" },
        { dType,   "d_type",   "Drive Type",   K::choice, 0, 3, 0, 0, "Tanh|Asym|Clip|Fold", "" },
        { dAmount, "d_amount", "Drive",        K::real, 0, 48, 0, 0, nullptr, "dB" },
        { dTone,   "d_tone",   "Drive Tone",   K::real, 0, 100, 50, 0, nullptr, "%" },
        { dMix,    "d_mix",    "Drive Mix",    K::real, 0, 100, 100, 0, nullptr, "%" },
        { dRoute,  "d_route",  "Drive Routing", K::choice, 0, 1, 0, 0, "Split|Full-band", "" },
        { gQuality, "g_quality", "Quality", K::choice, 0, 2, 1, 0, "Eco|Standard|High 2x", "" },
        // ---- SCME (state version 2)
        { gEngine,      "g_engine",   "Engine",             K::choice, 0, 1, 1, 0, "Classic|SCME", "" },
        { scModes,      "sc_modes",   "Modal Modes",        K::integer, 8, 32, 24, 0, nullptr, "" },
        { scInharm,     "sc_inharm",  "Inharmonicity",      K::real, 0, 5, 0, 1, nullptr, "e-4" },
        { scT60,        "sc_t60",     "Ring Time",          K::real, 0.08f, 8, 2.5f, 1.5f, nullptr, "s" },
        { scT60Min,     "sc_t60min",  "Min Ring Time",      K::real, 0.04f, 4, 0.15f, 0.4f, nullptr, "s" },
        { scDamp,       "sc_damp",    "Damping Spread",     K::real, 0, 4, 0.6f, 0.8f, nullptr, "" },
        { scDampCurve,  "sc_dcurve",  "Damping Curve",      K::real, 0.5f, 3, 1.2f, 0, nullptr, "" },
        { scPluck,      "sc_pluck",   "Pluck Position",     K::real, 5, 50, 20, 0, nullptr, "%" },
        { scPickup,     "sc_pickup",  "Pickup Position",    K::real, 2, 35, 12, 0, nullptr, "%" },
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
    auto osc = [&] (Osc& o, Id w, Id oc, Id se, Id fi, Id le, Id pw, Id ph)
    {
        o.wave = (Wave) (int) v (w); o.octave = (int) v (oc); o.semi = (int) v (se); o.fineCents = v (fi);
        o.levelDb = v (le); o.pulseWidth = v (pw) * 0.01f; o.freePhase = v (ph) > 0.5f;
    };
    osc (p.a, aWave, aOct, aSemi, aFine, aLevel, aPw, aPhase);
    osc (p.b, bWave, bOct, bSemi, bFine, bLevel, bPw, bPhase);
    p.bDetuneCents = v (bDetune); p.bWidth = v (bWidth) * 0.01f;
    p.texture = (Texture) (int) v (tMode); p.texRatio = v (tRatio); p.texAmount = v (tAmount) * 0.01f;
    p.texEnvAmt = v (tEnv) * 0.01f; p.texFeedback = v (tFb) * 0.01f;
    p.subWave = (SubWave) (int) v (sWave); p.subOctave = -(int) v (sOct); p.subLevelDb = v (sLevel); p.subHarm = v (sHarm) * 0.01f;
    p.transientDb = v (xLevel); p.transientDecayMs = v (xDecay); p.transientTone = v (xTone) * 0.01f; p.transientClick = v (xClick) * 0.01f;
    p.filter = (FilterType) (int) v (fType); p.cutoffHz = v (fCutoff); p.resonance = v (fRes) * 0.01f;
    p.filterEnvSemis = v (fEnv); p.keyTrack = v (fKey) * 0.01f;
    p.amp  = { v (eaA), v (eaD), v (eaS) * 0.01f, v (eaR) };
    p.filt = { v (efA), v (efD), v (efS) * 0.01f, v (efR) };
    p.mod  = { v (emA), v (emD), v (emS) * 0.01f, v (emR) };
    p.pitchEnvSemis = v (epAmt); p.pitchEnvMs = v (epTime); p.pitchEnvCurve = v (epCurve) * 0.01f;
    p.lfoRateHz = v (lRate); p.lfoShape = (int) v (lShape); p.lfoAmount = v (lAmt) * 0.01f; p.lfoDest = (LfoDest) (int) v (lDest);
    p.driveShape = (int) v (dType); p.driveDb = v (dAmount); p.driveTone = v (dTone) * 0.01f; p.driveMix = v (dMix) * 0.01f;
    p.route = (DriveRoute) (int) v (dRoute);
    p.quality = (Quality) (int) v (gQuality);
    p.engine = v (gEngine) > 0.5f ? EngineType::scme : EngineType::classic;
    auto& c = p.sc;
    c.modes = (int) v (scModes); c.inharmonicity = v (scInharm) * 1.0e-4f;
    c.t60Base = v (scT60); c.t60Min = v (scT60Min); c.damping = v (scDamp); c.dampingCurve = v (scDampCurve);
    c.pluck = v (scPluck) * 0.01f; c.pickup = v (scPickup) * 0.01f; c.velCurve = v (scVelCurve); c.velBright = v (scVelBright) * 0.01f;
    c.attackTiltDb = v (scAttackTilt); c.bodyTiltDb = v (scBodyTilt); c.oddEvenDb = v (scOddEven); c.transientMs = v (scTransient);
    c.saturation = v (scSat) > 0.5f; c.driveDb = v (scDrive); c.filter = (ScmeFilter) (int) v (scFType);
    c.cutoffHz = v (scCutoff); c.resonance = v (scRes) * 0.01f; c.keyTrack = v (scKey) * 0.01f;
    c.attackMs = v (scAttack); c.releaseMs = v (scRelease); c.levelDb = v (scLevel);
}

std::array<float, numParams> ParamReader::fromPatch (const xe::Patch& p)
{
    std::array<float, numParams> a {};
    auto set = [&] (Id i, float x) { a[(size_t) i] = x; };
    set (mWeight, p.weight * 100); set (mBite, p.bite * 100); set (mMotion, p.motion * 100); set (outGain, p.outputDb);
    set (vMode, p.poly ? 1.f : 0.f); set (vPoly, (float) p.polyVoices); set (vLegato, p.legato ? 1.f : 0.f);
    set (vGlide, p.glideMs); set (vGlideMode, p.glideAlways ? 0.f : 1.f); set (vBend, p.bendRange); set (vOneShot, p.oneShot ? 1.f : 0.f);
    auto osc = [&] (const xe::Osc& o, Id w, Id oc, Id se, Id fi, Id le, Id pw, Id ph)
    {
        set (w, (float) (int) o.wave); set (oc, (float) o.octave); set (se, (float) o.semi); set (fi, o.fineCents);
        set (le, o.levelDb); set (pw, o.pulseWidth * 100); set (ph, o.freePhase ? 1.f : 0.f);
    };
    osc (p.a, aWave, aOct, aSemi, aFine, aLevel, aPw, aPhase);
    osc (p.b, bWave, bOct, bSemi, bFine, bLevel, bPw, bPhase);
    set (bDetune, p.bDetuneCents); set (bWidth, p.bWidth * 100);
    set (tMode, (float) (int) p.texture); set (tRatio, p.texRatio); set (tAmount, p.texAmount * 100);
    set (tEnv, p.texEnvAmt * 100); set (tFb, p.texFeedback * 100);
    set (sWave, (float) (int) p.subWave); set (sOct, (float) -p.subOctave); set (sLevel, p.subLevelDb); set (sHarm, p.subHarm * 100);
    set (xLevel, p.transientDb); set (xDecay, p.transientDecayMs); set (xTone, p.transientTone * 100); set (xClick, p.transientClick * 100);
    set (fType, (float) (int) p.filter); set (fCutoff, p.cutoffHz); set (fRes, p.resonance * 100);
    set (fEnv, p.filterEnvSemis); set (fKey, p.keyTrack * 100);
    set (eaA, p.amp.attackMs); set (eaD, p.amp.decayMs); set (eaS, p.amp.sustain * 100); set (eaR, p.amp.releaseMs);
    set (efA, p.filt.attackMs); set (efD, p.filt.decayMs); set (efS, p.filt.sustain * 100); set (efR, p.filt.releaseMs);
    set (emA, p.mod.attackMs); set (emD, p.mod.decayMs); set (emS, p.mod.sustain * 100); set (emR, p.mod.releaseMs);
    set (epAmt, p.pitchEnvSemis); set (epTime, p.pitchEnvMs); set (epCurve, p.pitchEnvCurve * 100);
    set (lRate, p.lfoRateHz); set (lShape, (float) p.lfoShape); set (lAmt, p.lfoAmount * 100); set (lDest, (float) (int) p.lfoDest);
    set (dType, (float) p.driveShape); set (dAmount, p.driveDb); set (dTone, p.driveTone * 100); set (dMix, p.driveMix * 100);
    set (dRoute, (float) (int) p.route); set (gQuality, (float) (int) p.quality);
    set (gEngine, p.engine == xe::EngineType::scme ? 1.f : 0.f);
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
