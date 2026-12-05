// The VANTA ENGINE pop-up (click the badge plate). KEEP THIS CURRENT: whenever the engine changes (Source/Engine/*),
// update the overview and the specifications below in the same commit. Documentation/VANTA_DSP_ARCHITECTURE.md is the
// long form; this is the short form a player reads.
#pragma once
#include <juce_core/juce_core.h>

namespace ui::about
{
inline const char* title() { return "VANTA ENGINE"; }

inline const char* overview()
{
    return "VANTA is the sound engine inside X, written from the ground up for bass. It does not play back samples. Four sources "
           "share one voice, pitch, envelope and drive system: 808 (a resonant body with a two-speed pitch drop and a growl that "
           "darkens as it decays), SUSTAIN (held subs and analog-style mono basses that never fade while the key is down), "
           "DIGITAL (original workstation-style spectra built from attack frames with fixed formants, no sampled ROMs) and STRING (a modal string "
           "plucked or struck and heard through a magnetic pickup). The fundamental is always generated exactly, so drive "
           "adds harmonics without thinning the sub. SCME, the earlier modal engine, remains selectable.";
}

// { label, value }
inline std::vector<std::pair<juce::String, juce::String>> specs()
{
    return {
        { "SYNTHESIS",   "Computed in real time. Original C++, no samples, no third-party DSP" },
        { "SOURCES",     "808 / SUSTAIN / DIGITAL / STRING under one voice system; SCME engine selectable" },
        { "808",         "Two-speed pitch drop, punch + body decay, growl, body saturation, level bend, transient" },
        { "SUSTAIN",     "Exact sine fundamental + band-limited harmonic families, spectral flow, sub, drift" },
        { "DIGITAL",     "Five original families with attack frames, key-tracked bandwidth, fixed formants" },
        { "STRING",      "Modal string: pluck / strike layers, alternating fingers, magnetic pickup" },
        { "DRIVE",       "Harmonic (to H48, fundamental exact) or Saturate; string drive 4x antialiased" },
        { "FILTER",      "LP / BP or 4-pole ladder that holds its bass through resonance; Sub Lock to 150 Hz" },
        { "MOTION",      "Tape wow on the upper partials, LFO, velocity to filter, aftertouch, mod wheel; glide curves" },
        { "TIMING",      "16 samples latency, constant; tuning A4 400 - 480 Hz, octave -2 ... +2" },
        { "VERSION",     "0.5.2 candidate (12 s Release, 132 presets incl. 32 new 808s, Width; opens 0.5.1 projects)" },
    };
}
} // namespace ui::about
