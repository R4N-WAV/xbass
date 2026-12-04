// VANTA 0.4 - the laws of the synth generators (808 / SUSTAIN / DIGITAL) as pure, testable functions and tables.
// Specification: VANTA_DSP_Research_and_Architecture_0.4.0.md (sections 5-8); long form in
// Documentation/VANTA_DSP_ARCHITECTURE.md, part II. Every equation the synth voice uses lives here so tests can compare
// the voice against these references.
//
//   pitch      c(t) = c_f e^{-t/tau_f} + c_s e^{-t/tau_s}  [cents],  f(t) = f_target 2^{c/1200}             (5.2)
//              phase += (f[n] + f[n+1]) / (2 fs)  (midpoint; phase is never f * t)
//   amplitude  E(t) = w e^{-2 s_p t} + (1-w) e^{-2 s_b t},  A_dec = sqrt(E),  s = ln(1000) / T60               (5.3)
//              held: A = S + (1 - S) A_dec  (converges to the sustain level S, never re-excited)
//   residual   a_k = q_k k^{-beta(t)} W(k f / fs) / n_ref,  beta(t) = beta_d - (beta_d - beta_b) e^{-t/tau}      (5.4)
//   taper      W(u) = 1 (u <= 0.40), raised cosine to 0 at u = 0.48
//   drive      projection: for b = A sin(theta) and shaper f, the shaped signal's harmonics relative to its own
//              fundamental, T_k(a) = B_k(a) / B_1(a), a = g A (B_k = Fourier coefficients of f(a sin t)).
//              Output b + A sum_{k>=2} T_k(gA) basis_k(theta): fundamental exactly b, every partial below 0.48 fs  (8.2)
//   tables     residual spectra (k >= 2) as mip-mapped single-cycle tables built by inverse FFT outside the audio
//              thread; level j holds harmonics <= 2^(j+1); two levels are crossfaded by log2(0.45 fs / f)        (6.1)
#pragma once
#include "DspUtil.h"
#include <array>
#include <algorithm>
#include <complex>
#include <vector>

namespace xe::synth
{
constexpr double kLn1000 = 6.907755278982137;
constexpr int    kResidualHarm = 24;   // explicit additive partials of the 808 residual (k = 2..24)
constexpr int    kDriveHarm = 16;      // drive projection harmonics k = 2..16
constexpr int    kBasisHarm = 24;      // basis sin/cos(k theta) computed per sample, k <= kBasisHarm

// Nyquist taper (5.4): u = k f / fs.
inline double taper (double u) noexcept
{
    if (! (u < 0.48)) return 0.0;
    if (u <= 0.40) return 1.0;
    return 0.5 + 0.5 * std::cos (kPi * (u - 0.40) / 0.08);
}

inline double sigmaForT60 (double t60) noexcept { return kLn1000 / std::max (t60, 1.0e-4); }

// Dual-time pitch trajectory (5.2), cents. Exact closed form (oracle) and the per-sample recurrence the voice runs.
struct PitchTrajectory
{
    double cFast = 0, cSlow = 0, rFast = 0, rSlow = 0;
    void start (double fastCents, double fastTauS, double slowCents, double slowTauS, double fs) noexcept
    {
        cFast = fastCents; cSlow = slowCents;
        rFast = std::exp (-1.0 / (fs * std::max (fastTauS, 1.0e-5)));
        rSlow = std::exp (-1.0 / (fs * std::max (slowTauS, 1.0e-5)));
    }
    double cents() const noexcept { return cFast + cSlow; }
    void advance() noexcept { cFast *= rFast; cSlow *= rSlow; if (std::abs (cFast) < 1.0e-9) cFast = 0; if (std::abs (cSlow) < 1.0e-9) cSlow = 0; }
    static double at (double t, double fastCents, double fastTauS, double slowCents, double slowTauS) noexcept
    { return fastCents * std::exp (-t / fastTauS) + slowCents * std::exp (-t / slowTauS); }
};

// Energy reservoir (5.3): two energy decays mixed in energy, so A(0) = 1 for every w.
struct Reservoir
{
    double ep = 0, eb = 0, rp = 1, rb = 1, w = 0;
    void start (double share, double punchT60, double bodyT60, double fs) noexcept
    {
        w = std::clamp (share, 0.0, 1.0); ep = eb = 1.0;
        rp = std::exp (-2.0 * sigmaForT60 (punchT60) / fs);
        rb = std::exp (-2.0 * sigmaForT60 (bodyT60) / fs);
    }
    // restart from a current amplitude a0 (phase-continuous retrigger): both stores hold a0^2
    void restartFrom (double a0) noexcept { ep = eb = a0 * a0; }
    double amp() const noexcept { return std::sqrt (std::max (0.0, w * ep + (1.0 - w) * eb)); }
    void advance() noexcept { ep *= rp; eb *= rb; if (ep < 1.0e-30) ep = 0; if (eb < 1.0e-30) eb = 0; }
    static double at (double t, double share, double punchT60, double bodyT60) noexcept
    {
        const double e = share * std::exp (-2.0 * sigmaForT60 (punchT60) * t) + (1.0 - share) * std::exp (-2.0 * sigmaForT60 (bodyT60) * t);
        return std::sqrt (e);
    }
};

// 808 harmonic residual exponent (5.4).
inline double residualBeta (double t, double betaDark, double betaBright, double tau) noexcept
{
    return betaDark - (betaDark - betaBright) * std::exp (-t / std::max (tau, 1.0e-4));
}

// ln k table for k^-beta = exp(-beta ln k) without pow in the control loop
inline const std::array<double, kBasisHarm + 1>& lnK()
{
    static const std::array<double, kBasisHarm + 1> t = [] { std::array<double, kBasisHarm + 1> a {}; for (int k = 1; k <= kBasisHarm; ++k) a[(size_t) k] = std::log ((double) k); return a; }();
    return t;
}

//==============================================================================
// Drive projection table (8.2). Two shapers: symmetric f(x) = tanh x, asymmetric f(x) = tanh(x + c) - tanh c.
// f(a sin t) is symmetric about t = pi/2, so it contains sin(k t) for odd k and cos(k t) for even k (plus DC, which is
// never synthesised). T_k(a) = B_k / B_1 is stored for k = 2..kDriveHarm on a log-like grid of a.
struct DriveTable
{
    static constexpr int kA = 160;          // grid points
    static constexpr double kA0 = 0.04;     // grid: a = kA0 (2^u - 1), u uniform
    static constexpr double kAMax = 80.0;
    static constexpr double kAsymBias = 0.6;
    std::vector<float> t;                   // [shape 0/1][kA][kDriveHarm - 1]
    double uMax = 0;

