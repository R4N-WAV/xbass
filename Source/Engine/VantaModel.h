// VANTA - the physical laws of the engine as pure, testable functions (no state, no JUCE).
//
// Every equation used by the voice lives here so the tests can check the implementation against the
// specification (Documentation/VANTA_DSP_ARCHITECTURE.md, which cites the spec section for each law).
//
//   string     f_k   = k f0 sqrt((1 + B k^2) / (1 + B))           stiff string, fundamental pinned to f0
//              sigma = sigma0 + sigma2 f^2   [1/s]                 frequency-dependent loss rate
//              T60   = ln(1000) / sigma,  r = exp(-sigma / fs)
//   excitation pluck  q_k(0)  ~ sin(k pi p) / k^2                  released displacement (rest velocity)
//              strike q'_k(0) ~ sin(k pi p)  -> q_k ~ sin(k pi p)/k  initial velocity
//              contact: Gaussian spatial window, sigma_c = c / sqrt(12)  (RMS width of a contact of width c)
//   pickup     C_k = sin(k pi q) * exp(-(k pi sigma_w)^2 / 2) * s_k / w_1 * H_LC(j w_k)
//              magnetic pickup = string velocity at the pickup (s_k = -sigma_k + j w_k), filtered by the
//              coil inductance / load capacitance resonance H_LC.
//   nonlinear  N(x) = x / sqrt(1 + (g x)^2)    first-order ADAA has the exact closed form
//              (F(a) - F(b)) / (a - b) = (a + b) / (sqrt(1 + g^2 a^2) + sqrt(1 + g^2 b^2))
#pragma once
#include "DspUtil.h"
#include <array>
#include <complex>

