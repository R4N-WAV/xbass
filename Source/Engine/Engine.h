// X engine: VANTA (default; generators STRING / 808 / SUSTAIN / DIGITAL) and SCME (restored, selectable).
// One voice manager drives three preallocated voice pools; a patch selects the pool for new notes. Voices of the other
// pools only finish their tails (at most a 40 ms mute / 4 ms choke after a switch). Pools without a sounding voice cost
// nothing: no inner loop of an unused source runs.
// Latency: 16 samples in every path (string High: 2x drive stage; string Eco/Normal and synth: 16-sample pad;
// SCME: 2x internal rate + 65-tap halfband decimator).
// Real-time safe after prepare(): no allocation, locks or I/O in render().
#pragma once
#include "Params.h"
#include "VantaVoice.h"
#include "SynthVoice.h"
#include "Scme/ScmeVoice.h"
#include <array>
#include <limits>

namespace xe
{
class Engine
{
public:
    static constexpr int maxVoices = 8;
    static constexpr int monoVoices = 4;                                // mono line: current string + decaying fret changes
    static constexpr int latency = vanta::SplitBandDrive::kLatency;     // 16 samples in every path
    static_assert (scme::HalfbandDecimator::hostLatency == latency, "SCME 2x path must match the VANTA latency (with the pairing below)");

    void prepare (double hostSampleRate) noexcept;
    void setPatch (const Patch&) noexcept;            // call between render() segments; cheap
    void noteOn (int note, float velocity) noexcept;
    void noteOff (int note) noexcept;
    void allNotesOff (bool hard) noexcept;
    void setPitchBend (float normalized) noexcept { bendNorm = std::isfinite (normalized) ? std::clamp (normalized, -1.0f, 1.0f) : 0.0f; }
    void setModWheel (float v) noexcept { modWheel = std::isfinite (v) ? std::clamp (v, 0.0f, 1.0f) : 0.0f; updateEffective(); }
    void setSustainPedal (bool down) noexcept;
    void setPressure (float v) noexcept { pressure = std::isfinite (v) ? std::clamp ((double) v, 0.0, 1.0) : 0.0; syEff.pressure = pressure; }   // channel pressure 0..1
    void render (float* left, float* right, int numSamples) noexcept;   // 0.5.2: right = left when width is 0

    // Play-aware dynamics for sources without velocity (e.g. a computer keyboard: every note arrives with the same
    // velocity). After 3 identical velocities in a row, fast repeats are played up to 1.5 dB softer and a note after
    // a pause up to 1 dB stronger, like a player. Any change of incoming velocity switches it off immediately.
    static float playAwareVelocity (float velocity, double secondsSincePrevious, float dynamics) noexcept;
    // 0.5.2 (E7): play-aware dynamics is OFF by default. A step sequencer / piano roll sends identical velocities, so
    // from the third hit on every fast repeat played up to 1.5 dB softer (measured -0.94 dB at 125 ms, -1.28 dB at 80 ms,
    // Clean 808): the "downward level trend in repeated 808 notes". Kept for tests and as an explicit option.
    bool playAware = false;

    // 0.5.0: conservative note-off -> voice-retirement bound (seconds) for the host tail, from the patch alone (no voice
    // reads, any thread). Exponential T60 to -100 dB is 100/60 T60; one-shot rings the body out; + 16 samples latency
    // + a 4 ms choke + the DC blocker/SCME decimator drain. Verified against rendered retirement in xlab_tests.
    static double tailSeconds (const Patch&, double sampleRate) noexcept;

    int activeVoices() const noexcept;
    int currentNote() const noexcept { return lastNote; }
    const Patch& patch() const noexcept { return p; }
    const VantaVoice& voice (int i) const noexcept { return strings[(size_t) i]; }   // inspection (tests, UI)
    const SynthVoice& synthVoice (int i) const noexcept { return synths[(size_t) i]; }
    const scme::ScmeVoice& scmeVoice (int i) const noexcept { return scmes[(size_t) i]; }
    const VantaEffective& effective() const noexcept { return eff; }
    const SynthEffective& synthEffective() const noexcept { return syEff; }
    static VantaEffective computeEffective (const Patch&, float modWheel) noexcept;
    static SynthEffective computeSynthEffective (const Patch&, float modWheel) noexcept;
    static scme::Effective computeScmeEffective (const Patch&, float modWheel) noexcept;

    enum class Pool : int { string = 0, synth, scme };
    static Pool poolFor (const Patch& q) noexcept
    {
        if (q.engine == EngineKind::scme) return Pool::scme;
        return q.generator == Generator::string ? Pool::string : Pool::synth;
    }

private:
    void renderChunk (float* left, float* right, int numSamples) noexcept;
    void updateEffective() noexcept;
    template <class V> auto& poolArray() noexcept;
    template <class V> const auto& effFor() const noexcept;
    template <class V> double releaseFor() const noexcept;
    template <class V> V* findVoice (int poolSize, int exclude) noexcept;
    template <class V> void startOn (V& v, int note, float velocity, double fromPitch, float glideMs) noexcept;
    template <class V> void releaseVoice (V& v) noexcept;
    template <class V> void monoStart (int note, float velocity) noexcept;
    template <class V> void noteOnIn (int note, float velocity) noexcept;
    template <class V> void monoNoteOff (int note) noexcept;
    void switchPool (Pool to) noexcept;
    template <class V> void clearOutgoing (const V& v) noexcept
    {
        const auto& arr = poolArray<V>(); const size_t i = (size_t) (&v - arr.data());
        if constexpr (std::is_same_v<V, VantaVoice>) outStr[i] = false;
        else if constexpr (std::is_same_v<V, SynthVoice>) outSyn[i] = false;
        else outSc[i] = false;
    }
    static constexpr int kChunk = 64;

