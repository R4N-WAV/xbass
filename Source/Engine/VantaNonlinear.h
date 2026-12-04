// VANTA - split-band nonlinear source stage (spec 10) and its building blocks.
//
//   x -> LR4 crossover (fc) -> low  ------------------------------(delay D)------------------+-> y
//                           -> high -> [2x up] -> N(g x) (ADAA) -> [2x down] -> x make-up --+
//
// Linkwitz-Riley 4th order (two cascaded Butterworth TPT sections per band): LP4 + HP4 = 2nd-order allpass,
// so with N linear the recombined signal has a perfectly flat magnitude response (spec 10.2: phase-coherent
// recombination). The low band never passes through N: the fundamental and sub stay clean as drive rises.
// Quality: Eco = plain N at the host rate; Normal = exact first-order ADAA; High = ADAA at 2x around N only
// (selective oversampling, spec 14). The 2x pair has a total delay of exactly 16 host samples; the engine reports
// a constant 16-sample latency in every mode (Eco/Normal are padded by the engine).
#pragma once
#include "VantaModel.h"
#include <iterator>

namespace xe::vanta
{
// Topology-preserving-transform SVF (trapezoidal integration, Zavalishin / Simper form). LP/BP/HP from one state.
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    void reset() noexcept { ic1 = ic2 = 0.0f; }
    inline void tick (float x, float g, float k, float& lp, float& bp, float& hp) noexcept
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};

struct Lr4Crossover
{
    Svf l1, l2, h1, h2;
    float g = 0.01f;
    static constexpr float kButterK = 1.41421356f;
    void setup (double fc, double fs) noexcept { g = (float) std::tan (kPi * std::clamp (fc, 10.0, 0.45 * fs) / fs); }
    void reset() noexcept { l1.reset(); l2.reset(); h1.reset(); h2.reset(); }
    inline void process (float x, float& lo, float& hi) noexcept
    {
        float lp, bp, hp, a, b, c;
        l1.tick (x, g, kButterK, lp, bp, hp);  l2.tick (lp, g, kButterK, lo, b, c);
        h1.tick (x, g, kButterK, a, bp, hp);   h2.tick (hp, g, kButterK, a, b, hi);
    }
};

// Saturator with optional exact first-order ADAA. State = previous input.
struct Saturator
{
    float x1 = 0.0f;
    void reset() noexcept { x1 = 0.0f; }
    inline float process (float x, float g, bool adaa) noexcept
    {
        const float y = adaa ? (float) saturateAdaa (x, x1, g) : (float) saturate (x, g);
        x1 = x;
        return y;
    }
};

// Linear-phase halfband FIR (33 taps, Kaiser beta 7) for the 2x pair. Every even-offset tap except the centre is
// exactly zero, so each direction costs 16 multiplies per host sample.
struct HalfbandKernel
{
    static constexpr int N = 33, C = 16;
    double h[N] {};
    HalfbandKernel()
    {
        double oddSum = 0.0;
        for (int n = 0; n < N; ++n)
        {
            const int m = n - C;
            if (m == 0) { h[n] = 0.5; continue; }
            if (m % 2 == 0) { h[n] = 0.0; continue; }   // exact halfband zeros
            const double r = (2.0 * n) / (N - 1) - 1.0;
            h[n] = std::sin (kPi * m * 0.5) / (kPi * m) * bessel0 (7.0 * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (7.0);
            oddSum += h[n];
        }
        // both polyphase branches get DC gain exactly 0.5: no image of DC at fs after interpolation
        for (int n = 0; n < N; ++n) if (n != C) h[n] *= 0.5 / oddSum;
    }
    static double bessel0 (double x) noexcept
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; }
        return s;
    }
    static const HalfbandKernel& get() { static const HalfbandKernel k; return k; }
};

// 2x interpolator: one host sample in, two 2x-rate samples out. Delay 16 samples at 2x (8 host samples).
struct Upsampler2x
{
    float hist[2 * 16] {}; int pos = 0;   // host-rate history, mirrored for contiguous reads
    float ho[16] {};                      // odd-phase taps x 2: ho[j] = 2 h[2j + 1] for j = 0..15
    float centre = 1.0f;
    void init() noexcept
    {
        const auto& K = HalfbandKernel::get();
        for (int j = 0; j < 16; ++j) ho[j] = (float) (2.0 * K.h[2 * j + 1]);
        centre = (float) (2.0 * K.h[HalfbandKernel::C]);
        reset();
    }
    void reset() noexcept { std::fill (std::begin (hist), std::end (hist), 0.0f); pos = 0; }
    inline void process (float x, float& y0, float& y1) noexcept
    {
        pos = (pos + 15) & 15;            // newest sample at hist[pos], older ones follow
        hist[pos] = x; hist[pos + 16] = x;
        const float* h = hist + pos;      // h[j] = x[n - j]
        y0 = centre * h[8];               // even phase: only the centre tap -> x[n - 8]
        float acc = 0.0f;                 // odd phase: y[2n+1] = 2 sum_j h[2j+1] x[n - j]
        for (int j = 0; j < 16; ++j) acc += ho[j] * h[j];
        y1 = acc;
    }
};

