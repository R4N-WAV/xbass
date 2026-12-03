// Audio -> editor analysis transport (ARCHITECTURE 6). Single producer (audio thread), single consumer (UI).
// Wait-free on both sides: atomics only, no locks, no allocation. The audio side does nothing unless an
// editor is open (`editorOpen`), so a closed editor costs no DSP time.
#pragma once
#include "VantaNonlinear.h"
#include <array>
#include <atomic>

struct AnalysisTap
{
    static constexpr int ringSize = 16384;   // > 0.3 s at 48 kHz; UI reads the newest <= 4096

    std::array<std::atomic<float>, ringSize> ring {};
    std::atomic<int> writePos { 0 };
    std::atomic<bool> editorOpen { false };

    // band envelopes (linear amplitude) and a transient indicator, updated per block
    std::atomic<float> subEnv { 0 }, lowEnv { 0 }, highEnv { 0 }, transient { 0 };
    std::atomic<float> peakL { 0 }, peakR { 0 };
    std::atomic<int> voices { 0 }, note { -1 };
    std::atomic<double> sampleRate { 48000.0 };

    void prepare (double fs) noexcept
    {
        sampleRate.store (fs);
        gSub = (float) std::tan (xe::kPi * 120.0 / fs);
        gLow = (float) std::tan (xe::kPi * 400.0 / fs);
        gHigh = (float) std::tan (xe::kPi * 1200.0 / fs);
        att = (float) std::exp (-1.0 / (0.004 * fs));
        rel = (float) std::exp (-1.0 / (0.140 * fs));
        relSlow = (float) std::exp (-1.0 / (0.400 * fs));
        fSub.reset(); fLow.reset(); fHigh.reset();
        eSub = eLow = eHigh = eHighSlow = 0.0f;
    }

    // audio thread
    void push (const float* l, const float* r, int n) noexcept
    {
        if (! editorOpen.load (std::memory_order_relaxed)) return;
        int w = writePos.load (std::memory_order_relaxed);
        float lp, bp, hp, d1, d2;
        for (int i = 0; i < n; ++i)
        {
            const float m = r != nullptr ? 0.5f * (l[i] + r[i]) : l[i];
            ring[(size_t) w].store (m, std::memory_order_relaxed);
            w = (w + 1) & (ringSize - 1);
            fSub.tick (m, gSub, 1.4142f, lp, d1, d2);
            fLow.tick (m, gLow, 1.0f, d1, bp, d2);
            fHigh.tick (m, gHigh, 1.4142f, d1, d2, hp);
            follow (eSub, std::abs (lp), rel);
            follow (eLow, std::abs (bp), rel);
            follow (eHigh, std::abs (hp), rel);
            follow (eHighSlow, std::abs (hp), relSlow);
        }
        writePos.store (w, std::memory_order_release);
        subEnv.store (eSub, std::memory_order_relaxed);
        lowEnv.store (eLow, std::memory_order_relaxed);
        highEnv.store (eHigh, std::memory_order_relaxed);
        transient.store (std::max (0.0f, eHigh - eHighSlow), std::memory_order_relaxed);
    }

    // UI thread: copy the newest n samples (n <= 4096). The writer cannot lap a 4096-sample read window
    // during the copy (ring is 16384), so no tearing in practice; values are atomics, so no data race.
    void readLatest (float* dest, int n) const noexcept
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            dest[i] = ring[(size_t) ((w - n + i) & (ringSize - 1))].load (std::memory_order_relaxed);
    }

private:
    void follow (float& e, float x, float r) const noexcept { e = x > e ? x + att * (e - x) : x + r * (e - x); }
    xe::vanta::Svf fSub, fLow, fHigh;
    float gSub = 0.01f, gLow = 0.03f, gHigh = 0.08f, att = 0.99f, rel = 0.999f, relSlow = 0.9999f;
    float eSub = 0, eLow = 0, eHigh = 0, eHighSlow = 0;
};
