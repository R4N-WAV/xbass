// X - host parameter specification. X is in development: there are no released projects to keep, so IDs and state
// versions carry no compatibility promise yet (DECISIONS D-044).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include <array>

namespace xp
{
// State version. A state written by an earlier version is not migrated: the instrument loads its startup preset instead.
// There is one engine; older engine behaviour is not reproduced.
constexpr int kStateVersion = 6;

enum Id : int
{
    mWeight, mBite, mMotion, outGain,
    vMode, vPoly, vLegato, vGlide, vGlideMode, vBend, vOneShot,
    gTune, gOctave,   // global: per project, never written by presets (see isGlobal)
    // VANTA
    vtSustain, vtDamping, vtStiffness, vtTension, vtSettle, vtSettleTime,
    vtPluck, vtContact, vtStrike, vtDynamics, vtVelTone, vtNoise,
    vtPickup, vtPickupWidth, vtPickupTone,
    vtDrive, vtRelease, vtLevel,
    // ---- state version 4 (0.4.0), appended: engine, VANTA generator, synth source
    xEngine, vtGen, syWave, syTable, syShape, syShapeEnv, syToneTime, syDrop, syDropTime, syTail, syTailTime,
    syPunch, syPunchTime, syDecay, sySustain, syAttack, syClick, syAsym,
    syFilter, syCutoff, syReso, syFEnv, syFDecay, syKey, syLock, syDetune, syLayer, sySub, syDrift, syPhase, syColor,
    // SCME (restored; string IDs as in X 0.2)
    scModes, scInharm, scT60, scT60Min, scDamp, scDampCurve, scPluck, scPickup, scVelCurve, scVelBright,
    scAttackTilt, scBodyTilt, scOddEven, scTransient, scSat, scDrive, scFType, scCutoff, scRes, scKey, scAttack, scRelease, scLevel,
    // ---- state version 5 (0.5.1), appended
    syLadder, syLockMode, syDrivePos, syDriveType, syAsymMode, syBody, syLevelBend, syTrans, syTransTime, syTransTone,
    vGlideCurve, syVelCut, syVelFEnv, mLfoRate, mLfoShape, mLfoDelay, mLfoFade, mLfoSync, mLfoPitch, mLfoCut, mLfoGrowl, mLfoDrive,
    mPressCut, mPressVib, mWheel, syFormant, vtFinger, vtRelNoise,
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
inline bool isGlobal (Id id) noexcept { return id == gTune || id == gOctave; }   // presets never change these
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