    static double shaper (int shape, double x) noexcept { return shape == 0 ? std::tanh (x) : std::tanh (x + kAsymBias) - std::tanh (kAsymBias); }

    // Reference projection by trapezoidal quadrature (spectrally accurate for this smooth periodic integrand).
    // out[k] = B_k(a) for k = 0..K (k = 0: DC); odd k -> sin coefficient, even k -> cos coefficient.
    static void project (int shape, double a, int K, int N, double* out) noexcept
    {
        for (int k = 0; k <= K; ++k) out[k] = 0.0;
        for (int n = 0; n < N; ++n)
        {
            const double th = kTwoPi * (n + 0.5) / N, y = shaper (shape, a * std::sin (th));
            out[0] += y / N;
            for (int k = 1; k <= K; ++k) out[k] += 2.0 * y * ((k & 1) ? std::sin (k * th) : std::cos (k * th)) / N;
        }
    }

    DriveTable()
    {
        uMax = std::log2 (1.0 + kAMax / kA0);
        t.assign ((size_t) (2 * kA * (kDriveHarm - 1)), 0.0f);
        double B[kDriveHarm + 1];
        for (int s = 0; s < 2; ++s)
            for (int i = 0; i < kA; ++i)
            {
                const double a = kA0 * (std::exp2 (uMax * i / (kA - 1)) - 1.0);
                if (a <= 0.0) continue;
                project (s, a, kDriveHarm, 1024, B);
                for (int k = 2; k <= kDriveHarm; ++k)
                    t[(size_t) ((s * kA + i) * (kDriveHarm - 1) + (k - 2))] = (float) (B[k] / B[1]);
            }
    }
    static const DriveTable& get() { static const DriveTable d; return d; }

