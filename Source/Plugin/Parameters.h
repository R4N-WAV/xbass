// X - host parameter specification. 0.5.2: IDs are append-only again. The owner has FL projects saved with 0.5.1
// (state version 6): they load unchanged, and their automation lanes keep driving the same parameters (D-045).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include <array>

namespace xp
{
// State version. 0.5.2 loads version 6 (0.5.1) and 7. Older states load the startup preset (D-044). A version-6
// project keeps its Release lane (vt_release) driving the sound until the user opts in; Width defaults to 0 (mono).
constexpr int kStateVersion = 7;          // 0.5.2
constexpr int kOldestLoadableState = 6;   // 0.5.1 projects and user presets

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
    // ---- state version 7 (0.5.2), appended
    vtRelease12,   // Release 0..12000 ms (ReleaseLaw.h). vt_release stays as the 0.5.1 lane (10..3000 ms) for old projects
    xWidth, xWidthCut,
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
    // 0.5.2: which Release lane drives the sound. true only for a 0.5.1 project (state v6) until the user opts in
    // (moves/automates the 12 s Release, or loads a preset): its recorded vt_release automation keeps working.
    std::atomic<bool> legacyRelease { false };
    static std::array<float, numParams> fromPatch (const xe::Patch&);

private:
    std::array<std::atomic<float>*, numParams> ptr {};
    float v (Id i) const noexcept { return ptr[(size_t) i]->load (std::memory_order_relaxed); }
};
} // namespace xp
