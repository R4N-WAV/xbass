// X engine - VANTA, the single synthesis engine: voice management + output stage.
// Real-time safe after prepare(): no allocation, locks or I/O in render().
#pragma once
#include "Params.h"
#include "VantaVoice.h"
#include <array>
#include <limits>

namespace xe
{
class Engine
{
public:
    static constexpr int maxVoices = 8;
    static constexpr int monoVoices = 4;                                // mono line: current string + decaying fret changes
    static constexpr int latency = vanta::SplitBandDrive::kLatency;     // 16 samples in every quality mode

    void prepare (double hostSampleRate) noexcept;
    void setPatch (const Patch&) noexcept;            // call between render() segments; cheap
    void noteOn (int note, float velocity) noexcept;
    void noteOff (int note) noexcept;
    void allNotesOff (bool hard) noexcept;
    void setPitchBend (float normalized) noexcept { bendNorm = std::isfinite (normalized) ? std::clamp (normalized, -1.0f, 1.0f) : 0.0f; }
    void setModWheel (float v) noexcept { modWheel = std::isfinite (v) ? std::clamp (v, 0.0f, 1.0f) : 0.0f; eff = computeEffective (p, modWheel); }
    void setSustainPedal (bool down) noexcept;
    void render (float* left, float* right, int numSamples) noexcept;

    // Play-aware dynamics for sources without velocity (e.g. a computer keyboard: every note arrives with the same
    // velocity). After 3 identical velocities in a row, fast repeats are played up to 1.5 dB softer and a note after
    // a pause up to 1 dB stronger, like a player. Any change of incoming velocity switches it off immediately.
    static float playAwareVelocity (float velocity, double secondsSincePrevious, float dynamics) noexcept;

    int activeVoices() const noexcept;
    int currentNote() const noexcept { return lastNote; }
    const Patch& patch() const noexcept { return p; }
    const VantaVoice& voice (int i) const noexcept { return voices[(size_t) i]; }   // inspection (tests, UI)
    const VantaEffective& effective() const noexcept { return eff; }
    static VantaEffective computeEffective (const Patch&, float modWheel) noexcept;

private:
    void renderChunk (float* left, float* right, int numSamples) noexcept;
    VantaVoice* findVoice (int poolSize, int exclude) noexcept;
    void monoStart (int note, float velocity) noexcept;
    void startOn (VantaVoice& v, int note, float velocity, double fromPitch, float glideMs) noexcept;
    void releaseVoice (VantaVoice& v) noexcept;
    static constexpr int kChunk = 64;

    Patch p; VantaEffective eff;
    double hostFs = 48000;
    std::array<VantaVoice, maxVoices> voices;
    std::array<int, 16> stack {}; std::array<float, 16> stackVel {}; int stackSize = 0;
    std::array<bool, 128> keyDown {}; bool sustainDown = false;
    int monoIndex = -1, lastPolyNote = -1, lastNote = -1;
    int64_t samplePos = 0, lastOnSample = std::numeric_limits<int64_t>::min() / 2; float lastVelIn = -1.0f; int sameVelStreak = 0;
    uint64_t ageCounter = 0;
    float bendNorm = 0, modWheel = 0;
    std::array<float, 32> padBuf {}; int padPos = 0;   // Eco/Normal voices: 16-sample pad -> constant latency
    float dcx = 0, dcy = 0;
    Smoother outSm;
};
} // namespace xe
