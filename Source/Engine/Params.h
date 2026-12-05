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
                          // ---- 0.4.0 (appended: target numbers stored in 0.3.x states keep their meaning)
                          syCutoff,     // semitones on the synth filter cutoff
                          syShape,      // 0..1 added to the synth shape (spectral flow position / 808 residual)
                          syDecay,      // fraction: synth body/amp decay x (1 + offset)
                          syDrop,       // semitones added to the 808 pitch drop
                          syPunch,      // 0..1 added to the punch share
                          syReso,       // 0..1 added to the filter resonance
                          scAttackTilt, // SCME: dB/oct on the attack tilt
                          scBodyTilt,   // SCME: dB/oct on the body tilt
                          scDecayScale, // SCME: fraction, ring time x (1 + offset)
                          scDriveDb,    // SCME: dB on the modal drive
                          scPluck,      // SCME: position added
                          scCutoffSemis,// SCME: semitones on the modal filter
                          // ---- 0.5.2 (E10, appended): synth performance layers, -1..1 (0 = the preset as voiced)
                          syWeight,     // > 0: phase-locked H2/H3 + up to +1.5 dB H1 (denser); < 0: residual down to -6 dB (leaner)
                          syBite,       // > 0: residual (never H1) up to +9 dB with a 15 ms attack accent; < 0: down to -4 dB
                          syMotion,     // 0..1: tape wow (0.45 Hz, 8 cents) + flutter (4.2 Hz, 1.5 cents) on the partials above H1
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
    float releaseMs = 180.0f;   // 0.5.2: 0 .. 12000 ms. Synth: -60 dB at T then exact end; string: T60 of the finger mute
    float levelDb = 0.0f;       // -24 .. +12 dB
    // ---- 0.5.1
    float finger = 0.0f;        // 0..1: alternating-finger variation of pluck position / contact release (0 = 0.4.0)
    float releaseNoiseDb = -60.0f; // -60 (off) .. -12 dB: seeded release-noise burst coupled to mute speed
};

// Internal switches: not host parameters. The plugin always uses the defaults; tests and the comparison tools
// use them for reference renders and ablations.
struct VantaInternal
{
    vanta::Sensing sensing = vanta::Sensing::magnetic;
    double crossoverHz = 130.0;   // chosen from `xrender --crossover` (70-160 Hz candidates; Documentation/VALIDATION.md)
    double splitRho = 0.0;        // 0.4.0 ablation: > 0 -> note-aware crossover clamp(rho f0, 50, 400) Hz per voice (`xrender --character`)
    bool tension = true, settle = true, noise = true, drive = true;
    int stringAA = 0;             // 0.5.1 research switch: 0 = by model, 1 FIR+ADAA1, 2 FIR+ADAA2, 3 IIR+ADAA1
};

// ---- 0.4.0: VANTA source generators (one engine, specialised sources under shared voice/control/gain infrastructure)
enum class Generator : int { string = 0, resonant, sustained, digital };   // String | 808 | Sustain | Digital
enum class EngineKind : int { vanta = 0, scme };                           // VANTA (default) | SCME (restored 0.2 engine)
enum class SynthWave : int { sine = 0, triangle, saw, square, pulse };
enum class DigitalTable : int { hollow = 0, wood, nasal, glass, keys };
enum class SynthFilter : int { off = 0, lp12, ladder, bp };
enum class PhasePolicy : int { reset = 0, free };   // reset: new strike at phase 0, old note choked over 4 ms; free: phase-continuous