    // T_k(a) for k = 2..kDriveHarm into out[0 .. kDriveHarm-2], asymmetric share mixed linearly (a musical control).
    void lookup (double a, double asym, float* out) const noexcept
    {
        const double u = std::clamp (std::log2 (1.0 + std::max (a, 0.0) / kA0) / uMax * (kA - 1), 0.0, (double) (kA - 1));
        const int i0 = std::min ((int) u, kA - 2); const float fr = (float) (u - i0);
        const float as = (float) std::clamp (asym, 0.0, 1.0);
        for (int k = 0; k < kDriveHarm - 1; ++k)
        {
            auto at = [&] (int s, int i) { return t[(size_t) ((s * kA + i) * (kDriveHarm - 1) + k)]; };
            const float sy = at (0, i0) + fr * (at (0, i0 + 1) - at (0, i0));
            const float an = at (1, i0) + fr * (at (1, i0 + 1) - at (1, i0));
            out[k] = sy + as * (an - sy);
        }
    }
};

//==============================================================================
// Spectral frames: H1 = 1 (the fundamental is generated exactly, outside the tables); residual amplitudes a_k and
// phases ph_k for k = 2..kFrameHarm, basis sin(k theta + ph_k).
constexpr int kFrameHarm = 512;
struct Frame { std::array<float, kFrameHarm + 1> a {}, ph {}; };

enum class Family : int { sine = 0, triangle, saw, square, pulse, hollow, wood, nasal, glass, keys, count };
constexpr int kFramesPerFamily[(int) Family::count] = { 3, 3, 3, 3, 3, 4, 4, 4, 4, 4 };

inline double formantDb (double k, double kc, double gainDb, double octaves = 0.6) noexcept
{
    const double x = std::log2 (k / kc) / octaves;
    return gainDb * std::exp (-0.5 * x * x);
}

// The spectral families (6.1, 7). Sustained families order frames soft -> classic -> edgy (shape 0 / 0.5 / 1);
// digital families order attack frames F0 (0 ms) .. F3 (sustain, 120 ms at tone time 40 ms).
inline Frame makeFrame (Family fam, int f)
{
    Frame F;
    auto put = [&] (int k, double a, double ph) { F.a[(size_t) k] = (float) a; F.ph[(size_t) k] = (float) ph; };
    const double sawPh = 0.0;   // (-1)^{k+1} carried in the sign
    for (int k = 2; k <= kFrameHarm; ++k)
    {
        const double kk = k; const bool odd = (k & 1) != 0;
        const double alt = odd ? 1.0 : -1.0;
        switch (fam)
        {
            case Family::sine:
            {
                const double h2[3] = { 0.0, 0.18, 0.32 }, h3[3] = { 0.0, 0.06, 0.16 }, h4[3] = { 0.0, 0.0, 0.07 }, h5[3] = { 0.0, 0.0, 0.03 };
                const double v = k == 2 ? h2[f] : k == 3 ? h3[f] : k == 4 ? h4[f] : k == 5 ? h5[f] : 0.0;
                put (k, v, odd ? 0.0 : kPi / 2);   // even support in cosine phase: a warm asymmetric push
                break;
            }
            case Family::triangle:
                if (f == 0) put (k, odd ? (((k - 1) / 2) % 2 ? -1.0 : 1.0) / std::pow (kk, 2.6) : 0.0, 0.0);
                else if (f == 1) put (k, odd ? (((k - 1) / 2) % 2 ? -1.0 : 1.0) / (kk * kk) : 0.0, 0.0);
                else put (k, alt / std::pow (kk, 1.5), sawPh);
                break;
            case Family::saw:
            {
                const double beta[3] = { 1.6, 1.0, 0.8 };
                put (k, alt / std::pow (kk, beta[f]), sawPh);
                break;
            }
            case Family::square:
                if (f == 0) put (k, odd ? 1.0 / std::pow (kk, 1.5) : 0.0, 0.0);
                else if (f == 1) put (k, odd ? 1.0 / kk : 0.0, 0.0);
                else put (k, odd ? 1.0 / kk : 0.15 / kk, odd ? 0.0 : kPi / 2);
                break;
            case Family::pulse:
            {
                // pulse of duty d centred on the fundamental's crest: a_k = sin(pi k d) / (k sin(pi d)), phase (1 - k) pi / 2
                const double d[3] = { 0.5, 0.3, 0.12 };
                put (k, std::sin (kPi * kk * d[f]) / (kk * std::sin (kPi * d[f])), (1.0 - kk) * kPi / 2);
                break;
            }
            case Family::hollow:
            {
                const double beta[4] = { 0.6, 0.9, 1.2, 1.45 }, kc[4] = { 9, 7, 5, 3 }, g[4] = { 8, 6, 4, 2 };
                put (k, alt * (odd ? 1.0 : 0.1) * std::pow (kk, -beta[f]) * std::pow (10.0, formantDb (kk, kc[f], g[f]) / 20), sawPh);
                break;
            }
            case Family::wood:
            {
                const double beta[4] = { 0.7, 1.3, 1.9, 2.4 }, kc[4] = { 11, 6, 3, 2 }, g[4] = { 10, 6, 4, 4 };
                put (k, alt * std::pow (kk, -beta[f]) * std::pow (10.0, formantDb (kk, kc[f], g[f], 0.4) / 20), sawPh);
                break;
            }
            case Family::nasal:
            {
                const double beta[4] = { 0.5, 0.8, 1.0, 1.1 }, kc[4] = { 8, 7, 6, 6 }, g[4] = { 14, 12, 10, 9 };
                put (k, alt * (odd ? 1.0 : 0.7) * std::pow (kk, -beta[f]) * std::pow (10.0, formantDb (kk, kc[f], g[f], 0.35) / 20) * 0.35, sawPh);
                break;
            }
            case Family::glass:
            {
                const double beta[4] = { 0.4, 0.6, 0.85, 1.0 };
                const bool oct = (k & (k - 1)) == 0;   // 2, 4, 8, 16 ...
                put (k, std::pow (kk, -beta[f]) * (oct ? 2.0 : 0.5) * 0.6, oct ? kPi / 2 : 0.0);
                break;
            }
            case Family::keys:
            {
                if (f == 3) { put (k, k == 2 ? 0.25 : k == 3 ? 0.08 : 0.0, k == 2 ? kPi / 2 : 0.0); break; }
                const double beta[3] = { 0.6, 1.4, 2.4 }, g[3] = { 6, 3, 0 };
                put (k, alt * std::pow (kk, -beta[f]) * std::pow (10.0, formantDb (kk, 12, g[f]) / 20), sawPh);
                break;
            }
            default: break;
        }
    }
    // DIGITAL families: Schroeder-type phase offsets -pi k (k - 1) / 32 lower the crest factor of the attack frames (same offset
    // in every frame of a family, so frame crossfades never cancel). Analog families keep their textbook phases.
    if ((int) fam >= (int) Family::hollow)
        for (int k = 2; k <= kFrameHarm; ++k) F.ph[(size_t) k] = (float) std::remainder ((double) F.ph[(size_t) k] - kPi * k * (k - 1) / 32.0, kTwoPi);
    // bound the residual norm (6.2): RMS of the residual at most 2x the fundamental's
    double n2 = 0; for (int k = 2; k <= kFrameHarm; ++k) n2 += (double) F.a[(size_t) k] * F.a[(size_t) k];
    if (n2 > 4.0) { const float s = (float) (2.0 / std::sqrt (n2)); for (auto& v : F.a) v *= s; }
    return F;
}

//==============================================================================
// Mip-mapped residual tables. Level j (0..kLevels-1) holds harmonics k = 2..2^(j+1) (k / N <= 1/8 at the top level,
// so 4-point Hermite interpolation stays accurate); a raised-cosine taper over the top quarter of each level.
struct WaveBank
{
    static constexpr int N = 4096, kLevels = 9, kGuard = 4;
    static constexpr int kStride = N + kGuard;
    std::vector<float> data;                 // [frame][level][kStride]
    std::array<int, (int) Family::count> firstFrame {};
    int frames = 0;
    std::vector<double> lowA, lowPh;         // 0.5.0 lock candidate: frame coefficients k = 0..3 ([frame * 4 + k])

