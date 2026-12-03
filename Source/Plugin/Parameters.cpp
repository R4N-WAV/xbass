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
}

std::array<float, numParams> ParamReader::fromPatch (const xe::Patch& p)
{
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
    return a;
}
} // namespace xp