// 2x decimator: two 2x-rate samples in, one host sample out. Output aligned to the even 2x sample:
// y[n] = sum_i h[i] v[2n - i]  ->  delay 16 samples at 2x = exactly 8 host samples.
// Centre tap (i = 16) reads v[2n - 16] = even sample of pair n - 8; odd taps i = 2j + 1 read v[2n - 2j - 1] = odd
// sample of pair n - 1 - j, j = 0..15.
struct Downsampler2x
{
    float odd[2 * 16] {}; int pos = 0;    // odd samples of the previous 16 pairs, mirrored for contiguous reads
    float even[16] {}; int epos = 0;      // even samples of the last 16 pairs (centre tap)
    float he[16] {};
    float centre = 0.5f;
    void init() noexcept
    {
        const auto& K = HalfbandKernel::get();
        for (int j = 0; j < 16; ++j) he[j] = (float) K.h[2 * j + 1];
        centre = (float) K.h[HalfbandKernel::C];
        reset();
    }
    void reset() noexcept
    {
        std::fill (std::begin (odd), std::end (odd), 0.0f); pos = 0;
        std::fill (std::begin (even), std::end (even), 0.0f); epos = 0;
    }
    inline float process (float v0, float v1) noexcept
    {
        const float* h = odd + pos;       // h[j] = odd sample of pair n - 1 - j
        float acc = 0.0f;
        for (int j = 0; j < 16; ++j) acc += he[j] * h[j];
        even[epos] = v0;
        const float c = even[(epos + 8) & 15];   // pair n - 8 (slots behind epos hold older pairs)
        epos = (epos + 15) & 15;
        pos = (pos + 15) & 15;
        odd[pos] = v1; odd[pos + 16] = v1;
        return acc + centre * c;
    }
};

// Integer delay for the low band in High quality (matches the 2x pair: 16 host samples).
struct Delay16
{
    float buf[32] {}; int pos = 0;
    void reset() noexcept { std::fill (std::begin (buf), std::end (buf), 0.0f); pos = 0; }
    inline float process (float x) noexcept { const float y = buf[pos]; buf[pos] = x; pos = (pos + 1) & 15; return y; }
};

// 0.5.1 (model 1): polyphase IIR halfband pair (two first-order allpass chains in z^-2 at the low rate; elliptic design,
// 8 coefficients, transition 0.04). Measured: decimator rejection -103 dB at 25 kHz (44.1 kHz host), image rejection
// -101 dB for a 19 kHz tone; round-trip low-frequency group delay 3.07 host samples (+0.25 for first-order ADAA at 2x).
// The high band is padded by 13 host samples: 16.32 vs the low band's 16 (0.006 rad at the 130 Hz crossover).
// Non-linear phase in the high band (group delay rises toward 20 kHz; xlab --string-alias reports it).
struct IirHalfband
{
    static constexpr int kCoefs = 8;
    double c[kCoefs] {};
    IirHalfband()
    {
        const double tbw = 0.04;
        double k = std::tan ((1.0 - tbw * 2.0) * kPi / 4.0); k *= k;
        const double kk = std::pow (1.0 - k * k, 0.25), e = 0.5 * (1.0 - kk) / (1.0 + kk), e2 = e * e, e4 = e2 * e2;
        const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
        const int order = kCoefs * 2 + 1;
        for (int idx = 0; idx < kCoefs; ++idx)
        {
            const int cc = idx + 1;
            double num = 0, den = 0;
            { int i = 0, j = 1; double t; do { t = std::pow (q, i * (i + 1)) * std::sin ((i * 2 + 1) * cc * kPi / order) * j; num += t; j = -j; ++i; } while (std::abs (t) > 1e-100); }
            { int i = 1, j = -1; double t; do { t = std::pow (q, i * i) * std::cos (i * 2 * cc * kPi / order) * j; den += t; j = -j; ++i; } while (std::abs (t) > 1e-100); }
            num *= std::pow (q, 0.25); den += 0.5;
            const double ww = num / den, w2 = ww * ww;
            const double x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2);
            c[idx] = (1.0 - x) / (1.0 + x);
        }
    }
    static const IirHalfband& get() { static const IirHalfband h; return h; }
};
struct IirChain
{
    double x[IirHalfband::kCoefs / 2] {}, y[IirHalfband::kCoefs / 2] {};
    void reset() noexcept { for (auto& v : x) v = 0; for (auto& v : y) v = 0; }
    inline double run (double s, int start) noexcept
    {
        const auto& H = IirHalfband::get();
        for (int i = 0; i < IirHalfband::kCoefs / 2; ++i)
        {
            const double t = (s - y[i]) * H.c[start + 2 * i] + x[i];
            x[i] = s; y[i] = t; s = t;
            if (std::abs (y[i]) < 1.0e-30) y[i] = 0.0;   // no subnormal states
        }
        return s;
    }
};
struct IirUp2x { IirChain a, b; void reset() noexcept { a.reset(); b.reset(); } inline void process (double in, double& o0, double& o1) noexcept { o0 = a.run (in, 0); o1 = b.run (in, 1); } };
struct IirDown2x { IirChain a, b; void reset() noexcept { a.reset(); b.reset(); } inline double process (double i0, double i1) noexcept { return 0.5 * (a.run (i1, 0) + b.run (i0, 1)); } };
template <int N> struct DelayN
{
    float buf[N] {}; int pos = 0;
    void reset() noexcept { std::fill (std::begin (buf), std::end (buf), 0.0f); pos = 0; }
    inline float process (float x) noexcept { const float y = buf[pos]; buf[pos] = x; pos = (pos + 1) % N; return y; }
};

