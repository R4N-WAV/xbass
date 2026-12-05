// Live displays. They read only the AnalysisTap (atomics) and are advanced by the editor's single timer.
#pragma once
#include "Assets.h"
#include "../Plugin/AnalysisTap.h"
#include <juce_dsp/juce_dsp.h>

namespace ui
{
// ---------------------------------------------------------------- V-FLUX: the bronze liquid in the domed vessel
// Feature -> mode mapping (documented, measured features only; dossier 19.6):
//   sub-band envelope   -> (0,1) central swell        low-mid envelope -> (0,2) ring
//   high-band envelope  -> angular modes 3 and 5      transient        -> fine ripple
//   MOTION macro        -> rotation speed + mode 7    note frequency   -> vibration speed
// With no sound the surface relaxes to a gentle idle breath.
class MembraneView final : public juce::Component
{
public:
    MembraneView (const Assets&, AnalysisTap&, std::atomic<float>* motionParam);
    void advance (double dt);   // called by the editor timer
    void paint (juce::Graphics&) override;
    bool hitTest (int, int) override { return false; }
    bool reducedMotion = false;
    bool lit = true;            // power: off = the liquid settles and the light on it fades

private:
    const Assets& assets;
    AnalysisTap& tap;
    std::atomic<float>* motion;
    juce::Image img;
    std::vector<float> h;
    std::array<float, MembraneBasis::numModes> amp {};
    double phase = 0, rot = 0, idle = 0;
    float sm[4] {};
    void render();
};

// ---------------------------------------------------------------- triggered scope (shows ~2 cycles of the played note)
class ScopeView final : public juce::Component
{
public:
    ScopeView (AnalysisTap& t) : tap (t) { setInterceptsMouseClicks (false, false); }
    bool lit = true;
    bool round = true;   // 0.5.2: false = rectangular window (Advanced drawer)
    void advance();
    void paint (juce::Graphics&) override;

private:
    AnalysisTap& tap;
    std::array<float, 4096> buf {};
    juce::Path trace;
};

// ---------------------------------------------------------------- spectrum: log frequency, sub band (< 120 Hz) in amber
class SpectrumView final : public juce::Component
{
public:
    SpectrumView (AnalysisTap& t);
    bool lit = true;
    bool round = true;
    void advance();
    void paint (juce::Graphics&) override;

private:
    static constexpr int order = 12, size = 1 << order, bins = 120;
    AnalysisTap& tap;
    juce::dsp::FFT fft { order };
    std::array<float, size * 2> work {};
    std::array<float, size> window {};
    std::array<float, bins> level {};
};
} // namespace ui
