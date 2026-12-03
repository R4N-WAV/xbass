// X engine - plain-value patch description. The host-facing parameter layer (Source/Plugin) converts
// normalized host values into this struct; the engine never sees host/JUCE types.
#pragma once
#include <array>

namespace xe
{
enum class Wave : int { sine = 0, triangle, saw, pulse };
enum class SubWave : int { sine = 0, triangle, round };
enum class Texture : int { off = 0, pm, phaseDist, fold };
enum class FilterType : int { lp12 = 0, lp24, bp12, hp12 };
enum class DriveRoute : int { split = 0, fullBand };   // split = sub-protected: only harmonics above ~100 Hz are driven
enum class LfoDest : int { filter = 0, pitch, texture, pulseWidth };
enum class Quality : int { eco = 0, standard, high };   // eco: plain shaper, standard: ADAA, high: ADAA + 2x internal rate
enum class EngineType : int { classic = 0, scme };      // classic = the original VA voice; scme = State-Coupled Modal Excitation
enum class ScmeFilter : int { lp = 0, bp, hp };

struct Env { float attackMs = 2, decayMs = 300, sustain = 0.8f, releaseMs = 150; };

struct Osc
{
    Wave wave = Wave::saw;
    int octave = 0, semi = 0;
    float fineCents = 0, levelDb = -6, pulseWidth = 0.5f;
    bool freePhase = false;
};

// Macro mapping: a macro offsets up to four targets, in each target's own unit.
// effective = base + lerp(min, max, macro). Mappings live in the preset; they never write host parameters.
enum class Target : int { none = 0, subLevelDb, subHarm, ampDecayScale, driveDb, cutoffSemis, oscALevelDb, oscBLevelDb,
                          textureAmount, lfoAmount, pitchEnvSemis, detuneCents, resonance, transientDb, width,
                          // SCME targets (appended: stored target numbers of older presets stay valid)
                          scAttackTilt, scBodyTilt, scDecayScale, scDriveDb, scPluck, scCutoffSemis,
                          count };
struct MacroSlot { Target target = Target::none; float min = 0, max = 0; };
using MacroMap = std::array<MacroSlot, 4>;

// SCME voice parameters, plain units (Documentation/DSP_ARCHITECTURE.md; research ranges R 7).
struct ScmeParams
{
    int   modes = 24;                       // 8..32
    float inharmonicity = 0.0f;             // B, 0..0.0005
    float t60Base = 2.5f, t60Min = 0.15f;   // s
    float damping = 0.6f, dampingCurve = 1.2f;   // d 0..4, p 0.5..3
    float pluck = 0.20f, pickup = 0.12f;    // normalised positions, 0.05..0.50 / 0.02..0.35
    float velCurve = 1.4f;                  // gamma: velocity_gain = velocity^gamma, 0.5..3
    float velBright = 0.5f;                 // 0..1: how much a soft note pulls the attack tilt toward the body tilt
    float attackTiltDb = 6.0f;              // dB/octave, -12..+18
    float bodyTiltDb = -6.0f;               // dB/octave, -18..+12
    float oddEvenDb = 0.0f;                 // -12..+12: + = even modes cut (hollow), - = odd modes above 1 cut
    float transientMs = 40.0f;              // tau_h, 2..250 ms
    bool  saturation = true;                // shared nonlinearity on/off
    float driveDb = 6.0f;                   // 0..24
    ScmeFilter filter = ScmeFilter::lp;
    float cutoffHz = 12000.0f, resonance = 0.0f, keyTrack = 0.0f;
    float attackMs = 1.0f, releaseMs = 250.0f;
    float levelDb = 0.0f;                   // -24..+12
};

// Test/ablation switches (R 13.7). Not host parameters; always "all on" in the plugin.
struct ScmeAblation { bool excitation = true, harmonicState = true, nonlinear = true, inharmonicity = true; };

struct Patch
{
    EngineType engine = EngineType::classic;
    ScmeParams sc;
    ScmeAblation ablate;
    // macros 0..1 and output
    float weight = 0.5f, bite = 0.3f, motion = 0.0f, outputDb = 0.0f;
    // voice
    bool poly = false; int polyVoices = 4; bool legato = true;
    float glideMs = 0; bool glideAlways = false; float bendRange = 2; bool oneShot = false;
    // sources
    Osc a { Wave::saw, 0, 0, 0, -6 }, b { Wave::saw, 0, 0, 0, -96 };
    float bDetuneCents = 0, bWidth = 0;
    Texture texture = Texture::off; float texRatio = 2, texAmount = 0, texEnvAmt = 0, texFeedback = 0;
    SubWave subWave = SubWave::sine; int subOctave = -1; float subLevelDb = 0, subHarm = 0;
    float transientDb = -96, transientDecayMs = 12, transientTone = 0.5f, transientClick = 0;
    // filter
    FilterType filter = FilterType::lp24; float cutoffHz = 2000, resonance = 0.1f, filterEnvSemis = 0, keyTrack = 0.5f;
    // envelopes
    Env amp { 2, 300, 0.8f, 150 }, filt { 1, 200, 0.0f, 150 }, mod { 1, 150, 0.0f, 100 };
    float pitchEnvSemis = 0, pitchEnvMs = 60, pitchEnvCurve = 0.7f;
    // movement
    float lfoRateHz = 1, lfoAmount = 0; int lfoShape = 0; LfoDest lfoDest = LfoDest::filter;
    // drive
    int driveShape = 0; float driveDb = 0, driveTone = 0.5f, driveMix = 1; DriveRoute route = DriveRoute::split;
    Quality quality = Quality::standard;
    // per-preset macro mapping
    std::array<MacroMap, 3> macros {};
};
} // namespace xe