// Synth generator parameters in plain units (Documentation/VANTA_DSP_ARCHITECTURE.md section 0.4).
// Shared with the string: dynamics, velocity tone, drive (dB), release, level (VantaParams).
struct SynthParams
{
    SynthWave wave = SynthWave::sine;          // SUSTAIN: spectral family; 808: parity of the harmonic residual
    DigitalTable table = DigitalTable::hollow; // DIGITAL: spectral-frame family
    float shape = 0.0f;         // 0..1: SUSTAIN spectral-flow position; 808 residual amount; DIGITAL sustain frame
    float shapeEnv = 0.0f;      // -1..1: SUSTAIN shape offset at the strike (decays with toneMs); 808 attack brightness
    float toneMs = 120.0f;      // 5..3000 ms: spectral settle time (808 beta(t), SUSTAIN flow, DIGITAL frame timeline x/40 ms)
    float dropSemis = 0.0f;     // 0..36: 808 fast pitch drop at the strike
    float dropMs = 6.0f;        // 1..80 ms: fast drop time constant
    float tailCents = 0.0f;     // 0..100: slow pitch settle
    float tailMs = 80.0f;       // 20..400 ms: slow settle time constant
    float punch = 0.25f;        // 0..1: energy share of the fast (punch) decay
    float punchMs = 120.0f;     // 10..500 ms: punch T60
    float decayS = 1.5f;        // 0.05..30 s: body T60 (808) / amp decay T60 to the sustain level
    float sustain = 1.0f;       // 0..1: level held while the key is down (808 held variant, synth sustain)
    float attackMs = 0.0f;      // 0..500 ms
    float clickDb = -60.0f;     // -60 (off) .. 0 dB: strike click (808 beater pulse, DIGITAL contact)
    float asym = 0.0f;          // 0..1: even-harmonic (asymmetric) share of the drive residual
    SynthFilter filter = SynthFilter::off;
    float cutoffHz = 8000.0f, reso = 0.0f, fenvSemis = 0.0f, fdecayMs = 300.0f, keyTrack = 0.5f;
    bool subLock = false;       // fundamental + sub bypass the filter (low end stays exactly as generated)
    float detuneCents = 0.0f;   // 0..50: detuned residual layer
    float layer = 0.0f;         // 0..1: level of the detuned residual layer (the fundamental is never doubled)
    float sub = 0.0f;           // 0..1: phase-locked sine one octave down
    float drift = 0.0f;         // 0..1: slow seeded pitch drift (log frequency, low-passed noise)
    PhasePolicy phase = PhasePolicy::reset;
    float color = 0.0f;         // 0..1: DIGITAL bandwidth model (key-tracked low-pass on the residual)
    // ---- 0.5.1 (defaults = the current engine; there is no older-engine mode)
    bool ladderHold = true;     // ladder: parallel low restore K/(1+K) LP2(x) at 8 f0 (false: classic sqrt(1+K) makeup)
    int lockMode = 1;           // Sub Lock range: 0 fundamental + sub, 1 + low harmonics to 150 Hz
    int drivePos = 1;           // 0 projection before the filter, 1 after the filter
    int driveType = 0;          // 0 harmonic projection, 1 projection + true saturation of the residual (2x, ADAA)
    int asymMode = 0;           // 0 static asymmetric share, 1 dynamic: share rises with level (A50 = 0.25)
    float bodySat = 0.0f;       // 0..1: 808 body law: projection -> protected literal waveform (harmonics follow compression)
    float levelBendCents = 0.0f;// 0..16 cents x (A^2 - S^2): level-coupled pitch (settles to 0 on a held note)
    float transDb = -60.0f;     // -60 (off) .. 0 dB: pitched noise burst at the strike
    float transMs = 4.0f;       // 2..8 ms
    float transToneHz = 2500.0f;// 500..8000 Hz
    float velCutSemis = 0.0f;   // -24..24 st x (2v - 1) on the filter cutoff
    float velFenv = 0.0f;       // -1..1: filter-envelope amount x (1 + d (2v - 1))
    float formant = 0.0f;       // 0..1: DIGITAL fixed-frequency formants (520 Hz +4 dB 0.33 oct, 1250 Hz +3 dB 0.40 oct) x amount
};

// 0.5.1 modulation (synth sources). Zero depths null exactly.
struct ModParams
{
    float lfoRateHz = 5.0f; int lfoShape = 0; bool lfoKeySync = true;   // 0 sine, 1 triangle
    float lfoDelayMs = 0.0f, lfoFadeMs = 0.0f;
    float lfoPitchCents = 0.0f, lfoCutSemis = 0.0f, lfoGrowl = 0.0f, lfoDriveDb = 0.0f;
    float pressCutSemis = 0.0f, pressVibCents = 0.0f;
    int wheelMode = 0;          // 0 MOTION macro (0.4.0), 1 vibrato (+50 cents x wheel; MOTION untouched)
};