    static int levelHarmonics (int j) noexcept { return 2 << j; }
    static double levelTaper (int k, int K) noexcept
    {
        const double x = (double) k / K;
        return x <= 0.75 ? 1.0 : 0.5 + 0.5 * std::cos (kPi * (x - 0.75) / 0.25 * 0.999);
    }

    WaveBank()
    {
        for (int f = 0; f < (int) Family::count; ++f) { firstFrame[(size_t) f] = frames; frames += kFramesPerFamily[f]; }
        data.assign ((size_t) frames * kLevels * kStride, 0.0f);
        lowA.assign ((size_t) frames * 4, 0.0); lowPh.assign ((size_t) frames * 4, 0.0);
        std::vector<std::complex<double>> X (N);
        for (int fam = 0; fam < (int) Family::count; ++fam)
            for (int f = 0; f < kFramesPerFamily[fam]; ++f)
            {
                const Frame F = makeFrame ((Family) fam, f);
                for (int k = 2; k <= 3; ++k) { lowA[(size_t) (firstFrame[(size_t) fam] + f) * 4 + (size_t) k] = F.a[(size_t) k]; lowPh[(size_t) (firstFrame[(size_t) fam] + f) * 4 + (size_t) k] = F.ph[(size_t) k]; }
                for (int j = 0; j < kLevels; ++j)
                {
                    const int K = levelHarmonics (j);
                    std::fill (X.begin(), X.end(), std::complex<double> (0.0));
                    // x[n] = sum a_k sin(2 pi k n / N + ph_k)  ->  X[k] = a_k e^{j(ph_k - pi/2)} N / 2, X[N-k] = conj
                    for (int k = 2; k <= K; ++k)
                    {
                        const double a = F.a[(size_t) k] * levelTaper (k, K);
                        const auto c = std::polar (a * N * 0.5, (double) F.ph[(size_t) k] - kPi / 2);
                        X[(size_t) k] = c; X[(size_t) (N - k)] = std::conj (c);
                    }
                    inverseFft (X);
                    float* t = table (firstFrame[(size_t) fam] + f, j);
                    for (int n = 0; n < N; ++n) t[n] = (float) X[(size_t) n].real();
                    for (int g = 0; g < kGuard; ++g) t[N + g] = t[g];   // wrap guard for interpolation
                }
            }
    }
    float* table (int frame, int level) noexcept { return data.data() + ((size_t) frame * kLevels + (size_t) level) * kStride; }
    const float* table (int frame, int level) const noexcept { return data.data() + ((size_t) frame * kLevels + (size_t) level) * kStride; }
    static const WaveBank& get() { static const WaveBank b; return b; }

