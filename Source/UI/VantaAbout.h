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
           "DIGITAL (original workstation-style spectra built from attack frames, no sampled ROMs) and STRING (a modal string "
           "plucked or struck and heard through a magnetic pickup). The fundamental is always generated exactly, so drive "
           "adds harmonics without thinning the sub. SCME, the earlier modal engine, remains selectable.";
}

// { label, value }
inline std::vector<std::pair<juce::String, juce::String>> specs()
{
    return {
        { "SYNTHESIS",   "Computed in real time. Original C++, no samples, no third-party DSP" },
        { "SOURCES",     "808 / SUSTAIN / DIGITAL / STRING under one voice system; SCME engine selectable" },
        { "808",         "Fast + slow pitch drop, punch + body energy decay, held or one-shot, harmonic growl" },
        { "SUSTAIN",     "Exact sine fundamental + band-limited harmonic families, spectral flow, sub, drift" },
        { "DIGITAL",     "Five original spectral families with attack frames, key-tracked bandwidth" },
        { "STRING",      "Modal string: pluck / strike layers, stiff-string partials, magnetic pickup" },
        { "DRIVE",       "Synth: harmonics of a saturated fundamental, fundamental untouched, no aliasing. String: split-band above 130 Hz" },
        { "FILTER",      "TPT state-variable LP / BP or 4-pole ladder with bounded saturating feedback" },
        { "VOICES",      "Mono or up to 8-voice poly, glide, legato, phase reset or free" },
        { "LATENCY",     "16 samples, constant" },
        { "TUNING",      "A4 400 - 480 Hz, octave -2 ... +2" },
        { "VERSION",     "0.5.0 candidate: shipping sound identical to 0.4.0; new filter and drive options in blind evaluation" },
    };
}
} // namespace ui::about
