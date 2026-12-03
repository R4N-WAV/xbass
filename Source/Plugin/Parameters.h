// X - host parameter specification. IDs are permanent once a preset ships (DECISIONS D-008, D-020).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include <array>

namespace xp
{
constexpr int kStateVersion = 3;   // 3: VANTA. States < 3 belong to the removed VA/SCME engines and are not loaded.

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
