// VANTA 0.4 synth voice: the RESONANT (808), SUSTAINED (sub / analog) and DIGITAL (workstation) generators.
//
//   pitch    f(t) = f_note 2^{(c_fast e^{-t/tf} + c_slow e^{-t/ts} + drift) / 1200}, midpoint phase integration
//   source   b = sin(theta)  (the fundamental, always generated exactly)
//            808:     + residual sum_k a_k(t) sin(k theta), a_k ~ k^-beta(t), beta dark <- bright over toneMs
//            SUSTAIN: + residual tables (spectral family, flow position shape + shapeEnv e^{-t/toneMs})
//            DIGITAL: + residual tables (attack frames 0/8/40/120 ms x toneMs/40 ms), key-tracked bandwidth
//            + detuned residual layer (never the fundamental), + phase-locked sub octave
//   drive    projection residual A sum_k T_k(g A) basis_k(theta): adds the harmonics of a saturated sine while
//            the fundamental stays exactly b (no aliasing: every partial below 0.48 fs)
//   amp      A = S + (1 - S) sqrt(w e^{-2 s_p t} + (1 - w) e^{-2 s_b t}), attack ramp, release / choke
//   filter   off | TPT SVF LP12 | 4-stage ladder with bounded tanh feedback | SVF BP; optional sub lock (b + sub bypass)
//
// Control rate: every kControl samples counted from the strike (block-size invariant). Real-time: fixed state only;
// the shared tables are built at prepare() (outside the audio thread).
#pragma once
#include "Params.h"
#include "SynthDsp.h"
#include "VantaNonlinear.h"

namespace xe
{
// Effective (macro-applied, clamped) synth values; computed once per parameter update by the engine.
struct SynthEffective
{
    Generator gen = Generator::resonant;
    int family = 0;                  // synth::Family of SUSTAIN / DIGITAL
    double shape = 0, shapeEnv = 0, toneS = 0.12, dropCents = 0, dropS = 0.006, tailCents = 0, tailS = 0.08;
    double punch = 0.25, punchT60 = 0.12, decayT60 = 1.5, sustain = 1, attackS = 0, clickGain = 0, asym = 0;
    SynthFilter filter = SynthFilter::off;
    double cutoffSemis = 0, reso = 0, fenvSemis = 0, fdecayS = 0.3, keyTrack = 0.5;
    bool subLock = false;
    double detuneCents = 0, layer = 0, sub = 0, drift = 0, color = 0;
    PhasePolicy phase = PhasePolicy::reset;
    double driveDb = 0, releaseS = 0.18, level = 1, dynamics = 0.6, velTone = 0.5;
    SynthInternal in;                // 0.5.0 candidates (defaults: 0.4.0 behaviour); 0.5.1 host parameters map onto it
    // ---- 0.5.1
    int driveType = 0, glideCurve = 0;
    double bodySat = 0, levelBendCents = 0, transGain = 0, transS = 0.004, transToneHz = 2500, velCutSemis = 0, velFenv = 0, formant = 0;
    ModParams mod; double wheel = 0, pressure = 0;
    // ---- 0.5.2 (E10) performance layers
    double weight = 0, bite = 0, motion = 0;
};

class SynthVoice
{
public:
    static constexpr int kControl = 16;
    static constexpr float kGain = 0.22f;           // sine at full velocity: ~-16 dBFS short-term before the preset trim
    static constexpr double kRetire = 1.0e-5;       // envelope below this (-100 dB) after the gate: the voice ends

    void prepare (double sampleRate, uint32_t seed) noexcept;
    double lastDriveLambda() const noexcept { return driveLambda; }   // 0.5.0 share-cap gain (tests)
    void hardReset() noexcept;
    void strike (int note, float velocity, const Patch&, const SynthEffective&, double fromPitch = -1.0, float glideMs = 0.0f) noexcept;
    void glideTo (int note, float glideMs) noexcept;
    void release (bool choke, double releaseS) noexcept;   // choke: 4 ms fade (phase-reset policy, engine/generator switch)
    void ungate() noexcept;                                // one-shot: decay continues, the sustain floor fades
    void beginStealFade() noexcept;
    void render (float* out, int n, const Patch&, const SynthEffective&, float bendSemis) noexcept;

    bool isActive() const noexcept { return active || stealFade > 0; }
    bool isGated() const noexcept { return gated; }
    int note() const noexcept { return currentNote; }
    double pitchNow() const noexcept { return pitch; }
    bool usesDelayedPath() const noexcept { return satOn; }   // 0.5.1 Saturate: the 2x stage carries 16 samples (latched per strike)
    bool monoInPlace (const Patch& p, bool) const noexcept { return p.sy.phase == PhasePolicy::free; }
    bool polySameNoteInPlace() const noexcept { return false; }
    uint64_t age = 0;
    int pendingNote = -1; float pendingVel = 0;

