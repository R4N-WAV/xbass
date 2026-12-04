// X engine - building blocks: envelopes, TPT state-variable filter, ADAA nonlinearities, halfband decimator.
#pragma once
#include "../DspUtil.h"
#include <array>

namespace xe::scme
{
//==============================================================================
// Analog-style ADSR. Attack chases an overshoot target (1.3) so it is fast-then-soft like an RC charge;
// decay/release are exponential with time constants set so the displayed time reaches ~-40 dB.
struct Adsr
{
    enum class Stage { idle, attack, decay, sustain, release };
    Stage stage = Stage::idle;
    float value = 0.0f;

    void set (float attackMs, float decayMs, float sustain, float releaseMs, double fs) noexcept
    {
        aCoef = coef (attackMs, fs, 1.2f);
        dCoef = coef (decayMs, fs, 4.6f);
        rCoef = coef (releaseMs, fs, 4.6f);
        sus = std::clamp (sustain, 0.0f, 1.0f);
    }
    void gateOn() noexcept   { stage = Stage::attack; }   // restarts from the current value: no click on retrigger
    void gateOff() noexcept  { if (stage != Stage::idle) stage = Stage::release; }
    void kill() noexcept     { stage = Stage::idle; value = 0.0f; }
    bool active() const noexcept { return stage != Stage::idle; }

    float next() noexcept
    {
        switch (stage)
        {
            case Stage::attack:
                value = 1.3f + (value - 1.3f) * aCoef;
                if (value >= 1.0f) { value = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                value = sus + (value - sus) * dCoef;
                if (std::abs (value - sus) < 1.0e-4f) { value = sus; stage = sus <= 0.0f ? Stage::idle : Stage::sustain; }
                break;
            case Stage::sustain: value = sus; break;
            case Stage::release:
                value *= rCoef;
                if (value < 1.0e-5f) { value = 0.0f; stage = Stage::idle; }
                break;
            case Stage::idle: value = 0.0f; break;
        }
        return value;
    }

private:
    static float coef (float ms, double fs, float tcs) noexcept
    {
        const double sec = std::max (0.0002, (double) ms * 0.001);
        return (float) std::exp (-tcs / (sec * fs));
    }
    float aCoef = 0, dCoef = 0, rCoef = 0, sus = 1;
};

//==============================================================================
// Topology-preserving-transform SVF (trapezoidal integration, Zavalishin / Simper form).
// Stable under fast modulation; gives LP/BP/HP from one state pair.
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

//==============================================================================
// Memoryless nonlinearities with first-order antiderivative antialiasing (Bilbao et al. 2017).
enum class Shape { tanh = 0, asym, clip, fold };

struct Adaa1
{
    float x1 = 0.0f;
    void reset() noexcept { x1 = 0.0f; }

    static double logCosh (double x) noexcept { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }
    static constexpr double asymBias = 0.3;

    static double f (Shape s, double x) noexcept
    {
        switch (s)
        {
            case Shape::tanh:  return std::tanh (x);
            case Shape::asym:  return std::tanh (x + asymBias) - std::tanh (asymBias);
            case Shape::clip:  return std::clamp (x, -1.0, 1.0);
            case Shape::fold:  return std::sin (x);
        }
        return x;
    }
    static double F (Shape s, double x) noexcept   // antiderivative of f
    {
        switch (s)
        {
            case Shape::tanh:  return logCosh (x);
            case Shape::asym:  return logCosh (x + asymBias) - std::tanh (asymBias) * x;
            case Shape::clip:  return std::abs (x) <= 1.0 ? 0.5 * x * x : std::abs (x) - 0.5;
            case Shape::fold:  return -std::cos (x);
        }
        return 0.5 * x * x;
    }

    float process (Shape s, float xIn, bool antialias) noexcept
    {
        const double x = xIn;
        double y;
        if (! antialias)
            y = f (s, x);
        else
        {
            const double d = x - (double) x1;
            y = std::abs (d) > 1.0e-5 ? (F (s, x) - F (s, (double) x1)) / d   // divided difference
                                      : f (s, 0.5 * (x + (double) x1));        // ill-conditioned: use midpoint
        }
        x1 = xIn;
        return (float) y;
    }
};

//==============================================================================
// 2:1 decimator: linear-phase halfband FIR (65 taps, Kaiser beta 9). Group delay 32 samples at the
// internal rate = exactly 16 samples at the host rate, which is what the engine reports as latency.
class HalfbandDecimator
{
public:
    static constexpr int numTaps = 65;
    static constexpr int hostLatency = (numTaps - 1) / 4; // 16

    HalfbandDecimator()
    {
        const int c = (numTaps - 1) / 2;
        double sum = 0.0;
        for (int n = 0; n < numTaps; ++n)
        {
            const int m = n - c;
            double sinc = m == 0 ? 0.5 : std::sin (kPi * m * 0.5) / (kPi * m);   // cutoff fs/4
            const double r = (2.0 * n) / (numTaps - 1) - 1.0;
            h[(size_t) n] = (float) (sinc * bessel0 (9.0 * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (9.0));
            sum += h[(size_t) n];
        }
        for (auto& v : h) v = (float) (v / sum);
        reset();
    }
    void reset() noexcept { buf.fill (0.0f); pos = 0; }

    // consumes two input samples, returns one output sample
    float process (float a, float b) noexcept
    {
        push (a); push (b);
        float acc = 0.0f;
        int idx = pos;
        for (int n = 0; n < numTaps; ++n)
        {
            idx = (idx - 1 + numTaps) % numTaps;
            acc += h[(size_t) n] * buf[(size_t) idx];
        }
        return acc;
    }

private:
    void push (float v) noexcept { buf[(size_t) pos] = v; pos = (pos + 1) % numTaps; }
    static double bessel0 (double x) noexcept
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; }
        return s;
    }
    std::array<float, numTaps> h {}, buf {};
    int pos = 0;
};
} // namespace xe::scme
