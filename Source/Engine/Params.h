// X engine - plain-value patch description for the VANTA engine. The host-facing parameter layer (Source/Plugin)
// converts normalized host values into this struct; the engine never sees host/JUCE types.
#pragma once
#include "VantaModel.h"
#include <array>

namespace xe
{
// Eco: 32 modes, plain saturator. Normal: 48 modes, exact ADAA. High: 64 modes, ADAA at 2x around the saturator only.
enum class Quality : int { eco = 0, normal, high };

// Macro mapping: a macro offsets up to four targets, in each target's own unit.
// effective = base + lerp(min, max, macro). Mappings live in the preset; they never write host parameters.
enum class Target : int { none = 0,
                          sustain,      // fraction: T60 low x (1 + offset)
                          damping,      // 0..1 added
                          pluck,        // position added (fraction of string)
                          pickup,       // position added
                          contact,      // 0..1 added
                          strike,       // 0..1 added
                          driveDb,      // dB added
                          settle,       // 0..1 added
                          tension,      // 0..1 added
                          pickupTone,   // semitones on the pickup resonance
                          noiseDb,      // dB added
                          count };
struct MacroSlot { Target target = Target::none; float min = 0, max = 0; };
using MacroMap = std::array<MacroSlot, 4>;

// VANTA voice parameters in plain units (Documentation/VANTA_DSP_ARCHITECTURE.md).
struct VantaParams
{
    // string
    float sustainS = 4.5f;      // T60 as f -> 0, 0.3 .. 8 s
    float damping = 0.3f;       // 0 .. 1: extra high-frequency loss (T60 at 1 kHz from sustain down to 30 ms)
    float stiffness = 1.0f;     // inharmonicity B x 1e-4, 0 .. 4
    float tension = 0.3f;       // 0 .. 1: amplitude-dependent pitch (0 = linear string)
    float settle = 0.4f;        // 0 .. 1: extra early high-frequency loss of each fresh strike
    float settleMs = 60.0f;     // 5 .. 300 ms: how long a strike takes to settle
    // excitation
    float pluck = 0.23f;        // 0.03 .. 0.5 (from the bridge); default avoids nodes of modes 1-12
    float contact = 0.35f;      // 0 soft finger .. 1 hard pick
    float strike = 0.15f;       // 0 released pluck .. 1 struck (slap/pop)
    float dynamics = 0.6f;      // 0 .. 1: velocity -> amplitude depth (A = v^(2 dynamics))
    float velTone = 0.5f;       // 0 .. 1: velocity -> contact width and drive
    float noiseDb = -40.0f;     // -60 (off) .. -6 dB: contact noise of each strike
    // pickup
    float pickup = 0.155f;      // 0.03 .. 0.35 (from the bridge); default avoids nodes of modes 1-10
    float pickupWidth = 0.4f;   // 0 .. 1 -> aperture 1 % .. 8 % of the string
    float pickupToneHz = 3500;  // 1200 .. 8000 Hz: coil/load resonance
    // character + output
    float driveDb = 6.0f;       // 0 .. 36 dB on the band above the crossover
    float releaseMs = 180.0f;   // 10 .. 3000 ms: T60 of the string mute on note-off
    float levelDb = 0.0f;       // -24 .. +12 dB
};

// Internal switches: not host parameters. The plugin always uses the defaults; tests and the comparison tools
// use them for reference renders and ablations.
struct VantaInternal
{
    vanta::Sensing sensing = vanta::Sensing::magnetic;
    double crossoverHz = 130.0;   // chosen from `xrender --crossover` (70-160 Hz candidates; Documentation/VALIDATION.md)
    bool tension = true, settle = true, noise = true, drive = true;
};

struct Patch
{
    VantaParams vt;
    VantaInternal internal;
    // macros 0..1 and output
    float weight = 0.5f, bite = 0.3f, motion = 0.0f, outputDb = 0.0f;
    // voice
    bool poly = false; int polyVoices = 4; bool legato = false;
    // global (per project, never stored in presets): concert pitch as semitones re A4 = 440 Hz
    double tuningSemis = 0.0;
    float glideMs = 0; bool glideAlways = false; float bendRange = 2; bool oneShot = false;
    Quality quality = Quality::high;   // the plugin always runs High; Eco/Normal remain for tests and measurements only
    // per-preset macro mapping
    std::array<MacroMap, 3> macros {};
};
} // namespace xe
