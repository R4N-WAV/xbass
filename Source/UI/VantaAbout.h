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
    return "VANTA is the sound engine inside X, written from the ground up for bass. It does not play back samples and it "
           "does not filter an oscillator. Every note is computed as it sounds: a real string's own resonances, set moving "
           "by a pluck or a strike, heard through a magnetic pickup, the way an electric bass makes its sound. "
           "Because each note comes from the physics of the string, where and how hard you play changes the tone "
           "the way it does on an instrument, and no two notes are ever quite the same.";
}

// { label, value }
inline std::vector<std::pair<juce::String, juce::String>> specs()
{
    return {
        { "SYNTHESIS",   "Modal string, computed in real time. Original C++, no third-party DSP" },
        { "STRING",      "Stiff-string partials with frequency-dependent loss; tension pitch drift" },
        { "EXCITATION",  "Three independent pluck / strike layers per voice: position, contact width, contact time" },
        { "PICKUP",      "Magnetic sensing: position, aperture width, pickup resonance" },
        { "DRIVE",       "Split-band saturation above 130 Hz, alias-suppressed (ADAA + 2x oversampling)" },
        { "DYNAMICS",    "Velocity shapes strike and brightness; play-aware dynamics for fixed-velocity input" },
        { "VOICES",      "Mono or up to 8-voice poly, glide, legato" },
        { "LATENCY",     "16 samples, constant" },
        { "TUNING",      "A4 400 - 480 Hz, octave -2 ... +2" },
    };
}
} // namespace ui::about