    // ---- inspection (tests)
    double phaseNow() const noexcept { return phase; }
    double frequencyNow() const noexcept { return fPrev; }
    double envelopeNow() const noexcept { return envNow; }
    Generator generator() const noexcept { return gen; }
    uint32_t strikes() const noexcept { return strikeCount; }

private:
    void control (const Patch&, const SynthEffective&) noexcept;
    double envelope() noexcept;   // advances one sample

    double fs = 48000; uint32_t seed = 1, strikeCount = 0;
    bool active = false, gated = false, oneShot = false, snap = true;
    Generator gen = Generator::resonant; int family = 0, frames = 3;
    int currentNote = 60, ctrlLeft = 0;
    double t = 0;                                   // seconds since the strike
    // pitch (semitones) and phase (cycles)
    double pitch = 60, glideFrom = 60, glideTarget = 60, glideT = 1, glideInc = 0, bendSm = 0; float bend = 0;
    double semis = 60, semisInc = 0;                // per-sample interpolated log pitch (note + bend + tuning + drift)
    double phase = 0, phase2 = 0, phaseSub = 0, fPrev = 0, detuneRatio = 1;
    synth::PitchTrajectory traj;
    double driftState[2] {}, driftCents = 0; Rng driftRng;
    // amplitude
    synth::Reservoir res;
    double sustainLevel = 1, rel = 1, relMul = 1, relOneShot = 1, envNow = 0, velAmp = 1;
    // 0.5.2 (E4/E6): gated release = level at note-off x one exponential slope (-60 dB at T), the body decay no longer
    // multiplies it; a 5 ms raised-cosine terminal fade ends the tail exactly at T
    double relHold = 0; long relLeft = -1, relFadeLen = 1;
    double atkFrom = 0, atkPos = 1, atkInc = 0;
    // residual / drive coefficients (start of block + per-sample increment)
    std::array<double, synth::kBasisHarmMax + 1> rc {}, rcInc {}, dc {}, dcInc {};
    // 0.5.0 expanded lock (k = 2..3 of the table branch, protected = c(kf) a_k sin(k theta + ph_k)); 808: weight on rc[k]
    std::array<double, 4> lkS {}, lkC {}, lkSInc {}, lkCInc {}; double lock808[4] {}; int kLock = 0;
    double lockC[4] {}; bool lockSnap = true;
    double posGlide = 0, lastPos = -1;   // 0.5.2: in-place re-strike glides the table position from where it was (3 ms)   // 0.5.2: smoothed route weight per protected harmonic (no step on a pitch change)
    int kResid = 0, kDrive = 0, kBasis = 0;
    double betaBright = 1.6, residAmount = 0, residNorm = 1; bool residOdd = false;
    // tables
    synth::MipChoice mip; int frameA = 0; double wFrame = 0, wFrameInc = 0, layerLevel = 0, subLevel = 0;
    // filter
    vanta::Svf svf, colorSvf; synth::Ladder ladder; synth::LadderCandidate ladCand; double ladAuxG = 0.1;
    float fg = 0.1f, fgInc = 0, fk = 1.4f, colorG = 0.5f; double ladK = 0;
    // click
    double clickRe = 0, clickIm = 0, clickCr = 1, clickCi = 0, clickEnv = 0, clickDecay = 0, clickGain = 0, clickOn = 0, clickOnInc = 0;
    bool clickNoise = false; Rng clickRng; vanta::Svf clickBp;
    // level
    double lev = 1, levInc = 0;
    double driveLambda = 1;
    int stealFade = 0, stealLen = 1; float stealGain = 1; bool chokeOnly = false;
    // ---- 0.5.1
    bool satOn = false; int satDrain = 0;
    vanta::Upsampler2x up; vanta::Downsampler2x down; vanta::Saturator sat2x; vanta::Delay16 lowDelay, extraDelay;
    double satG = 0, satMk = 1;
    double strikeVel = 1, lastResA = 1, lbCents = 0, levelBend = 0;
    int glideCurve = 0; double glideMsReq = 0;
    double lfoPhase = 0, lfoAge = 0, lfoVal = 0, wheelSm = 0, pressSm = 0;
    int transLeft = 0, transLen = 1; double transGain = 0, transPh = 0, transTone = 2500; Rng transRng; vanta::Svf transBp; float transG = 0.1f;
    synth::Peaking fm1, fm2; double formantOn = 0;
    // 0.5.2 (E10): smoothed performance layers (20 ms) and the tape phase offset of the partials above H1 (radians)
    double wSm = 0, bSm = 0, mSm = 0, tapeDelta = 0, tapeT = 0; bool layersSnap = true;
    synth::Peaking weightEq; double weightEqGain = 0; bool weightAdd = false;   // body boost on the residual at ~2.5 f0
    void startGlide (double from, int target, double glideMs) noexcept;
};
} // namespace xe
