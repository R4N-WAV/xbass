// X - host parameter specification. IDs are permanent once a preset ships (DECISIONS D-008, ARCHITECTURE 4).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include <array>

namespace xp
{
constexpr int kStateVersion = 2;   // 2: adds g_engine + sc_* (SCME). A state < 2 loads with g_engine = Classic.

enum Id : int
{
    mWeight, mBite, mMotion, outGain,
    vMode, vPoly, vLegato, vGlide, vGlideMode, vBend, vOneShot,
    aWave, aOct, aSemi, aFine, aLevel, aPw, aPhase,
    bWave, bOct, bSemi, bFine, bLevel, bPw, bPhase, bDetune, bWidth,
    tMode, tRatio, tAmount, tEnv, tFb,
    sWave, sOct, sLevel, sHarm,
    xLevel, xDecay, xTone, xClick,
    fType, fCutoff, fRes, fEnv, fKey,
    eaA, eaD, eaS, eaR, efA, efD, efS, efR, emA, emD, emS, emR,
    epAmt, epTime, epCurve,
    lRate, lShape, lAmt, lDest,
    dType, dAmount, dTone, dMix, dRoute,
    gQuality,
    // ---- version 2 (SCME). Appended: existing IDs and their meaning never change.
    gEngine,
    scModes, scInharm, scT60, scT60Min, scDamp, scDampCurve,
    scPluck, scPickup, scVelCurve, scVelBright,
    scAttackTilt, scBodyTilt, scOddEven, scTransient,
    scSat, scDrive, scFType, scCutoff, scRes, scKey,
    scAttack, scRelease, scLevel,
    numParams
};

enum class Kind { real, choice, toggle, integer };

struct Spec
{
    Id id; const char* sid; const char* name; Kind kind;
    float min, max, def, skewCentre;   // skewCentre <= 0 -> linear
    const char* choices;               // "A|B|C" for Kind::choice
    const char* unit;
};

const std::array<Spec, numParams>& specs();
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Plain values <-> patch. read() runs on the audio thread: array lookups only, no allocation.
class ParamReader
{
public:
    explicit ParamReader (juce::AudioProcessorValueTreeState&);
    void read (xe::Patch& out) const noexcept;   // preserves out.macros (owned by the preset)
    static std::array<float, numParams> fromPatch (const xe::Patch&);

private:
    std::array<std::atomic<float>*, numParams> ptr {};
    float v (Id i) const noexcept { return ptr[(size_t) i]->load (std::memory_order_relaxed); }
};
} // namespace xp