    static void inverseFft (std::vector<std::complex<double>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double ang = 2.0 * kPi / (double) len;
            for (size_t i = 0; i < n; i += len)
                for (size_t j = 0; j < len / 2; ++j)
                {
                    const auto w = std::polar (1.0, ang * (double) j);
                    const auto u = a[i + j], v = a[i + j + len / 2] * w;
                    a[i + j] = u + v; a[i + j + len / 2] = u - v;
                }
        }
        for (auto& v : a) v /= (double) n;
    }

    // 4-point, 3rd-order Hermite at phase in [0, 1)
    static inline float read (const float* t, double phase) noexcept
    {
        const double x = phase * N;
        int i = (int) x; const float fr = (float) (x - i);
        i = (i - 1) & (N - 1);
        const float y0 = t[i], y1 = t[i + 1], y2 = t[i + 2], y3 = t[i + 3];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * fr + c2) * fr + c1) * fr + y1;
    }
};

// Mip choice for frequency f (Hz) at rate fs: tables lo / hi (hi has more harmonics) and the weight of hi.
// Both levels keep every harmonic below 0.45 fs; lo = -1 means the silent level below level 0.
struct MipChoice { int lo = -1, hi = 0; float wHi = 0; };
inline MipChoice chooseMip (double f, double fs) noexcept
{
    const double kAllowed = 0.45 * fs / std::max (f, 1.0e-3);
    const double l = std::log2 (std::max (kAllowed, 1.0));
    MipChoice m;
    if (l >= WaveBank::kLevels) { m.lo = WaveBank::kLevels - 1; m.hi = WaveBank::kLevels - 1; m.wHi = 1; return m; }
    const int j1 = (int) std::floor (l) - 1;   // 2^(j1+1) <= kAllowed
    m.hi = j1; m.lo = j1 - 1; m.wHi = (float) (l - std::floor (l));
    if (j1 < 0) { m.hi = -1; m.lo = -1; m.wHi = 0; }
    return m;
}

//==============================================================================
// Four-stage TPT low-pass with bounded tanh feedback (6.4): solve u + K tanh(G^4 u + S) - x = 0 (monotonic in u,
// derivative >= 1) by Newton inside the bracket [x - K, x + K]; stage states commit once after the solve.
struct Ladder
{
    double s[4] {};
    void reset() noexcept { for (auto& v : s) v = 0; }
    // g = tan(pi fc / fs), K = feedback (0..~3.9). Returns the 4th stage output.
    inline double tick (double x, double g, double K) noexcept
    {
        const double G = g / (1.0 + g), H = 1.0 - G;
        const double S = G * G * G * H * s[0] + G * G * H * s[1] + G * H * s[2] + H * s[3];
        const double G4 = G * G * G * G;
        double u = x / (1.0 + K * G4), lo = x - K, hi = x + K;   // linear solution as the first guess
        for (int it = 0; it < 8; ++it)
        {
            const double th = std::tanh (G4 * u + S);
            const double F = u + K * th - x;
            if (std::abs (F) < 1.0e-10) break;
            if (F > 0) hi = u; else lo = u;
            double un = u - F / (1.0 + K * G4 * (1.0 - th * th));
            if (! (un > lo && un < hi)) un = 0.5 * (lo + hi);
            u = un;
        }
        double y = u;
        for (auto& st : s) { const double yi = G * y + H * st; st = 2.0 * yi - st; y = yi; }
        return y;
    }
};

//==============================================================================
// 0.5.0 ladder candidates (VANTA_DSP_Research_and_Architecture_0.5.0.md section 2). Offline/harness candidates: the
// shipping path stays `Ladder::tick(...) * sqrt(1 + K)` (legacy) until a candidate wins numerically AND blind.
//
//   linear cascade  P(z) = [g (1 + z^-1) / ((1 + g) + (g - 1) z^-1)]^4,  P(1) = 1
//   A  input makeup        D = (1 + K) x, ordinary feedback tanh(y4)          linear DC gain (1 + K) / (1 + K) = 1
//   B  HP in the loop      D = x, feedback tanh(HP(y4)), HP = Hh (y4 - q)     DC gain 1 (the loop ignores DC)
//   C  parallel restore    D = x, ordinary feedback, out = y4 + K/(1+K) LP1(LP1(x)) at fr   DC gain 1/(1+K) + K/(1+K) = 1
// At K = 0 every candidate is the plain four-pole cascade (no makeup), sample for sample.
enum class LadderComp : int { legacySqrt = 0, inputMakeup, hpFeedback, parallelRestore };

