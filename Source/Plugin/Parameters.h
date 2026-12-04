// X - host parameter specification. IDs are permanent once a preset ships (DECISIONS D-008, D-020).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include <array>

namespace xp
{
// 3: VANTA (0.3.x). 4: VANTA generators + restored SCME (0.4.0): IDs appended, v3 states migrate (STRING, VANTA, defaults
// for every appended ID). States < 3 belong to the 0.1/0.2 engines and load the startup preset (unchanged policy).
// 5: 0.5.1 engine (IDs appended). v3/v4 states get every absent ID written with its LEGACY value (the 0.4.0 arithmetic),
// not its new-instance default, so old projects keep their exact sound.
constexpr int kStateVersion = 5;
constexpr int kFirstV4Param = 31;   // Id index of the first parameter appended in state version 4
constexpr int kFirstV5Param = 85;   // Id index of the first parameter appended in state version 5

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
    xModel, syLadder, syLockMode, syDrivePos, syDriveType, syAsymMode, syBody, syLevelBend, syTrans, syTransTime, syTransTone,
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
static_assert (xEngine == kFirstV4Param, "parameter IDs are append-only");
static_assert (xModel == kFirstV5Param, "parameter IDs are append-only");
// Value an ID absent from a state takes. New-instance defaults are the 0.5.1 engine; states written before version 5
// get the legacy value (0.4.0 behaviour) for every ID appended in version 5.
float absentValue (const Spec&, int stateVersion) noexcept;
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
