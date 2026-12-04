#include "ScmeVoice.h"

namespace xe::scme
{
void ScmeVoice::prepare (double internalFs) noexcept
{
    fs = internalFs;
    bank.prepare (fs);
    bank.setWeightCapDb (HarmonicState::kMaxGainDb);
    appliedCfg = ModalConfig {};
    bank.setConfig (appliedCfg);
    hardReset();
}

void ScmeVoice::hardReset() noexcept
{
    bank.reset();
    amp.kill();
    shaper.reset();
    svf.reset();
    hs.h = 0.0;
    gated = false; stealFade = 0; stealGain = 1.0f; ctrlLeft = 0; snapNext = true;
}

ModalConfig ScmeVoice::configFor (const Patch& p, const Effective& e) const noexcept
{
    ModalConfig c;
    c.numModes = p.sc.modes;
    c.inharmonicity = p.ablate.inharmonicity ? p.sc.inharmonicity : 0.0;
    c.t60Base = (double) p.sc.t60Base * (double) e.scT60Scale;
    c.t60Min = std::min ((double) p.sc.t60Min, c.t60Base);
    c.dampingDiff = p.sc.damping;
    c.dampingCurve = p.sc.dampingCurve;
    return ModalBank::sanitize (c);
}

void ScmeVoice::start (int note, float velocity, bool glideFromCurrent, float glideMs, const Patch& p, const Effective& e, int fromNote) noexcept
{
    const bool fresh = ! isActive();
    if (fresh) hardReset();
    currentNote = note; gated = true;
    vel = std::isfinite (velocity) ? std::clamp (velocity, 0.0f, 1.0f) : 1.0f;
    velFactor = 1.0f - std::clamp (p.sc.velBright, 0.0f, 1.0f) * (1.0f - vel);

    if (glideFromCurrent && glideMs > 0.0f && ! fresh)
    { glideFrom = pitch; glideTarget = note; glideT = 0.0; glideInc = 1.0 / (glideMs * 0.001 * fs); }
    else if (fromNote >= 0 && glideMs > 0.0f)
    { pitch = glideFrom = fromNote; glideTarget = note; glideT = 0.0; glideInc = 1.0 / (glideMs * 0.001 * fs); }
    else
    { pitch = glideFrom = glideTarget = note; glideT = 1.0; }

    // configuration and pitch at the strike
    appliedCfg = configFor (p, e);
    bank.setConfig (appliedCfg);
    bank.setFundamental (noteToHz (pitch + bend));

    hs.trigger();
    if (fresh)
    {
        // weights at h = 1 must be in place before the strike: newly excited modes start at their target gain
        const float att = e.scBodyTilt + (e.scAttackTilt - e.scBodyTilt) * velFactor;
        const float tilt = p.ablate.harmonicState ? att : e.scBodyTilt;
        float w[ModalBank::kMaxModes];
        HarmonicState::weightsUncapped (tilt, p.sc.oddEvenDb, ModalBank::kMaxModes, w);
        bank.setWeights (w, ModalBank::kMaxModes, 0);
        lastTilt = tilt;
    }

    // excitation (R 6.5): unit-energy pluck x pickup, velocity^gamma, all modes at phase -pi/2 (P6), additive (P7)
    float a[ModalBank::kMaxModes], ph[ModalBank::kMaxModes];
    const int n = appliedCfg.numModes;
    if (p.ablate.excitation) ModalExcitation::pluckPickup (e.scPluck, p.sc.pickup, n, a);
    else                     ModalExcitation::neutral (n, a);
    const float vg = ModalExcitation::velocityGain (vel, p.sc.velCurve);
    for (int k = 0; k < n; ++k) { a[k] *= vg; ph[k] = ModalExcitation::kStartPhase; }
    bank.excite (a, ph, n);

    amp.set (std::max (0.05f, p.sc.attackMs), 1.0f, 1.0f, std::max (1.0f, p.sc.releaseMs), fs);
    amp.gateOn();
    ctrlLeft = 0;            // control runs at the strike sample: the control grid is relative to note-on
    snapNext = snapNext || fresh;
}

void ScmeVoice::glideTo (int note, float glideMs) noexcept
{
    currentNote = note; gated = true;
    if (glideMs <= 0.0f) { pitch = glideFrom = glideTarget = note; glideT = 1.0; return; }
    glideFrom = pitch; glideTarget = note; glideT = 0.0; glideInc = 1.0 / (glideMs * 0.001 * fs);
}

void ScmeVoice::release() noexcept
{
    gated = false;
    amp.gateOff();
}

void ScmeVoice::beginStealFade() noexcept
{
    stealLen = std::max (1, (int) (0.004 * fs));   // 4 ms linear fade, as the classic voice
    stealFade = stealLen;
    stealGain = 1.0f;
}

void ScmeVoice::control (const Patch& p, const Effective& e) noexcept
{
    constexpr int N = kControlBlock;

    // pitch: glide in semitone space at control rate (phase stays continuous: only rotation changes)
    if (glideT < 1.0) { glideT = std::min (1.0, glideT + glideInc * N); pitch = glideFrom + (glideTarget - glideFrom) * glideT; }
    bank.setFundamental (noteToHz (pitch + bend));

    const ModalConfig cfg = configFor (p, e);
    if (cfg.numModes != appliedCfg.numModes || cfg.inharmonicity != appliedCfg.inharmonicity || cfg.t60Base != appliedCfg.t60Base
        || cfg.t60Min != appliedCfg.t60Min || cfg.dampingDiff != appliedCfg.dampingDiff || cfg.dampingCurve != appliedCfg.dampingCurve)
    {
        appliedCfg = cfg;
        bank.setConfig (cfg);
    }

    // parameter smoothing: one pole, 20 ms, evaluated per control block
    const float cs = snapNext ? 0.0f : (float) std::exp (-(double) N / (fs * 0.020));
    auto sm = [cs] (float& s, float t) { s = t + cs * (s - t); };
    sm (sAtt, e.scAttackTilt); sm (sBody, e.scBodyTilt); sm (sOdd, p.sc.oddEvenDb);
    sm (sDrive, p.ablate.nonlinear && p.sc.saturation ? e.scDriveGain : 1.0f);
    sm (sCut, e.scCutoffSemis + p.sc.keyTrack * (float) (pitch - 60.0));
    sm (sLevel, e.scLevel);

    // harmonic state (R 6.6): weights for the END of this block; the bank moves geometrically toward them
    const double hEnd = hs.advance (N, fs, p.sc.transientMs * 0.001);
    const float att = sBody + (sAtt - sBody) * velFactor;
    const float tilt = p.ablate.harmonicState ? HarmonicState::tiltAt (hEnd, att, sBody) : sBody;
    float w[ModalBank::kMaxModes];
    HarmonicState::weightsUncapped (tilt, sOdd, ModalBank::kMaxModes, w);
    bank.setWeights (w, ModalBank::kMaxModes, N);
    lastTilt = tilt;

    // per-sample linear interpolators for drive, make-up, level and filter g
    const float compT = 1.0f / std::sqrt (std::max (1.0f, sDrive));
    const double fc = std::clamp (440.0 * std::pow (2.0, sCut / 12.0), 16.0, 0.45 * fs);
    const float gT = (float) std::tan (kPi * fc / fs);
    if (snapNext) { drive = sDrive; comp = compT; level = sLevel; fg = gT; }
    driveInc = (sDrive - drive) / N; compInc = (compT - comp) / N; levelInc = (sLevel - level) / N; fgInc = (gT - fg) / N;
    fk = 2.0f - 1.96f * std::clamp (p.sc.resonance, 0.0f, 1.0f);
    snapNext = false;
    ctrlLeft = N;
}

void ScmeVoice::render (float* out, int n, const Patch& p, const Effective& e, float bendSemis) noexcept
{
    bend = bendSemis;
    const bool nl = p.ablate.nonlinear && p.sc.saturation;
    const bool aa = p.quality != Quality::eco;
    int i = 0;
    while (i < n && isActive())
    {
        if (ctrlLeft == 0) control (p, e);
        int len = std::min (n - i, ctrlLeft);
        if (stealFade > 0) len = std::min (len, stealFade);

        float buf[kControlBlock] {};
        bank.render (buf, len);
        for (int j = 0; j < len; ++j)
        {
            drive += driveInc; comp += compInc; level += levelInc; fg += fgInc;
            float x = buf[j] * kPreGain * level;
            if (nl) x = shaper.process (Shape::tanh, x * drive, aa) * comp;   // shared nonlinearity on the modal sum (R 6.9)
            float lp, bp, hp;
            svf.tick (x, fg, fk, lp, bp, hp);
            float y = p.sc.filter == ScmeFilter::lp ? lp : p.sc.filter == ScmeFilter::bp ? bp : hp;
            y *= amp.next();
            if (stealFade > 0) { stealGain = std::max (0.0f, stealGain - 1.0f / (float) stealLen); y *= stealGain; }
            out[i + j] += y;
        }
        ctrlLeft -= len;
        i += len;

        if (stealFade > 0 && (stealFade -= len) == 0)
        {
            hardReset();
            if (pendingNote >= 0) { const int pn = pendingNote; pendingNote = -1; start (pn, pendingVel, false, 0.0f, p, e); }
        }
        else if (! amp.active())
            bank.reset();   // release finished: silence the modes so the next note starts fresh
    }
}
} // namespace xe::scme