    Patch p; VantaEffective eff; SynthEffective syEff; scme::Effective scEff;
    // 0.5.2 (E1): voices choked by a source switch finish their 4 ms / 40 ms fade on the patch they were playing. They
    // used to render the fade with the new patch's values (filter type, lock, drive): a step at the change (50.6 dB event
    // score, Reese Sub -> Init, `xevents --clicks`).
    Patch pOut; VantaEffective effOut; SynthEffective syEffOut; scme::Effective scEffOut;
    std::array<bool, maxVoices> outStr {}, outSyn {}, outSc {};
    Pool pool = Pool::string;
    double hostFs = 48000;
    std::array<VantaVoice, maxVoices> strings;
    std::array<SynthVoice, maxVoices> synths;
    std::array<scme::ScmeVoice, maxVoices> scmes;
    std::array<int, 16> stack {}; std::array<float, 16> stackVel {}; int stackSize = 0;
    std::array<bool, 128> keyDown {}; bool sustainDown = false;
    // 0.5.2 (E7): note-on count per key. Overlapping same-pitch notes (a host sends on2 before off1) used to let off1
    // release the new note: every repeated hit after the first lost ~14 dB 30 ms in (`xevents --repeat`, gate 110 %).
    std::array<uint8_t, 128> keyCount {};
    int monoIndex = -1, lastPolyNote = -1, lastNote = -1;
    int64_t samplePos = 0, lastOnSample = std::numeric_limits<int64_t>::min() / 2; float lastVelIn = -1.0f; int sameVelStreak = 0;
    uint64_t ageCounter = 0;
    float bendNorm = 0, modWheel = 0; double pressure = 0;
    std::array<float, 32> padBuf {}; int padPos = 0;   // direct bus (string Eco/Normal, synth): 16-sample pad -> constant latency
    // SCME runs at 2x. The 0.2 decimator consumed (even, odd) pairs, so its output sat on the odd 2x instant: 15.5 host
    // samples of delay (measured). Pairing (previous odd, even) puts the centre tap on the host instant: exactly 16.
    struct ScmeDownsampler
    {
        scme::HalfbandDecimator dec; float lastOdd = 0.0f;
        void reset() noexcept { dec.reset(); lastOdd = 0.0f; }
        float process (float even, float odd) noexcept { const float y = dec.process (lastOdd, even); lastOdd = odd; return y; }
    };
    ScmeDownsampler scmeDec; int scmeTail = 0;
public:
    static float scmeDecimatorImpulsePeak (int& index) noexcept   // test hook: host sample of the impulse response peak
    {
        ScmeDownsampler d; float pk = 0.0f; index = -1;
        for (int n = 0; n < 64; ++n) { const float o = d.process (n == 0 ? 1.0f : 0.0f, 0.0f); if (std::abs (o) > pk) { pk = std::abs (o); index = n; } }
        return pk;
    }
private:
    float dcx = 0, dcy = 0;
    Smoother outSm;
    // ---- 0.5.2 stereo width (E11). Mid M = the mono instrument (unchanged). Side S = w g HPcut(HPguard(AP(M))), bounded
    // so |M| + |S| <= 0.995; L = M + S, R = M - S: (L + R) / 2 == M sample by sample for every width and cutoff.
    //   AP      three first-order all-passes (decorrelation: a frequency-dependent phase rotation of each partial)
    //   HPcut   two identical TPT 2nd-order high-passes, Q = 1/sqrt2 (4th-order Linkwitz-Riley magnitude), log-smoothed fc
    //   HPguard two TPT 2nd-order high-passes at 1.9 x the lowest sounding fundamental: H1 never feeds the side
    struct Tpt2Hp
    {
        double ic1 = 0, ic2 = 0;
        void reset() noexcept { ic1 = ic2 = 0; }
        double tick (double x, double g) noexcept
        {
            constexpr double k = 1.4142135623730951;
            const double v1 = (ic1 + g * (x - ic2)) / (1.0 + g * (g + k)), v2 = ic2 + g * v1, hp = x - k * v1 - v2;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
            return hp;
        }
    };
    struct Ap1 { double z = 0; double tick (double x, double a) noexcept { const double y = a * x + z; z = x - a * y; return y; } };
    Tpt2Hp hpA, hpB, hpGuard, hpGuard2; Ap1 ap[3]; double apA[3] {};
    double widthSm = 0, logFc = std::log (160.0), logGuard = std::log (40.0); bool widthActive = false;
public:
    static constexpr double kWidthSideGain = 0.7;   // side = 0.7 x the decorrelated upper band at 100 % (bounded below)
    double lowestFundamentalHz() const noexcept;
private:
};
} // namespace xe