// Scalar root oracle (bisection, independent of the Newton production path): solve u + K tanh(h (G4 u + S - q)) = D.
// The bracket [D - K, D + K] is valid for K >= 0 because |tanh| <= 1; F'(u) >= 1 for h >= 0.
inline double ladderSolveBisect (double D, double K, double G4, double S, double h, double q) noexcept
{
    double lo = D - K, hi = D + K;
    for (int i = 0; i < 56; ++i)
    {
        const double u = (lo + hi) * 0.5;
        const double y4 = G4 * u + S;
        const double error = u + K * std::tanh (h * (y4 - q)) - D;
        if (error > 0) hi = u;
        else lo = u;
    }
    return 0.5 * (lo + hi);
}

// TPT one-pole low-pass (trapezoidal), double state. hp = x - lp = Hh (x - s), Hh = 1 / (1 + g).
struct OnePoleTpt
{
    double s = 0;
    void reset() noexcept { s = 0; }
    inline double lp (double x, double g) noexcept { const double v = (x - s) * g / (1.0 + g); const double y = v + s; s = y + v; return y; }
};

struct LadderCandidate
{
    double s[4] {}, q = 0;           // four stage states; B: the HP pole state in the loop
    OnePoleTpt r1, r2;               // C: the restoration low-pass pair
    int lastIters = 0; double lastResidual = 0;   // inspection (tests)
    void reset() noexcept { for (auto& v : s) v = 0; q = 0; r1.reset(); r2.reset(); lastIters = 0; lastResidual = 0; }

    // g = tan(pi fc / fs); K = feedback (0..3.9); gAux = tan(pi f_aux / fs) for B (loop HP corner) or C (restoration
    // corner), unused for A. Returns the output (makeup included).
    inline double tick (LadderComp mode, double x, double g, double K, double gAux) noexcept
    {
        const double G = g / (1.0 + g), H = 1.0 - G;
        const double S = G * G * G * H * s[0] + G * G * H * s[1] + G * H * s[2] + H * s[3];
        const double G4 = G * G * G * G;
        const bool hpLoop = mode == LadderComp::hpFeedback;
        const double h = hpLoop ? 1.0 / (1.0 + gAux) : 1.0, qq = hpLoop ? q : 0.0;
        const double D = mode == LadderComp::inputMakeup ? (1.0 + K) * x : x;
        double u = D / (1.0 + K * h * G4), lo = D - K, hi = D + K;
        int it = 0; double F = 0;
        for (; it < 8; ++it)
        {
            const double th = std::tanh (h * (G4 * u + S - qq));
            F = u + K * th - D;
            if (std::abs (F) < 1.0e-10) break;
            if (F > 0) hi = u; else lo = u;
            double un = u - F / (1.0 + K * h * G4 * (1.0 - th * th));
            if (! (un > lo && un < hi)) un = 0.5 * (lo + hi);
            u = un;
        }
        lastIters = it; lastResidual = std::abs (u + K * std::tanh (h * (G4 * u + S - qq)) - D);
        double y = u;
        for (auto& st : s) { const double yi = G * y + H * st; st = 2.0 * yi - st; y = yi; }
        if (hpLoop)
        {   // commit the loop HP state once, after convergence: lp = y4 - hp, s' = 2 lp - s
            const double hp = h * (y - q), lp = y - hp;
            q = 2.0 * lp - q;
        }
        if (mode == LadderComp::parallelRestore && K > 0.0)
            y += K / (1.0 + K) * r2.lp (r1.lp (x, gAux), gAux);
        else if (mode == LadderComp::parallelRestore) { r2.lp (r1.lp (x, gAux), gAux); }   // keep the pair's state live
        return y;
    }
};
//==============================================================================
// 0.5.0 drive candidates (companion section 3).
constexpr int kDriveHarmMax = 48;      // candidate projection limit (independent of kResidualHarm)
constexpr int kBasisHarmMax = 48;      // basis recurrence limit when a candidate needs it (legacy stops at 24)

// candidate drive taper: 1 to 0.40 fs, raised cosine to 0 at 0.45 fs (the wavetable mip limit)
inline double taper45 (double u) noexcept
{
    if (! (u < 0.45)) return 0.0;
    if (u <= 0.40) return 1.0;
    return 0.5 + 0.5 * std::cos (kPi * (u - 0.40) / 0.05);
}

