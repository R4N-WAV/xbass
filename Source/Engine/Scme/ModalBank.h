// X engine - SCME modal bank (Stage 1, scalar reference).
// Spec: Documentation/spec/X_DSP_Engine_Research_Paper_and_Architecture.md, sections 3.2-3.5, 6.3, 6.4.
//
// One note = up to kMaxModes independently damped complex oscillators:
//     f_k     = k f0 sqrt((1 + B k^2) / (1 + B))                     (R 3.2, stiff-string law)
//     T60_k   = max(T60_min, T60_base / (1 + d (k-1)^p))              (R 3.3; plan P4)
//     r_k     = 10^(-3 / (fs T60_k))                                  (R 3.3)
//     z_k[n+1] = r_k e^{j w_k} z_k[n],  out = sum_k g_k Re(z_k[n+1])  (R 3.4, 6.4)
//
// Numerical form (plan P11): the update is evaluated as z += a_k z with a_k = r_k e^{j w_k} - 1, which is
// algebraically identical. Storing the small a_k in float keeps the realised decay rate exact to ~1e-6 for
// bass-range modes; storing r cos w and r sin w directly rounds the realised radius by ~6e-8 per sample,
// i.e. up to 0.15 % T60 error at T60 = 8 s that also changes with frequency (measured, see VALIDATION.md).
//
// Precision (R 9.1): coefficients are computed in double and stored as float; the modal state and the
// sum are float32. Frequency changes rewrite the coefficients only - the complex state is never reset,
// so phase and amplitude are continuous (R 3.4). Modes at or above 0.45 fs are never excited; modes
// between 0.40 fs and 0.45 fs are faded with a raised cosine (R 6.3; plan P9).
//
// Real-time: no allocation, no locks; all storage is fixed-size. render() cost is bounded by
// activeModes() <= kMaxModes per sample.
#pragma once
#include "../DspUtil.h"
#include <array>

namespace xe::scme
{
struct ModalConfig
{
    int    numModes      = 24;     // 1..kMaxModes. Research range 8..32 (R 7)
    double inharmonicity = 0.0;    // B. Research range 0..0.0005 (R 7); clamped to 0..0.01
    double t60Base       = 2.0;    // s, decay of mode 1. Research range 0.08..8 (R 7); clamped 0.001..60
    double t60Min        = 0.04;   // s, floor for upper modes. Research range 0.04..4 (R 7); clamped 0.001..60
    double dampingDiff   = 0.0;    // d >= 0: how much faster upper modes decay; clamped 0..100
    double dampingCurve  = 1.0;    // p: shape of the damping curve over mode index; clamped 0.1..4
};

class ModalBank
{
public:
    static constexpr int    kMaxModes = 32;
    static constexpr double kFadeStart = 0.40;   // x fs: full gain below
    static constexpr double kLimit     = 0.45;   // x fs: never excited at or above (R 6.3 engineering margin)
    // Silence: every |z_k|^2 below 1e-15 (amplitude ~ -150 dBFS, under the 24-bit floor of -144 dB) -> state is
    // zeroed. Prevents denormal recursion in decaying modes (R 9.9; plan P8).
    static constexpr float  kSilenceEnergy = 1.0e-15f;

    // ---- pure laws (double precision, also used by the tests as the specification)
    static double modeFrequency (double f0, int k, double B) noexcept;           // k is 1-based
    static double modeT60 (const ModalConfig&, int k) noexcept;                   // k is 1-based, config sanitized
    static double radiusForT60 (double t60Seconds, double fs) noexcept;          // always in [0, 1)
    static double decayForT60 (double t60Seconds, double fs) noexcept;           // 1 - r, computed without cancellation; in (0, 1]
    static double nyquistGain (double f, double fs) noexcept;                    // 1 .. raised cosine .. 0
    static ModalConfig sanitize (const ModalConfig&) noexcept;

    // ---- lifecycle
    void prepare (double sampleRate) noexcept;            // sets fs, clears state; recompute via setConfig/setFundamental
    void reset() noexcept;                                // silence: state and gains to zero
    void setConfig (const ModalConfig&) noexcept;         // recomputes radii and frequencies; keeps state
    void setFundamental (double f0) noexcept;             // recomputes rotation + Nyquist gain; keeps state

    // Adds amp_k * (cos phase_k, sin phase_k) to mode k's state (k = 0-based index here).
    // Additive, so a retrigger on a ringing bank is a second strike, not an overwrite (plan P7).
    // Modes with f_k >= 0.45 fs or k >= numModes are skipped.
    void excite (const float* amp, const float* phase, int count) noexcept;

    // Per-mode weights from the harmonic-state controller (default 1). The effective gain
    // (nyquistGain x weight) moves to its new value over rampSamples samples: geometrically when both ends
    // are positive (exact for the exponential gain laws of the harmonic state), linearly otherwise
    // (e.g. a mode fading to 0 at the Nyquist limit). rampSamples <= 0 jumps immediately.
    void setWeights (const float* w, int count, int rampSamples) noexcept;

    // Upper bound on every weight, applied per sample AFTER the ramp (plan P2 bound, P3 accuracy): ramping the
    // uncapped weight and capping each sample keeps the gain exact where the cap engages inside a control block.
    void setWeightCapDb (float db) noexcept;

    // Adds n samples (any n >= 0) of the weighted modal sum into out.
    void render (float* out, int n) noexcept;

    // ---- inspection (tests, UI)
    int    activeModes() const noexcept { return active; }
    bool   isSilent() const noexcept { return active == 0; }
    double frequency (int k) const noexcept { return freq[(size_t) k]; }        // Hz, 0-based k
    double t60 (int k) const noexcept { return t60s[(size_t) k]; }              // s, 0-based k
    float  coefAr (int k) const noexcept { return ar[(size_t) k]; }             // r cos w - 1 (float, as used)
    float  coefAi (int k) const noexcept { return ai[(size_t) k]; }             // r sin w     (float, as used)
    double realisedRadius (int k) const noexcept { return std::hypot (1.0 + (double) ar[(size_t) k], (double) ai[(size_t) k]); }
    double realisedOmega (int k) const noexcept { return std::atan2 ((double) ai[(size_t) k], 1.0 + (double) ar[(size_t) k]); }
    float  stateRe (int k) const noexcept { return re[(size_t) k]; }
    float  stateIm (int k) const noexcept { return im[(size_t) k]; }
    float  gain (int k) const noexcept { return g[(size_t) k]; }
    double energy() const noexcept;                                             // sum |z_k|^2

private:
    void updateCoefficients() noexcept;
    void scheduleRamp (int samples) noexcept;
    static constexpr int kFundamentalRamp = 16;   // Nyquist-gain change after setFundamental (0.33 ms at 48 kHz)

    double fs = 48000.0, f0 = 110.0;
    ModalConfig cfg {};
    int active = 0;   // modes [0, active) are computed

    // structure-of-arrays (R 9.6): the per-sample loop reads ar, ai, re, im, g, gMul, gAdd contiguously
    alignas (32) std::array<float, kMaxModes> re {}, im {}, ar {}, ai {}, g {}, gMul {}, gAdd {}, gTarget {}, gCap {}, weight {}, nyq {};
    float capLinear = 1.0e30f;
    int rampLeft = 0;
    std::array<double, kMaxModes> freq {}, t60s {}, decay {};
};
} // namespace xe::scme
