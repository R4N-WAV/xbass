// X engine - SCME harmonic-state controller (Stage 3), the defining subsystem of SCME (R 6.6, M 4.5).
//
//     h[n+1]  = a_h h[n],  a_h = exp(-1 / (fs tau_h)),  h = 1 at note-on                (R 6.6)
//     tilt[n] = tilt_body + h[n] (tilt_attack - tilt_body)            [dB per octave]   (R 6.6, P1)
//     G_k[n]  = 10^((tilt[n] log2 k + parity_k) / 20)   ==  k^beta with beta = tilt / 6.0206   (P1)
//
// Normalisation: G_1 = 1 for every tilt, so the fundamental's level never moves with the spectral state.
// Bound (plan P2, default (a)): every G_k is capped at +24 dB (applied per sample by ModalBank); no lower bound but 0.
// Odd/even balance (plan P13): balance b > 0 lowers even modes by b dB; b < 0 lowers odd modes above the
// fundamental by |b| dB. The fundamental is never changed.
// Cost (plan P3): the controller is evaluated once per control block (16 samples); the modal bank moves each
// gain geometrically between block boundaries, which is exact whenever tilt is linear within the block.
#pragma once
#include "../DspUtil.h"
#include <array>

namespace xe::scme
{
struct HarmonicState
{
    static constexpr int   kMaxModes = 32;
    static constexpr float kMaxGainDb = 24.0f;

    // per-note state
    double h = 0.0;

    void trigger() noexcept { h = 1.0; }
    // advance by n samples at rate fs with time constant tau (seconds); returns the new h
    double advance (int n, double fs, double tau) noexcept
    {
        const double t = std::max (1.0e-4, std::isfinite (tau) ? tau : 0.04);
        h *= std::exp (-(double) n / (fs * t));
        if (h < 1.0e-9) h = 0.0;
        return h;
    }

    static float tiltAt (double hValue, float attackTiltDb, float bodyTiltDb) noexcept
    {
        return bodyTiltDb + (float) hValue * (attackTiltDb - bodyTiltDb);
    }

    static float log2k (int k) noexcept   // k is 1-based
    {
        static const auto table = [] { std::array<float, kMaxModes + 1> t {}; for (int i = 1; i <= kMaxModes; ++i) t[(size_t) i] = (float) std::log2 ((double) i); return t; }();
        return table[(size_t) std::clamp (k, 1, kMaxModes)];
    }

    static float parityDb (int k, float balanceDb) noexcept   // k is 1-based
    {
        if (k == 1) return 0.0f;
        if (balanceDb > 0.0f) return (k % 2 == 0) ? -balanceDb : 0.0f;
        return (k % 2 == 1) ? balanceDb : 0.0f;
    }

    // uncapped G_k (the voice ramps these; ModalBank applies the +24 dB cap per sample)
    static void weightsUncapped (float tiltDbPerOct, float balanceDb, int n, float* out) noexcept
    {
        for (int k = 1; k <= n; ++k)
            out[k - 1] = std::pow (10.0f, std::min (300.0f, tiltDbPerOct * log2k (k) + parityDb (k, balanceDb)) * 0.05f);
    }

    // capped G_k for k = 1..n into out[0..n-1] (what is heard)
    static void weights (float tiltDbPerOct, float balanceDb, int n, float* out) noexcept
    {
        for (int k = 1; k <= n; ++k)
        {
            const float db = std::min (kMaxGainDb, tiltDbPerOct * log2k (k) + parityDb (k, balanceDb));
            out[k - 1] = std::pow (10.0f, db * 0.05f);
        }
    }
};
} // namespace xe::scme