struct SplitBandDrive
{
    static constexpr int kLatency = 16;   // host samples, High quality path (engine pads the others to match)
    Lr4Crossover xover;
    Saturator sat, sat2x;
    Adaa2 sat2x2;                 // 0.5.1 candidate: second-order ADAA at 2x (measured, not shipped: 60.3 dB vs 59.6)
    int aa = 1;                   // 1: FIR pair + first-order ADAA (0.4.0); 2: FIR + second-order ADAA; 3: IIR pair + ADAA1 (model 1)
    IirUp2x iup; IirDown2x idown; DelayN<13> hiPad; DelayN<12> hiPad2; Saturator satI;
    IirUp2x iup2a, iup2b; IirDown2x idown2a, idown2b; DelayN<11> hiPad4; Saturator sat4;   // aa 5: 4x (two IIR stages)
    Upsampler2x up; Downsampler2x down; Delay16 lowDelay;

    void prepare (double fs, double crossoverHz) noexcept { xover.setup (crossoverHz, fs); up.init(); down.init(); reset(); }
    void reset() noexcept { xover.reset(); sat.reset(); sat2x.reset(); sat2x2.reset(); up.reset(); down.reset(); lowDelay.reset(); iup.reset(); idown.reset(); hiPad.reset(); hiPad2.reset(); satI.reset(); iup2a.reset(); iup2b.reset(); idown2a.reset(); idown2b.reset(); hiPad4.reset(); sat4.reset(); }

    // quality: 0 Eco, 1 Normal, 2 High. g = drive gain, makeup = driveMakeup(g).
    inline float process (float x, float g, float makeup, int quality) noexcept
    {
        float lo, hi;
        xover.process (x, lo, hi);
        if (quality == 2 && aa == 5)
        {   // 4x: IIR 2x stage at the host rate, a second IIR 2x stage at 2x, first-order ADAA at 4x.
            // Low-frequency delay 3.07 + 1.54 + 0.125 = 4.73 host samples; pad 11 -> 15.73 vs 16 (low band)
            double u0, u1, a0, a1, b0, b1;
            iup.process (hi, u0, u1);
            iup2a.process (u0, a0, a1); iup2a.process (u1, b0, b1);   // one inner filter at the 2x rate, fed in time order
            const float s0 = sat4.process ((float) a0, g, true), s1 = sat4.process ((float) a1, g, true);
            const float s2 = sat4.process ((float) b0, g, true), s3 = sat4.process ((float) b1, g, true);
            const double v0 = idown2a.process (s0, s1), v1 = idown2a.process (s2, s3);
            return lowDelay.process (lo) + makeup * hiPad4.process ((float) idown.process (v0, v1));
        }
        if (quality == 2 && aa == 4)
        {   // IIR pair + second-order ADAA (1 sample at 2x = 0.5 host): 3.07 + 0.5 + 12 = 15.57 host samples
            double u0, u1;
            iup.process (hi, u0, u1);
            const double d0 = sat2x2.process (u0, g), d1 = sat2x2.process (u1, g);
            return lowDelay.process (lo) + makeup * hiPad2.process ((float) idown.process (d0, d1));
        }
        if (quality == 2 && aa == 3)
        {
            double u0, u1;
            iup.process (hi, u0, u1);
            const float d0 = satI.process ((float) u0, g, true), d1 = satI.process ((float) u1, g, true);
            return lowDelay.process (lo) + makeup * hiPad.process ((float) idown.process (d0, d1));
        }
        if (quality == 2)
        {
            float u0, u1;
            up.process (hi, u0, u1);
            float d0, d1;
            if (aa == 2) { d0 = (float) sat2x2.process (u0, g); d1 = (float) sat2x2.process (u1, g); }
            else { d0 = sat2x.process (u0, g, true); d1 = sat2x.process (u1, g, true); }
            return lowDelay.process (lo) + makeup * down.process (d0, d1);
        }
        return lo + makeup * sat.process (hi, g, quality == 1);
    }
};
} // namespace xe::vanta
