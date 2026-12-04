// VANTA voice: one string.
//
//   strike(v) -> new excitation layer j: z_jk(0) = A(v) * strikeStates(pluck, strike, contact(v))     (spec 4, 9)
//   layers    -> damped modes, shared f_k, loss sigma(f_k) + mute + settle_k * h_j(t)                 (spec 3, 6, 7)
//   tension   -> f0 (1 + delta), delta = depth * kTensionMax * min(sum_k k^2 |sum_j z_jk|^2, 2)      (spec 8)
//   pickup    -> y = sum_j g_att,j(t) sum_k Re(C_k z_jk) + contact noise_j                             (spec 5, 11)
//   source    -> level x calibration -> split-band drive (low band clean, high band saturated)         (spec 10)
//
// Control rate: every kControlBlock samples counted from the last strike (never from host block boundaries),
// so renders are identical for every host block size. Real-time: fixed-size state only.
#pragma once
#include "Params.h"
#include "VantaModalBank.h"
#include "VantaNonlinear.h"

namespace xe
{
// Effective (macro-applied, clamped) values the voices read; computed once per parameter update.
struct VantaEffective
{
    double t60Low = 4.5, damping = 0.3, inharmonicity = 1.0e-4, tension = 0.3, settle = 0.4, settleS = 0.06;
    double pluck = 0.23, contact = 0.35, strike = 0.15, dynamics = 0.6, velTone = 0.5, noiseGain = 0.01;
    double pickup = 0.155, pickupWidth = 0.04, pickupToneHz = 3500.0, driveDb = 6.0, releaseS = 0.18, level = 1.0;
    double finger = 0.0, releaseNoiseGain = 0.0;   // 0.5.1
};

class VantaVoice
{
public:
    static constexpr int kEcoModes = 48, kNormalModes = 96, kHighModes = 128;
    static constexpr double kSettleMax = 12.0;          // 1/s extra loss at 1 kHz for settle = 1 (proportional to f)
    static constexpr double kSettleCap = 400.0;         // 1/s ceiling of the settle loss
    static constexpr float  kModeFloor = 1.0e-24f;      // |z|^2 below this: mode flushed (amplitude 1e-12)
    static constexpr double kLayerSilence = 1.0e-14;    // layer energy below this: layer ends (-140 dB)

    void prepare (double sampleRate, uint32_t seed) noexcept;
    void hardReset() noexcept;

    // A new strike on this string. fromPitch >= 0: the voice starts at that pitch and glides to note.
    void strike (int note, float velocity, const Patch&, const VantaEffective&, double fromPitch = -1.0, float glideMs = 0.0f) noexcept;
    void glideTo (int note, float glideMs) noexcept;     // legato: pitch moves, modes keep ringing, no new strike
    void release (bool fretChange, double releaseS) noexcept;   // finger mute: extra loss on every mode
    void ungate() noexcept { gated = false; }            // one-shot: the string rings out naturally
    void beginStealFade() noexcept;

    void render (float* out, int n, const Patch&, const VantaEffective&, float bendSemis) noexcept;   // adds n samples

    bool isActive() const noexcept { return stealFade > 0 || tailLeft > 0 || anyLayer(); }
    bool isGated() const noexcept { return gated; }
    int note() const noexcept { return currentNote; }
    double pitchNow() const noexcept { return pitch; }
    bool usesDelayedPath() const noexcept { return quality == 2; }   // High: output already carries the 16-sample delay
    // shared voice manager (0.4.0): a string re-strikes in place only for the same note (new layer); a different note
    // in mono is a fret change on a new voice; a repeated poly note re-strikes its own string
    bool monoInPlace (const Patch&, bool sameNote) const noexcept { return sameNote; }
    bool polySameNoteInPlace() const noexcept { return true; }
    uint64_t age = 0;
    int pendingNote = -1; float pendingVel = 0;