// SCME (State-Coupled Modal Excitation, X 0.2) restored as a selectable engine. Parameter IDs sc_* as in 0.2.
enum class ScmeFilter : int { lp = 0, bp, hp };
struct ScmeParams
{
    int   modes = 24;                       // 8..32
    float inharmonicity = 0.0f;             // B, 0..0.0005
    float t60Base = 2.5f, t60Min = 0.15f;   // s
    float damping = 0.6f, dampingCurve = 1.2f;
    float pluck = 0.20f, pickup = 0.12f;
    float velCurve = 1.4f;
    float velBright = 0.5f;
    float attackTiltDb = 6.0f;
    float bodyTiltDb = -6.0f;
    float oddEvenDb = 0.0f;
    float transientMs = 40.0f;
    bool  saturation = true;
    float driveDb = 6.0f;
    ScmeFilter filter = ScmeFilter::lp;
    float cutoffHz = 12000.0f, resonance = 0.0f, keyTrack = 0.0f;
    float attackMs = 1.0f, releaseMs = 250.0f;
    float levelDb = 0.0f;
};
struct ScmeAblation { bool excitation = true, harmonicState = true, nonlinear = true, inharmonicity = true; };

// 0.5.0 synth candidates (VANTA_DSP_Research_and_Architecture_0.5.0.md sections 2-3). Internal switches, NOT host
// parameters and not saved: tests and the lab harness (tools/xlab.cpp) recall them by value. The host parameters
// (sy_ladder, sy_lock_mode, sy_drive_pos, sy_asym_mode) select candidates on top of these defaults.
struct SynthInternal
{
    int ladderComp = 0;          // synth::LadderComp: 0 legacy sqrt(1+K) makeup | 1 A input makeup | 2 B HP in the loop | 3 C parallel restore
    double ladderAuxRatio = 0;   // B: loop HP corner / f0 (0 -> 0.75); C: restoration corner / f0 (0 -> 2), clamped < 0.45 fs
    int driveHarm = 48;          // projection harmonics (synth::kDriveHarmMax; the lab may lower it to compare)
    int drivePlace = 0;          // 0 pre-filter (0.4.0) | 1 post-filter (oscillator-synchronous injection after the filter)
    int lockPolicy = 0;          // 0 fundamental + sub (0.4.0) | 1 expanded: + low harmonics weighted 1 at 90 Hz -> 0 at 150 Hz
    double asymEnvMax = -1;      // < 0: 0.4.0 linear asymmetric mix; >= 0: envelope-dependent b(A) = bmax A^2 / (A^2 + A50^2)
    double asymA50 = 0.25;
    double shareCapDb = 99;      // weight-preserving drive: target sub-power fraction eta (dB, e.g. -6); >= 0 disables
};

struct Patch
{
    EngineKind engine = EngineKind::vanta;
    Generator generator = Generator::string;
    SynthParams sy;
    ScmeParams sc;
    ScmeAblation ablate;
    SynthInternal syInternal;   // 0.5.0 research switches (internal)
    ModParams mod;              // 0.5.1 modulation
    int glideCurve = 0;         // 0 linear in semitones (0.4.0), 1 ease (exp time response, exact endpoint), 2 constant rate (glide time per octave)
    VantaParams vt;
    VantaInternal internal;
    // macros 0..1 and output
    float weight = 0.5f, bite = 0.3f, motion = 0.0f, outputDb = 0.0f;
    // 0.5.2 stereo width (E11): side = width x bounded, decorrelated upper band of the mid, high-passed at widthCutHz
    // (LR4 on the side only). The mono sum (L + R) / 2 is exactly the mono instrument. 0 = mono (0.5.1 output).
    float width = 0.0f, widthCutHz = 160.0f;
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
