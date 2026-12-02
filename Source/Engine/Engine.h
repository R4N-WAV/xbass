// X engine - voice + engine. Real-time safe after prepare(): no allocation, locks or I/O in render().
#pragma once
#include "Effective.h"
#include "Modules.h"
#include "Params.h"
#include "ScmeVoice.h"
#include <array>

namespace xe
{
class Voice
{
public:
    void prepare (double internalFs, uint32_t seed) noexcept;
    void start (int note, float velocity, bool glideFromCurrent, float glideMs, const Patch&, const Effective&) noexcept;
    void glideTo (int note, float glideMs) noexcept;
    void release() noexcept;
    void ungate() noexcept { gated = false; }   // one-shot note-off: envelope keeps decaying, next note retriggers
    void beginStealFade() noexcept;
    void hardReset() noexcept;
    bool isActive() const noexcept { return amp.active() || stealFade > 0; }
    bool isGated() const noexcept { return gated; }
    int note() const noexcept { return currentNote; }
    uint64_t age = 0;

    // renders one sample at the internal rate and adds it into l/r
    void tick (const Patch&, const Effective&, float bendSemis, float lfo, float& l, float& r) noexcept;
    void updateEnvelopes (const Patch&, const Effective&) noexcept;

    int pendingNote = -1; float pendingVel = 0;

private:
    double fs = 48000;
    int currentNote = 60; bool gated = false; float vel = 1;
    double pitch = 60, glideFrom = 60, glideTo_ = 60, glideT = 1, glideInc = 0;
    double phA = 0, phB1 = 0, phB2 = 0, phSub = 0, phMod = 0, phCar = 0, phClick = 0;
    float modFb = 0;
    double sinceOn = 0;
    Adsr amp, filt, mod;
    Svf svfL1, svfL2, svfR1, svfR2, protL, protR, sideHp, sideHp2;   // sideHp: stereo width only above ~150 Hz
    float sideG = 0.01f;
    Adaa1 shL, shR;
    float toneL = 0, toneR = 0, trLp = 0, trHpState = 0, trEnv = 0, trCoef = 0;
    Smoother cutoffSm, subSm, aSm, bSm, driveSm;
    Rng rng;
    int stealFade = 0; float stealGain = 1;
};

class Engine
{
public:
    static constexpr int maxVoices = 8;
    static constexpr int latency = HalfbandDecimator::hostLatency;   // constant in every quality mode (see D-015)

    void prepare (double hostSampleRate) noexcept;
    void setPatch (const Patch&) noexcept;            // call between render() segments; cheap
    void noteOn (int note, float velocity) noexcept;
    void noteOff (int note) noexcept;
    void allNotesOff (bool hard) noexcept;
    void setPitchBend (float normalized) noexcept { bendNorm = normalized; }   // -1..1
    void setModWheel (float v) noexcept { modWheel = v; }                       // 0..1 adds to MOTION
    void setSustainPedal (bool down) noexcept;                                  // CC64 (both engines)
    void render (float* left, float* right, int numSamples) noexcept;

    int activeVoices() const noexcept;
    const ScmeVoice& scmeVoice (int i) const noexcept { return scme[(size_t) i]; }   // inspection (tests, UI)
    int currentNote() const noexcept { return lastNote; }
    const Patch& patch() const noexcept { return p; }
    static Effective computeEffective (const Patch&, float modWheel) noexcept;

private:
    void renderChunk (float* left, float* right, int numSamples) noexcept;
    template <class V> V* findVoiceIn (std::array<V, 8>&) noexcept;
    template <class V> void noteOnIn (std::array<V, 8>&, int note, float velocity) noexcept;
    template <class V> void noteOffIn (std::array<V, 8>&, int note) noexcept;
    template <class V> void pedalUpIn (std::array<V, 8>&) noexcept;
    bool isScme() const noexcept { return p.engine == EngineType::scme; }
    static constexpr int kChunk = 64;   // host samples per internal render chunk

    Patch p; Effective eff;
    double hostFs = 48000; int os = 1;
    std::array<Voice, maxVoices> voices;
    std::array<ScmeVoice, maxVoices> scme;
    std::array<int, 16> stack {}; std::array<float, 16> stackVel {}; int stackSize = 0;
    std::array<bool, 128> keyDown {}; bool sustainDown = false;
    int lastPolyNote = -1;
    uint64_t ageCounter = 0;
    float bendNorm = 0, modWheel = 0;
    double lfoPhase = 0;
    HalfbandDecimator decL, decR;
    std::array<float, 64> delayL {}, delayR {}; int delayPos = 0;   // latency matching in 1x modes
    float dcxL = 0, dcyL = 0, dcxR = 0, dcyR = 0;
    Smoother outSm;
    int lastNote = -1;
    bool needsEnvUpdate = true;
};
} // namespace xe