// Projection table to harmonic 48. Oracle: midpoint quadrature over Nq points (validated by doubling in xlab_tests);
// DC discarded, divided by B1, a -> 0 gives zero residual. Odd k: sine coefficients, even k: cosine (as DriveTable).
struct DriveTable48
{
    static constexpr int kA = DriveTable::kA;
    std::vector<float> t;   // [shape][kA][kDriveHarmMax - 1]
    std::vector<float> b1;  // [shape][kA]: B1(a) / (a f'(0)) (fundamental compression of the shaped sine re its small-signal slope; 0.5.1 body law)
    double uMax = 0;
    static void project (int shape, double a, int K, int N, double* out) noexcept
    {
        for (int k = 0; k <= K; ++k) out[k] = 0.0;
        const double dth = kTwoPi / N;
        for (int n = 0; n < N; ++n)
        {
            const double th = dth * (n + 0.5), y = DriveTable::shaper (shape, a * std::sin (th));
            out[0] += y / N;
            const double c1 = std::cos (th), s1 = std::sin (th);
            double zr = 1.0, zi = 0.0;
            for (int k = 1; k <= K; ++k)
            {
                const double nr = zr * c1 - zi * s1, ni = zr * s1 + zi * c1; zr = nr; zi = ni;
                out[k] += 2.0 * y * ((k & 1) ? zi : zr) / N;
            }
        }
    }
    explicit DriveTable48 (int Nq = 4096)
    {
        uMax = std::log2 (1.0 + DriveTable::kAMax / DriveTable::kA0);
        t.assign ((size_t) (2 * kA * (kDriveHarmMax - 1)), 0.0f);
        b1.assign ((size_t) (2 * kA), 1.0f);
        double B[kDriveHarmMax + 1];
        for (int s = 0; s < 2; ++s)
            for (int i = 0; i < kA; ++i)
            {
                const double a = DriveTable::kA0 * (std::exp2 (uMax * i / (kA - 1)) - 1.0);
                if (a <= 0.0) continue;
                project (s, a, kDriveHarmMax, Nq, B);
                for (int k = 2; k <= kDriveHarmMax; ++k) t[(size_t) ((s * kA + i) * (kDriveHarmMax - 1) + (k - 2))] = (float) (B[k] / B[1]);
                b1[(size_t) (s * kA + i)] = (float) (B[1] / (a * (s == 0 ? 1.0 : 1.0 / std::pow (std::cosh (DriveTable::kAsymBias), 2.0))));   // re the small-signal slope
            }
    }
    static const DriveTable48& get() { static const DriveTable48 d; return d; }
    // B1(a) / (a f'(0)): 1 at a -> 0, falls as the shaper compresses the fundamental
    double compression (double a, double asym) const noexcept
    {
        const double u = std::clamp (std::log2 (1.0 + std::max (a, 0.0) / DriveTable::kA0) / uMax * (kA - 1), 0.0, (double) (kA - 1));
        const int i0 = std::min ((int) u, kA - 2); const double fr = u - i0;
        auto at = [&] (int sh, int i) { return i == 0 ? 1.0 : (double) b1[(size_t) (sh * kA + i)]; };
        const double sy = at (0, i0) + fr * (at (0, i0 + 1) - at (0, i0)), an = at (1, i0) + fr * (at (1, i0 + 1) - at (1, i0));
        return sy + std::clamp (asym, 0.0, 1.0) * (an - sy);
    }
    // T_k for k = 2..K (K <= 48), symmetric/asymmetric mixed by `asym`
    void lookup (double a, double asym, int K, float* out) const noexcept
    {
        const double u = std::clamp (std::log2 (1.0 + std::max (a, 0.0) / DriveTable::kA0) / uMax * (kA - 1), 0.0, (double) (kA - 1));
        const int i0 = std::min ((int) u, kA - 2); const float fr = (float) (u - i0);
        const float as = (float) std::clamp (asym, 0.0, 1.0);
        for (int k = 0; k < K - 1; ++k)
        {
            auto at = [&] (int s, int i) { return t[(size_t) ((s * kA + i) * (kDriveHarmMax - 1) + k)]; };
            const float sy = at (0, i0) + fr * (at (0, i0 + 1) - at (0, i0));
            const float an = at (1, i0) + fr * (at (1, i0 + 1) - at (1, i0));
            out[k] = sy + as * (an - sy);
        }
    }
};