    // ---- inspection (tests, tools)
    int modeCount() const noexcept { return m; }
    double modeHz (int k) const noexcept { return freq[(size_t) k]; }
    double modeSigma (int k) const noexcept { return sigma[(size_t) k]; }
    double fundamentalHz() const noexcept { return f0; }
    double tensionOffset() const noexcept { return tensionDelta; }
    bool layerActive (int j) const noexcept { return layers[(size_t) j].active; }
    double layerSettle (int j) const noexcept { return layers[(size_t) j].h; }
    float layerCal (int j) const noexcept { return layers[(size_t) j].cal; }
    int layerLiveModes (int j) const noexcept { return layers[(size_t) j].live; }
    int activeLayerCount() const noexcept { int c = 0; for (const auto& l : layers) c += l.active ? 1 : 0; return c; }
    const vanta::ModeArrays& layerModes (int j) const noexcept { return modes[(size_t) j]; }
    const float* sensingRe() const noexcept { return cr; }
    const float* sensingIm() const noexcept { return ci; }
    uint32_t strikes() const noexcept { return strikeCount; }

private:
    struct Layer
    {
        bool active = false;
        double h = 0.0;                    // settle state, 1 at the strike, decays with settleS
        double t = 0.0, contactS = 0.001;  // time since strike, contact (attack) time
        float cal = 1.0f;                  // strike loudness calibration: output gain of this layer
        int live = vanta::kLanes;          // modes [0, live) may be non-zero (multiple of kLanes): kernel work bound
        float noiseEnv = 0, noiseCoef = 0, noiseGain = 0, noiseG = 0.1f, noiseK = 1.0f;
        vanta::Svf noiseBp; Rng rng;
    };

    void control (const Patch&, const VantaEffective&) noexcept;
    void smoothParams (const VantaEffective&, bool snap) noexcept;
    void updateTables (const Patch&, const VantaEffective&) noexcept;   // f0 -> f_k, sigma_k, coefficients, C_k
    void layerCoefficients (int j) noexcept;
    int freeLayerForStrike() noexcept;
    bool anyLayer() const noexcept { for (const auto& l : layers) if (l.active) return true; return false; }
    double tensionEnergy() const noexcept;

    double fs = 48000.0; uint32_t seed = 1, strikeCount = 0;
    int m = vanta::kLanes, quality = 1, ctrlLeft = 0, currentNote = 60;
    bool gated = false, snap = true;

    std::array<vanta::ModeArrays, vanta::kLayers> modes {};
    std::array<Layer, vanta::kLayers> layers {};
    alignas (32) float cr[vanta::kMaxModes] {}, ci[vanta::kMaxModes] {}, bar[vanta::kMaxModes] {}, bai[vanta::kMaxModes] {};
    std::array<double, vanta::kMaxModes> freq {}, sigma {}, omega {}, gam {}, sinw {}, settleSigma {};

    // pitch
    double pitch = 60, glideFrom = 60, glideTarget = 60, glideT = 1, glideInc = 0, bendSm = 0, tensionDelta = 0, f0 = 261.6;
    float bend = 0;
    // smoothed parameters (one pole per control block, 20 ms)
    double sT60Low = 4.5, sDamp = 0.3, sPickup = 0.155, sWidth = 0.04, sToneLog = 0, sDriveDb = 6, sLevel = 1;
    double muteSigma = 0, muteTarget = 0, velDriveDb = 0;
    // per-sample interpolators
    float g = 1, gInc = 0, mk = 1, mkInc = 0, lev = 1, levInc = 0;
    vanta::SplitBandDrive drive;
    struct TableKey
    {
        double f0, t60, damp, mute, B, settle, pickup, width, tone; int sensing; bool settleOn;
        // exact "unchanged" test on purpose: smoothed values snap to their targets, so equality means no change
        static bool same (double a, double b) noexcept { return ! (a < b) && ! (b < a); }
        bool sameExceptPitch (const TableKey& o) const noexcept
        {
            return same (t60, o.t60) && same (damp, o.damp) && same (mute, o.mute) && same (B, o.B) && same (settle, o.settle)
                && same (pickup, o.pickup) && same (width, o.width) && same (tone, o.tone) && sensing == o.sensing && settleOn == o.settleOn;
        }
    };
    TableKey tableKey {}; bool tablesValid = false;
    int stealFade = 0, stealLen = 1; float stealGain = 1;
    static constexpr int kTail = 64;   // samples rendered after the last layer ends: flushes the 2x stage, block-size independent
    int tailLeft = 0;
    // 0.5.1 release noise (seeded, band-passed, duration and level coupled to the mute speed)
    float relNoiseEnv = 0, relNoiseCoef = 0, relNoiseGain = 0, relNoiseG = 0.1f; vanta::Svf relNoiseBp; Rng relRng;
    double relNoiseLevel = 0;
};
} // namespace xe
