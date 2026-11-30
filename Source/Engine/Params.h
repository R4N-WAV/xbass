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
                          textureAmount, lfoAmount, pitchEnvSemis, detuneCents, resonance, transientDb, width };
struct MacroSlot { Target target = Target::none; float min = 0, max = 0; };
using MacroMap = std::array<MacroSlot, 4>;

struct Patch
{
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