// Envelope-dependent asymmetry (companion section 3): b(A) = bmax A^2 / (A^2 + A50^2), A normalized amplitude.
inline double asymForLevel (double A, double bmax, double a50) noexcept
{
    const double a2 = A * A; return bmax * a2 / (a2 + a50 * a50 + 1.0e-30);
}

// Feasible-gain oracle for the sub-share target (companion section 3). Bins carry complex peak phasors v (existing sound)
// and d (proposed added drive) at the same frequency; w = 1_low - eta. q(l) = sum w |v + l d|^2 / 2 = a l^2 + b l + c.
// Returns the largest l in [0, 1] with q(l) >= 0, or -1 if none (the base patch already violates the target: flag it).
struct ShareBin { double vr, vi, dr, di; bool low; };
inline double feasibleGain (const ShareBin* bins, int n, double eta) noexcept
{
    double a = 0, b = 0, c = 0;
    for (int i = 0; i < n; ++i)
    {
        const double w = (bins[i].low ? 1.0 : 0.0) - eta;
        a += 0.5 * w * (bins[i].dr * bins[i].dr + bins[i].di * bins[i].di);
        b += w * (bins[i].vr * bins[i].dr + bins[i].vi * bins[i].di);
        c += 0.5 * w * (bins[i].vr * bins[i].vr + bins[i].vi * bins[i].vi);
    }
    auto q = [&] (double l) { return (a * l + b) * l + c; };
    // candidate endpoints: 0, 1 and real roots inside (0, 1); the feasible set is a union of intervals between them
    double pts[4]; int np = 0; pts[np++] = 0.0;
    const double scale = std::max ({ std::abs (a), std::abs (b), std::abs (c), 1.0e-300 });
    if (std::abs (a) <= 1.0e-14 * scale)
    {   // linear or constant
        if (std::abs (b) > 1.0e-14 * scale) { const double r = -c / b; if (r > 0.0 && r < 1.0) pts[np++] = r; }
    }
    else
    {
        const double disc = b * b - 4 * a * c;
        if (disc >= 0.0)
        {
            const double sq = std::sqrt (disc), qq = -0.5 * (b + std::copysign (sq, b));   // stable roots
            double r1 = qq / a, r2 = qq != 0.0 ? c / qq : r1;
            if (r1 > r2) std::swap (r1, r2);
            if (r1 > 0.0 && r1 < 1.0) pts[np++] = r1;
            if (r2 > 0.0 && r2 < 1.0 && r2 != r1) pts[np++] = r2;
        }
    }
    pts[np++] = 1.0;
    std::sort (pts, pts + np);
    const double tol = 1.0e-12 * scale;
    double best = -1.0;
    for (int i = 0; i < np; ++i) if (q (pts[i]) >= -tol) best = std::max (best, pts[i]);
    for (int i = 0; i + 1 < np; ++i) if (q (0.5 * (pts[i] + pts[i + 1])) >= -tol) best = std::max (best, pts[i + 1]);
    return best;
}

// RBJ peaking section (minimum phase), transposed direct form II in double. Gain 0 dB -> exact identity (bypassed by callers).
struct Peaking
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() noexcept { z1 = z2 = 0; }
    void set (double f, double gainDb, double octaves, double fs) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = kTwoPi * std::min (f, 0.45 * fs) / fs, sn = std::sin (w), cs = std::cos (w);
        const double alpha = sn * std::sinh (0.5 * std::log (2.0) * octaves * w / sn);
        const double a0 = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0; b1 = -2.0 * cs / a0; b2 = (1.0 - alpha * A) / a0; a1 = -2.0 * cs / a0; a2 = (1.0 - alpha / A) / a0;
    }
    inline double tick (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    // |H(f)| in dB (oracle)
    double magDb (double f, double fs) const noexcept
    {
        const std::complex<double> z = std::polar (1.0, -kTwoPi * f / fs);
        return 20.0 * std::log10 (std::abs ((b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z)));
    }
};
// Reference formant envelope M(f) = 10^(sum g_j exp(-0.5 (log2(f/F_j)/b_j)^2) / 20) (companion section 4, DIGITAL)
inline double formantEnvelopeDb (double f, double amount) noexcept
{
    auto pk = [&] (double F, double g, double b) { const double x = std::log2 (std::max (f, 1.0) / F) / b; return g * std::exp (-0.5 * x * x); };
    return amount * (pk (520.0, 4.0, 0.33) + pk (1250.0, 3.0, 0.40));
}

// Expanded lock weight: 1 at <= 90 Hz, raised cosine to 0 at 150 Hz.
inline double lockWeight (double f) noexcept
{
    if (f <= 90.0) return 1.0;
    if (f >= 150.0) return 0.0;
    return 0.5 + 0.5 * std::cos (kPi * (f - 90.0) / 60.0);
}
} // namespace xe::synth
