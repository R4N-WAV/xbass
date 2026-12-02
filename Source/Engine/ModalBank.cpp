#include "ModalBank.h"

namespace xe
{
namespace
{
inline double finiteOr (double v, double fallback) noexcept { return std::isfinite (v) ? v : fallback; }
} // namespace

ModalConfig ModalBank::sanitize (const ModalConfig& in) noexcept
{
    ModalConfig o;
    o.numModes      = std::clamp (in.numModes, 1, kMaxModes);
    o.inharmonicity = std::clamp (finiteOr (in.inharmonicity, 0.0), 0.0, 0.01);
    o.t60Base       = std::clamp (finiteOr (in.t60Base, 2.0), 0.001, 60.0);
    o.t60Min        = std::clamp (finiteOr (in.t60Min, 0.04), 0.001, 60.0);
    o.dampingDiff   = std::clamp (finiteOr (in.dampingDiff, 0.0), 0.0, 100.0);
    o.dampingCurve  = std::clamp (finiteOr (in.dampingCurve, 1.0), 0.1, 4.0);
    return o;
}

double ModalBank::modeFrequency (double fundamental, int k, double B) noexcept
{
    const double kk = (double) k;
    return kk * fundamental * std::sqrt ((1.0 + B * kk * kk) / (1.0 + B));
}

double ModalBank::modeT60 (const ModalConfig& c, int k) noexcept
{
    const double t = c.t60Base / (1.0 + c.dampingDiff * std::pow ((double) (k - 1), c.dampingCurve));
    return std::max (c.t60Min, t);
}

double ModalBank::decayForT60 (double t60, double sampleRate) noexcept
{
    if (! (t60 > 0.0) || ! (sampleRate > 0.0)) return 1.0;   // NaN or non-positive: an instantly silent mode
    // 1 - 10^(-3/(fs T60)) via expm1: no cancellation when r is close to 1. Floor keeps r strictly < 1 (R 3.5).
    return std::max (-std::expm1 (-3.0 * std::log (10.0) / (sampleRate * t60)), 1.0e-9);
}

double ModalBank::radiusForT60 (double t60, double sampleRate) noexcept
{
    return 1.0 - decayForT60 (t60, sampleRate);
}

double ModalBank::nyquistGain (double f, double sampleRate) noexcept
{
    const double x = f / sampleRate;
    if (! (x < kLimit)) return 0.0;   // also catches NaN
    if (x <= kFadeStart) return 1.0;
    return 0.5 * (1.0 + std::cos (kPi * (x - kFadeStart) / (kLimit - kFadeStart)));
}

void ModalBank::prepare (double sampleRate) noexcept
{
    fs = sampleRate > 0.0 && std::isfinite (sampleRate) ? sampleRate : 48000.0;
    weight.fill (1.0f);
    reset();
    setConfig (cfg);
}

void ModalBank::reset() noexcept
{
    re.fill (0.0f); im.fill (0.0f); g.fill (0.0f); gInc.fill (0.0f);
    active = 0;
}

void ModalBank::setConfig (const ModalConfig& config) noexcept
{
    cfg = sanitize (config);
    for (int k = 0; k < kMaxModes; ++k)
    {
        t60s[(size_t) k] = modeT60 (cfg, k + 1);
        decay[(size_t) k] = decayForT60 (t60s[(size_t) k], fs);
    }
    active = std::min (active, cfg.numModes);
    updateCoefficients();
}

void ModalBank::setFundamental (double fundamental) noexcept
{
    f0 = std::clamp (finiteOr (fundamental, 110.0), 1.0, 0.5 * fs);
    updateCoefficients();
}

void ModalBank::updateCoefficients() noexcept
{
    for (int k = 0; k < kMaxModes; ++k)
    {
        const double f = modeFrequency (f0, k + 1, cfg.inharmonicity);
        const double w = kTwoPi * f / fs;
        const double d = decay[(size_t) k];                  // 1 - r
        const double gam = 2.0 * std::sin (0.5 * w) * std::sin (0.5 * w);   // 1 - cos w, no cancellation
        freq[(size_t) k] = f;
        ar[(size_t) k] = (float) (-(d + gam) + d * gam);     // r cos w - 1 = (1-d)(1-gam) - 1
        ai[(size_t) k] = (float) ((1.0 - d) * std::sin (w)); // r sin w
        nyq[(size_t) k] = (float) nyquistGain (f, fs);
    }
}

void ModalBank::excite (const float* amp, const float* phase, int count) noexcept
{
    const int n = std::min (count, cfg.numModes);
    const int before = active;
    for (int k = 0; k < n; ++k)
    {
        if (! (freq[(size_t) k] < kLimit * fs)) break;   // frequencies rise with k: nothing above can be excited
        const float a = std::isfinite (amp[k]) ? amp[k] : 0.0f;
        const float ph = std::isfinite (phase[k]) ? phase[k] : 0.0f;
        re[(size_t) k] += a * std::cos (ph);
        im[(size_t) k] += a * std::sin (ph);
        active = std::max (active, k + 1);
    }
    // newly started modes begin at their target gain: a ramp from 0 would reshape the attack
    for (int k = before; k < active; ++k)
    {
        g[(size_t) k] = nyq[(size_t) k] * weight[(size_t) k];
        gInc[(size_t) k] = 0.0f;
    }
}

void ModalBank::setWeights (const float* w, int count) noexcept
{
    const int n = std::min (count, kMaxModes);
    for (int k = 0; k < n; ++k)
        weight[(size_t) k] = std::isfinite (w[k]) ? w[k] : 0.0f;
}

void ModalBank::render (float* out, int n) noexcept
{
    if (active == 0 || n <= 0) return;
    const int m = active;
    const float invN = 1.0f / (float) n;
    float target[kMaxModes];
    for (int k = 0; k < m; ++k)
    {
        target[k] = nyq[(size_t) k] * weight[(size_t) k];
        gInc[(size_t) k] = (target[k] - g[(size_t) k]) * invN;
    }

    for (int i = 0; i < n; ++i)
    {
        float acc = 0.0f;
        for (int k = 0; k < m; ++k)
        {
            const float r0 = re[(size_t) k], i0 = im[(size_t) k];
            const float r1 = r0 + (ar[(size_t) k] * r0 - ai[(size_t) k] * i0);   // real_next = Re(r e^{jw} z) (R 6.4, P11)
            const float i1 = i0 + (ai[(size_t) k] * r0 + ar[(size_t) k] * i0);   // imag_next
            re[(size_t) k] = r1;
            im[(size_t) k] = i1;
            g[(size_t) k] += gInc[(size_t) k];
            acc += g[(size_t) k] * r1;                                  // mode output = real_next
        }
        out[i] += acc;
    }

    float maxE = 0.0f;
    for (int k = 0; k < m; ++k)
    {
        g[(size_t) k] = target[k];   // land exactly: no float drift of the ramp across blocks
        maxE = std::max (maxE, re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
    }
    if (maxE < kSilenceEnergy) reset();
}

double ModalBank::energy() const noexcept
{
    double e = 0.0;
    for (int k = 0; k < active; ++k)
        e += (double) re[(size_t) k] * re[(size_t) k] + (double) im[(size_t) k] * im[(size_t) k];
    return e;
}
} // namespace xe
