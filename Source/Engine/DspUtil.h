// X engine - small DSP utilities. No JUCE dependency: the engine must render in tests without a host or UI.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace xe
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

inline float dbToGain (float db) noexcept { return db <= -96.0f ? 0.0f : std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept { return g <= 1.0e-5f ? -100.0f : 20.0f * std::log10 (g); }

// Equal temperament, A4 = 440 Hz (dossier 3.1). Double precision: bass pitch errors are audible as beating.
inline double noteToHz (double note) noexcept { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

// 2nd-order polynomial band-limited step residual (polyBLEP). t = phase in [0,1), dt = phase increment.
inline float polyBlep (double t, double dt) noexcept
{
    if (t < dt)        { t /= dt;               return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt)  { t = (t - 1.0) / dt;    return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

// One-pole smoother: y += (x - y) * (1 - a), with a = exp(-1 / (tau * fs)).
struct Smoother
{
    float a = 0.0f, y = 0.0f;
    void setTime (float seconds, double fs) noexcept { a = seconds <= 0.0f ? 0.0f : (float) std::exp (-1.0 / (seconds * fs)); }
    void reset (float v) noexcept { y = v; }
    float next (float target) noexcept { y = target + a * (y - target); return y; }
};

// Deterministic white noise (seeded per voice so renders are repeatable).
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    float next() noexcept { s = s * 1664525u + 1013904223u; return (float) (s >> 8) * (2.0f / 16777216.0f) - 1.0f; }
};

inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline bool isFiniteSample (float x) noexcept { return std::isfinite (x) && std::abs (x) < 1.0e6f; }
} // namespace xe
