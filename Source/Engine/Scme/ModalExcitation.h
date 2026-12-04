// X engine - SCME modal excitation (Stage 2). Research paper R 4.3, 4.4, 6.5, 6.7; plan P6, P12.
//
//     E_k = sin(pi k p) / (k^2 p (1 - p))        idealised triangular pluck at position p   (R 4.3)
//     P_k = sin(pi k q)                          idealised pickup at position q             (R 4.4)
//     A_k = E_k P_k velocity_gain                                                           (R 6.5)
//     velocity_gain = velocity^gamma                                                        (R 6.7)
//
// Normalisation (plan P12): the vector E_k P_k is scaled to unit energy (sum A_k^2 = 1 before velocity),
// so moving the pluck or pickup changes timbre, not loudness. Signs are kept: a negative product is a
// mode that starts in antiphase, exactly as in the idealised string.
// Phase (plan P6): every mode starts at phase -pi/2, i.e. Re z = 0 -> the output starts at zero (no
// onset step), and all modes share one consistent phase reference.
#pragma once
#include "../DspUtil.h"

namespace xe::scme
{
struct ModalExcitation
{
    static constexpr double kPluckMin = 0.02, kPluckMax = 0.5;    // safe limits: p(1-p) never 0 (R 6.5)
    static constexpr double kPickupMin = 0.01, kPickupMax = 0.5;
    static constexpr float kStartPhase = (float) (-kPi / 2.0);

    static double clampPluck (double p) noexcept  { return std::isfinite (p) ? std::clamp (p, kPluckMin, kPluckMax) : 0.2; }
    static double clampPickup (double q) noexcept { return std::isfinite (q) ? std::clamp (q, kPickupMin, kPickupMax) : 0.12; }

    // Raw idealised products E_k P_k for k = 1..n (no normalisation). For tests and inspection.
    static void raw (double p, double q, int n, double* out) noexcept
    {
        p = clampPluck (p); q = clampPickup (q);
        for (int k = 1; k <= n; ++k)
        {
            const double e = std::sin (kPi * k * p) / ((double) k * k * p * (1.0 - p));
            out[k - 1] = e * std::sin (kPi * k * q);
        }
    }

    // Unit-energy pluck x pickup amplitudes. Falls back to the fundamental alone if everything cancels.
    static void pluckPickup (double p, double q, int n, float* amp) noexcept
    {
        double a[64] {};
        n = std::clamp (n, 1, 64);
        raw (p, q, n, a);
        double e = 0.0;
        for (int k = 0; k < n; ++k) e += a[k] * a[k];
        if (! (e > 1.0e-24)) { for (int k = 0; k < n; ++k) amp[k] = k == 0 ? 1.0f : 0.0f; return; }
        const double s = 1.0 / std::sqrt (e);
        for (int k = 0; k < n; ++k) amp[k] = (float) (a[k] * s);
    }

    // Ablation "modal synthesis only" (R 13.7 A): a neutral 1/k spectrum, unit energy.
    static void neutral (int n, float* amp) noexcept
    {
        double e = 0.0;
        for (int k = 1; k <= n; ++k) e += 1.0 / ((double) k * k);
        const double s = 1.0 / std::sqrt (e);
        for (int k = 1; k <= n; ++k) amp[k - 1] = (float) (s / k);
    }

    static float velocityGain (float velocity, float gamma) noexcept
    {
        const float v = std::isfinite (velocity) ? std::clamp (velocity, 0.0f, 1.0f) : 1.0f;
        const float g = std::isfinite (gamma) ? std::clamp (gamma, 0.25f, 4.0f) : 1.0f;
        return std::pow (v, g);
    }
};
} // namespace xe::scme