namespace xe::vanta
{
constexpr int    kMaxModes     = 128;    // compile-time ceiling (High quality); padded to a multiple of kLanes
constexpr int    kLanes        = 8;      // SIMD lane group used by the modal kernel (8 floats = one AVX register)
constexpr int    kLayers       = 3;      // independent excitation layers per voice (spec 6.3)
constexpr int    kControlBlock = 16;     // samples per control update, counted from note-on (block-size invariant)
constexpr double kLn1000       = 6.907755278982137;
constexpr double kModeLimit    = 0.45;   // x fs: modes at or above are never excited and are muted
constexpr double kModeFade     = 0.40;   // x fs: raised-cosine fade begins
constexpr double kT60Max       = 8.0;    // s, spec 7.2 upper bound
constexpr double kT60Min       = 0.005;  // s, fastest loss allowed (keeps every radius well-defined)
constexpr double kMaxInharm    = 4.0e-4; // B ceiling (bass strings measure ~1e-5 .. 4e-4)
constexpr double kPickupQ      = 1.5;    // loaded passive bass pickup resonance Q (internal, not exposed)
constexpr double kTensionMax   = 0.0104; // max relative pitch rise at depth 1 and reference energy (~ +18 cents)
constexpr double kCalibSlopeDb = 0.0;    // note-range calibration slope, dB per 2 octaves (set from measurement)

using cplx = std::complex<double>;

//==============================================================================
// String
inline double modeFrequency (double f0, int k, double B) noexcept
{
    const double kk = (double) k;
    return kk * f0 * std::sqrt ((1.0 + B * kk * kk) / (1.0 + B));
}

struct LossModel { double sigma0 = 1.5, sigma2 = 0.0; };   // sigma(f) = sigma0 + sigma2 f^2, 1/s

// t60Low: decay time as f -> 0. t60At1k: decay time at 1 kHz (<= t60Low). Both clamped to [kT60Min, kT60Max].
inline LossModel lossModel (double t60Low, double t60At1k) noexcept
{
    const double lo = std::clamp (std::isfinite (t60Low) ? t60Low : 4.0, kT60Min, kT60Max);
    const double hi = std::clamp (std::isfinite (t60At1k) ? t60At1k : lo, kT60Min, lo);
    LossModel m;
    m.sigma0 = kLn1000 / lo;
    m.sigma2 = std::max (0.0, (kLn1000 / hi - m.sigma0) / 1.0e6);
    return m;
}

inline double lossRate (const LossModel& m, double f) noexcept
{
    return std::min (m.sigma0 + m.sigma2 * f * f, kLn1000 / kT60Min);
}

inline double t60For (const LossModel& m, double f) noexcept { return kLn1000 / lossRate (m, f); }

// User "Damping" 0..1 -> T60 at 1 kHz, log-interpolated from t60Low (no extra HF loss) to 30 ms.
inline double t60At1kFromDamping (double t60Low, double damping) noexcept
{
    const double d = std::clamp (damping, 0.0, 1.0);
    return std::exp ((1.0 - d) * std::log (std::max (t60Low, kT60Min)) + d * std::log (0.03));
}

// 1 - r for r = exp(-x), x = sigma / fs >= 0, without cancellation. Series for small x (relative error < x^5/720,
// i.e. < 2e-18 below 1e-3), expm1 otherwise. Returned value is in (0, 1].
inline double decayFromRate (double x) noexcept
{
    if (! (x > 0.0)) return 1.0e-12;                   // keeps r strictly below 1 even for "no loss"
    if (x < 1.0e-3) return x * (1.0 - x * (0.5 - x * (1.0 / 6.0 - x * (1.0 / 24.0 - x / 120.0))));
    return -std::expm1 (-x);
}

// Coefficients of z[n+1] = z[n] + a z[n], a = r e^{jw} - 1, from d = 1 - r and w, evaluated without subtracting
// nearly equal numbers: 1 - cos w = 2 sin^2(w/2) (spec 3.2).
struct Rotation { double ar, ai; };
inline Rotation rotation (double d, double w) noexcept
{
    const double s = std::sin (0.5 * w);
    const double gam = 2.0 * s * s;                    // 1 - cos w
    return { -(d + gam) + d * gam, (1.0 - d) * std::sin (w) };
}

inline double nyquistGain (double f, double fs) noexcept
{
    const double x = f / fs;
    if (! (x < kModeLimit)) return 0.0;
    if (x <= kModeFade) return 1.0;
    return 0.5 * (1.0 + std::cos (kPi * (x - kModeFade) / (kModeLimit - kModeFade)));
}

//==============================================================================
// Excitation (spec 4). Positions are normalised to the string length, measured from the bridge.
constexpr double kPluckMin = 0.03, kPluckMax = 0.5, kPickupMin = 0.03, kPickupMax = 0.35;

// Contact width (fraction of string length) from the 0..1 "Contact" control and velocity: soft finger 8 %,
// hard pick 0.3 %; harder playing narrows the effective contact by up to x3 (velTone = 1), softer widens it.
inline double contactWidth (double contact, double velocity, double velTone) noexcept
{
    const double c0 = 0.08 * std::pow (0.003 / 0.08, std::clamp (contact, 0.0, 1.0));
    const double v = std::clamp (velocity, 0.0, 1.0);
    return c0 * std::pow (3.0, -std::clamp (velTone, 0.0, 1.0) * (2.0 * v - 1.0));
}

inline double gaussianWindow (int k, double width) noexcept   // spatial window of RMS width width/sqrt(12)
{
    const double x = (double) k * kPi * width / std::sqrt (12.0);
    return std::exp (-0.5 * x * x);
}

// Finite release time of the contact (spec 4.3 "force/velocity-informed"): the string is let go (or struck) over T
// seconds, not instantly. The string slips off the finger/pick with a kink, so the release behaves like a second-order
// low-pass on the modal amplitudes: W(x) = 1 / (1 + (x / 0.73)^2), x = f_k T (-6 dB at f = 0.73 / T, -12 dB/oct
// above). A smooth (Hann) force pulse was evaluated first: its 1/x^3 roll-off with notches removed everything above
// ~3 kHz from finger strikes (-52 dB at 7 kHz), which no recorded finger-style bass shows.
inline double contactSpectrum (double f, double T) noexcept
{
    const double x = std::abs (f * T) / 0.73;
    return 1.0 / (1.0 + x * x);
}

struct StrikeShape
{
    double pluck = 0.23;   // p
    double strike = 0.15;  // 0 = released displacement (pluck) .. 1 = initial velocity (strike/slap)
    double contact = 0.02; // contact width actually used (velocity-dependent)
    double contactRef = 0.02;   // contact width at the reference velocity (normalisation, keeps velocity monotonic)
    double releaseT = 0.0;      // contact release time actually used (s)
    double releaseTRef = 0.0;   // at the reference velocity
};

// Initial modal states z_k(0) for k = 1..n (0-based out[k-1]) in displacement units. Normalised so that
// sum_k (k |z_k|)^2 = 1 at the reference contact width (spec 4.2: position changes timbre, not level). Modes
// with lossRate sigma[k] get the exact rest-velocity correction for a released pluck: Re(s z) = 0 at t = 0.
// sigma / omega may be null (then the correction is skipped).
inline void strikeStates (const StrikeShape& sh, int n, const double* sigma, const double* omega, cplx* out) noexcept
{
    n = std::clamp (n, 0, kMaxModes);
    const double p = std::clamp (std::isfinite (sh.pluck) ? sh.pluck : 0.17, kPluckMin, kPluckMax);
    const double beta = std::clamp (std::isfinite (sh.strike) ? sh.strike : 0.0, 0.0, 1.0);
    // sin(k pi p) by Chebyshev recurrence (double, n <= 64: error ~1e-14)
    double sk[kMaxModes + 1] {};
    {
        const double c2 = 2.0 * std::cos (kPi * p);
        double s0 = 0.0, s1 = std::sin (kPi * p);
        for (int k = 1; k <= n; ++k) { sk[k] = s1; const double s2 = c2 * s1 - s0; s0 = s1; s1 = s2; }
    }
    auto fk = [&] (int k) { return omega != nullptr ? omega[k - 1] / kTwoPi : 0.0; };
    double ePl = 0.0, eSt = 0.0;
    for (int k = 1; k <= n; ++k)
    {
        const double w = gaussianWindow (k, sh.contactRef) * contactSpectrum (fk (k), sh.releaseTRef);
        const double pl = sk[k] / ((double) k * k) * w, st = sk[k] / (double) k * w;
        ePl += (k * pl) * (k * pl); eSt += (k * st) * (k * st);
    }
    const double gPl = ePl > 1.0e-30 ? std::cos (0.5 * kPi * beta) / std::sqrt (ePl) : 0.0;   // equal-power mix
    const double gSt = eSt > 1.0e-30 ? std::sin (0.5 * kPi * beta) / std::sqrt (eSt) : 0.0;
    for (int k = 1; k <= n; ++k)
    {
        const double w = gaussianWindow (k, sh.contact) * contactSpectrum (fk (k), sh.releaseT);
        const double pl = gPl * sk[k] / ((double) k * k) * w;
        const double st = gSt * sk[k] / (double) k * w;
        const double corr = (sigma != nullptr && omega != nullptr && omega[k - 1] > 0.0) ? sigma[k - 1] / omega[k - 1] : 0.0;
        // pluck: q(0) = pl, q'(0) = 0  -> z = pl (1 - j sigma/w).  strike: q(0) = 0, q'(0) = w st -> z = -j st
        out[k - 1] = cplx (pl, -pl * corr - st);
    }
}

//==============================================================================
// Pickup / sensing (spec 5)
enum class Sensing : int { displacement = 0, velocity, magnetic };

struct PickupShape
{
    double position = 0.155;  // q
    double width = 0.04;      // aperture width (fraction of string)
    double toneHz = 3500.0;   // LC resonance
    Sensing sensing = Sensing::magnetic;
};

inline cplx lcResponse (double f, double fc) noexcept   // H(s) = wc^2 / (s^2 + s wc / Q + wc^2), s = j 2 pi f
{
    const double x = f / std::max (1.0, fc);
    return 1.0 / cplx (1.0 - x * x, x / kPickupQ);
}

// Complex sensing weights C_k (0-based) for modes with frequency f[k], loss rate sigma[k], fundamental f0, plus
// the Nyquist fade. Normalised so that sum_k |C_k / k|^2 (velocity) or sum_k |C_k / k^2|^2 (displacement) = 1 on
// the Nyquist-free set: i.e. a reference 1/k^2 string spectrum gives the same energy at every pickup setting.
inline void sensingWeights (const PickupShape& pu, int n, const double* f, const double* sigma, double f0, double fs, cplx* out) noexcept
{
    n = std::clamp (n, 0, kMaxModes);
    const double q = std::clamp (std::isfinite (pu.position) ? pu.position : 0.16, kPickupMin, kPickupMax);
    const double w1 = kTwoPi * std::max (1.0, f0);
    const double c2 = 2.0 * std::cos (kPi * q);
    double s0 = 0.0, s1 = std::sin (kPi * q), norm = 0.0;
    for (int k = 1; k <= n; ++k)
    {
        const double sq = s1;
        { const double s2 = c2 * s1 - s0; s0 = s1; s1 = s2; }
        const double spatial = sq * gaussianWindow (k, std::clamp (pu.width, 0.0, 0.2));
        cplx c (spatial, 0.0);
        double ref = 1.0 / ((double) k * k);   // reference displacement spectrum
        if (pu.sensing != Sensing::displacement)
        {
            c *= cplx (-sigma[k - 1], kTwoPi * f[k - 1]) / w1;   // velocity = Re(s z), scaled to the fundamental
            ref *= (double) k;
            if (pu.sensing == Sensing::magnetic) c *= lcResponse (f[k - 1], pu.toneHz);
        }
        norm += std::norm (c) * ref * ref;
        out[k - 1] = c * nyquistGain (f[k - 1], fs);
    }
    const double g = norm > 1.0e-30 ? 1.0 / std::sqrt (norm) : 0.0;
    for (int k = 0; k < n; ++k) out[k] *= g;
}

// Strike loudness calibration (spec 4.2, 5.4, 12). Early sensed loudness of a strike: each mode's sensed power
// |C_k z_k|^2 weighted by the fraction of a T-second window it lasts, (1 - e^{-2 sigma T}) / (2 sigma T). The voice
// scales each new strike so the reference-velocity strike has the same early loudness for every pluck position,
// strike mix, pickup position/width/tone, sensing model and note: those controls change timbre, not level.
constexpr double kLoudnessWindow = 0.5;
constexpr double kStrikeLoudness = 0.15;   // early RMS x sqrt(2) of a reference-velocity strike, before level/output
inline double earlyLoudness (const cplx* z, const cplx* c, const double* sigma, int n) noexcept
{
    double e = 0.0;
    for (int k = 0; k < n; ++k)
    {
        const double x = 2.0 * std::max (sigma[k], 1.0e-6) * kLoudnessWindow;
        e += std::norm (c[k] * z[k]) * (-std::expm1 (-x) / x);
    }
    return e;
}

//==============================================================================
// Velocity (spec 9): every mapping is bounded and monotonic in velocity.
inline double velocityAmplitude (double v, double dynamics) noexcept   // A(v) = v^gamma, gamma = 2 * dynamics
{
    const double vn = std::clamp (std::isfinite (v) ? v : 1.0, 0.0, 1.0);
    return std::pow (vn, 2.0 * std::clamp (dynamics, 0.0, 1.0));
}
inline double velocityDriveDb (double v, double velTone) noexcept       // -4 .. +4 dB around velocity 0.5
{
    return 8.0 * std::clamp (velTone, 0.0, 1.0) * (std::clamp (v, 0.0, 1.0) - 0.5);
}
// Contact release time: 3 ms soft finger .. 0.15 ms pick; harder playing releases faster: x 3^(velTone (1 - 2 v)),
// i.e. a x3 span each way at velTone = 1. Used for the release spectrum and for the onset ramp of the layer.
inline double contactTimeSeconds (double contact, double v, double velTone) noexcept
{
    const double t = 0.003 * std::pow (0.05, std::clamp (contact, 0.0, 1.0));
    return t * std::pow (3.0, std::clamp (velTone, 0.0, 1.0) * (1.0 - 2.0 * std::clamp (v, 0.0, 1.0)));
}

//==============================================================================
// Nonlinearity (spec 10.3): algebraic sigmoid, unity small-signal gain, output bound 1/g.
inline double saturate (double x, double g) noexcept { return x / std::sqrt (1.0 + g * g * x * x); }

// Exact first-order ADAA: mean of saturate() over the segment [b, a]. No ill-conditioned branch exists.
inline double saturateAdaa (double a, double b, double g) noexcept
{
    return (a + b) / (std::sqrt (1.0 + g * g * a * a) + std::sqrt (1.0 + g * g * b * b));
}

// 0.5.1: second-order ADAA (Bilbao et al. 2017) for N. F1' = N, F2' = F1:
//   F1(x) = (sqrt(1+(gx)^2) - 1) / g^2 = x^2 / (sqrt(1+(gx)^2) + 1)
//   F2(x) = [x sqrt(1+(gx)^2) + asinh(gx)/g - 2x] / (2 g^2)           (g -> 0: x^3/6; small gx: series)
//   y[n] = 2 / (x0 - x2) [ F2[x0,x1] - F2[x1,x2] ],  F2[a,b] = (F2(a) - F2(b)) / (a - b)  (centred on x1: 1 sample delay)
// Ill-conditioned nodes fall back to the first divided difference F1 at the midpoint / N at the weighted centre.
inline double adaaF1 (double x, double g) noexcept { return x * x / (std::sqrt (1.0 + g * g * x * x) + 1.0); }
inline double adaaF2 (double x, double g) noexcept
{
    const double u = g * x;
    if (std::abs (u) < 2.0e-3) return x * x * x * (1.0 / 6.0 - u * u / 40.0);
    return (x * std::sqrt (1.0 + u * u) + std::asinh (u) / g - 2.0 * x) / (2.0 * g * g);
}
struct Adaa2
{
    double x1 = 0, x2 = 0, f21 = 0, f22 = 0;
    void reset() noexcept { x1 = x2 = f21 = f22 = 0; }
    inline double process (double x0, double g) noexcept
    {
        const double f20 = adaaF2 (x0, g);
        auto d1 = [&] (double a, double b, double fa, double fb) { return std::abs (a - b) > 1.0e-5 ? (fa - fb) / (a - b) : adaaF1 (0.5 * (a + b), g); };
        double y;
        if (std::abs (x0 - x2) > 1.0e-3) y = 2.0 * (d1 (x0, x1, f20, f21) - d1 (x1, x2, f21, f22)) / (x0 - x2);
        else y = saturate ((x0 + 4.0 * x1 + x2) / 6.0, g);   // same smoothing kernel as the linear limit of ADAA2
        x2 = x1; f22 = f21; x1 = x0; f21 = f20;
        return y;
    }
};

// Make-up gain: half of the RMS lost by a sine of amplitude aRef in dB (geometric compensation), so drive adds
// density without a large loudness jump and without restoring peaks the stage removed (spec 10.5).
constexpr double kDriveRef = 0.12;
inline double driveMakeup (double g) noexcept { return std::pow (1.0 + (g * kDriveRef) * (g * kDriveRef), 0.25); }
} // namespace xe::vanta
