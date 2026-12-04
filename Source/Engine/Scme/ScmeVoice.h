// X engine - SCME voice (Stages 2-5): one note of State-Coupled Modal Excitation.
//
//   note-on -> excitation A_k (pluck x pickup x velocity)  ->  ModalBank (damped modes, f_k, T60_k)
//           -> harmonic state h -> per-mode weights G_k     ->  sum_k G_k Re z_k
//           -> x pre-gain x level -> shared tanh nonlinearity with first-order ADAA (R 6.9, 4.6)
//           -> TPT SVF (LP/BP/HP, R 4.9) -> amp/release envelope (R 6.8) -> out (mono, added)
//
// Control rate: every kControlBlock samples (counted from note-on, so independent of host block size) the voice
// updates pitch (glide/bend), the modal configuration, smoothed parameters and the harmonic-state weights.
// Real-time: fixed-size state only; no allocation, locks or I/O.
#pragma once
#include "ScmeEffective.h"
#include "HarmonicState.h"
#include "ModalBank.h"
#include "ModalExcitation.h"
#include "ScmeModules.h"
#include "../Params.h"

namespace xe::scme
{
class ScmeVoice
{
public:
    static constexpr int kControlBlock = 16;
    static constexpr float kPreGain = 0.35f;   // unit-energy excitation -> about -9 dBFS peak per voice before drive

    void prepare (double internalFs) noexcept;
    // fromNote >= 0: start at that pitch and glide to `note` (poly portamento)
    void start (int note, float velocity, bool glideFromCurrent, float glideMs, const Patch&, const Effective&, int fromNote = -1) noexcept;
    void glideTo (int note, float glideMs) noexcept;
    void release() noexcept;
    void ungate() noexcept { gated = false; }        // one-shot: no release, the modes ring out
    void beginStealFade() noexcept;
    void hardReset() noexcept;
    bool isActive() const noexcept { return stealFade > 0 || (amp.active() && ! bank.isSilent()); }
    bool isGated() const noexcept { return gated; }
    int note() const noexcept { return currentNote; }
    uint64_t age = 0;
    int pendingNote = -1; float pendingVel = 0;     // started by the voice itself when its steal fade ends

    // ---- 0.4.0 adapter for the shared voice manager (Engine). SCME keeps its 0.2 semantics: a mono note change restarts
    // the same voice (additive excitation, envelope from its current level), glide "Always" glides from the current pitch.
    void strike (int note, float velocity, const Patch& p, const Effective& e, double fromPitch = -1.0, float glideMs = 0.0f) noexcept
    {
        if (fromPitch >= 0.0 && glideMs > 0.0f && isActive()) start (note, velocity, true, glideMs, p, e);
        else start (note, velocity, false, glideMs, p, e, fromPitch >= 0.0 ? (int) std::lround (fromPitch) : -1);
    }
    void release (bool, double) noexcept { release(); }
    double pitchNow() const noexcept { return pitch; }
    bool monoInPlace (const Patch&, bool) const noexcept { return true; }   // 0.2: one mono voice, restarted in place
    bool polySameNoteInPlace() const noexcept { return false; }             // 0.2: a repeated poly note takes a new voice

    // adds n samples (mono) into out
    void render (float* out, int n, const Patch&, const Effective&, float bendSemis) noexcept;

    // inspection (tests, UI)
    const ModalBank& modes() const noexcept { return bank; }
    double transientState() const noexcept { return hs.h; }
    float currentTiltDb() const noexcept { return lastTilt; }

private:
    void control (const Patch&, const Effective&) noexcept;
    ModalConfig configFor (const Patch&, const Effective&) const noexcept;

    double fs = 48000;
    ModalBank bank;
    HarmonicState hs;
    Adaa1 shaper;
    Svf svf;
    Adsr amp;
    ModalConfig appliedCfg {};
    int currentNote = 60, ctrlLeft = 0;
    bool gated = false, snapNext = true;
    float vel = 1, velFactor = 1, bend = 0, lastTilt = 0;
    double pitch = 60, glideFrom = 60, glideTarget = 60, glideT = 1, glideInc = 0;
    // smoothed control values (one-pole per control block) and per-sample interpolators
    float sAtt = 0, sBody = 0, sOdd = 0, sDrive = 1, sCut = 0, sLevel = 1;
    float drive = 1, driveInc = 0, comp = 1, compInc = 0, level = 1, levelInc = 0, fg = 0.5f, fgInc = 0, fk = 2;
    int stealFade = 0, stealLen = 1; float stealGain = 1;
};
} // namespace xe::scme
