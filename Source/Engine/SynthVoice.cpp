#include "SynthVoice.h"

namespace xe
{
using namespace synth;

namespace
{
inline double smoothstep (double x) noexcept { x = std::clamp (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
constexpr double kMinAttackS = 0.0005, kRetriggerSlewS = 0.0015;
// drift: uniform noise through two one-poles at 0.7 Hz (control rate); scaled so the output has unit RMS at 48 kHz (measured)
constexpr double kDriftNorm = 18.0;
}

void SynthVoice::prepare (double sampleRate, uint32_t s) noexcept
{
    fs = sampleRate > 0.0 && std::isfinite (sampleRate) ? sampleRate : 48000.0;
    seed = s; strikeCount = 0; age = 0;
    (void) WaveBank::get(); (void) DriveTable::get(); (void) DriveTable48::get(); (void) lnK();   // build the shared tables here, never in render()
    up.init(); down.init();
    detuneRatio = 1.0;   // 0.5.1 fix (pre-existing): a voice used before prepare() kept its last detune for the first mip choice
    hardReset();
}

void SynthVoice::hardReset() noexcept
{
    active = gated = false; stealFade = 0; stealGain = 1; chokeOnly = false; pendingNote = -1;
    svf.reset(); colorSvf.reset(); ladder.reset(); ladCand.reset(); clickBp.reset();
    clickEnv = 0; envNow = 0; rel = 1; relMul = 1; relLeft = -1; relHold = 0; ctrlLeft = 0; snap = true;
    rc.fill (0); rcInc.fill (0); dc.fill (0); dcInc.fill (0); kResid = kDrive = kBasis = 0;
    lkS.fill (0); lkC.fill (0); lkSInc.fill (0); lkCInc.fill (0); kLock = 0; driveLambda = 1;
    for (auto& c : lockC) { c = 0; }
    posGlide = 0; lastPos = -1;
    lockSnap = true;
    driftState[0] = driftState[1] = 0; driftCents = 0;
    satOn = false; satDrain = 0; up.reset(); down.reset(); sat2x.reset(); lowDelay.reset(); extraDelay.reset();
    lbCents = 0; lastResA = 1; transLeft = 0; transBp.reset(); fm1.reset(); fm2.reset(); formantOn = 0;
    wSm = bSm = mSm = 0; tapeDelta = 0; tapeT = 0; layersSnap = true; weightEq.reset(); weightEqGain = 0;
    lfoVal = 0; wheelSm = 0; pressSm = 0;
}

void SynthVoice::startGlide (double from, int target, double glideMs) noexcept
{
    glideFrom = from; glideTarget = target; glideT = 0.0;
    // constant rate: glide time is the time per octave; T = |dp| / 12 x glide time
    const double T = glideCurve == 2 ? std::abs ((double) target - from) / 12.0 * glideMs * 0.001 : glideMs * 0.001;
    if (T * fs < 1.0) { pitch = glideFrom = glideTarget = target; glideT = 1.0; return; }   // T = 0 / repeated target: snap pitch only
    glideInc = 1.0 / (T * fs);
}

void SynthVoice::strike (int note, float velocity, const Patch& p, const SynthEffective& e, double fromPitch, float glideMs) noexcept
{
    const bool fresh = ! active || stealFade > 0;
    const double v = std::isfinite (velocity) ? std::clamp ((double) velocity, 0.0, 1.0) : 1.0;
    const double prevEnv = fresh ? 0.0 : envNow;
    if (fresh) hardReset();
    active = true; gated = true; oneShot = false;
    gen = e.gen == Generator::string ? Generator::resonant : e.gen;
    family = e.family; frames = kFramesPerFamily[std::clamp (family, 0, (int) Family::count - 1)];
    currentNote = note;
    glideCurve = e.glideCurve;
    if (fromPitch >= 0.0 && glideMs > 0.0f) { pitch = fromPitch; startGlide (fromPitch, note, glideMs); }
    else
    { pitch = glideFrom = glideTarget = note; glideT = 1.0; }
    t = 0.0;
    ++strikeCount;

    // phase policy: a fresh voice (or the reset policy, which always gets a fresh voice from the engine) starts at
    // phase 0 (sin = 0: no onset step); an in-place retrigger keeps every phase (no discontinuity)
    if (fresh)
    {
        phase = 0.0; phaseSub = 0.0;
        Rng r; r.s = seed ^ (0x85EBCA6Bu * strikeCount);
        phase2 = 0.5 * (r.next() + 1.0);          // the layer carries residual only: its phase never beats the low end
        bendSm = bend; fPrev = 0.0;
        driftRng.s = seed ^ 0x27D4EB2Fu;
    }
    // ---- 0.5.1 per-strike state: drive type latched for the voice's life (its bus cannot change mid-note), choke shape,
    // raw velocity for expression, LFO key sync / delay restart, transient burst, DIGITAL formants
    if (fresh)
    {
        satOn = e.driveType == 1; satDrain = 0;
    }
    if (e.mod.lfoKeySync) lfoPhase = 0.0;   // key sync on real strikes only (a legato glide is not a strike); free: phase runs on
    lfoAge = 0.0;
    strikeVel = v;
    levelBend = e.levelBendCents;
    transGain = e.transGain; transLeft = 0;
    if (transGain > 0.0)
    {
        transLen = std::max (8, (int) std::lround (e.transS * fs)); transLeft = transLen; transPh = 0.0; transTone = e.transToneHz;
        transRng.s = seed ^ (0xA54FF53Au * (strikeCount + 3u)); transBp.reset();
        transG = (float) std::tan (kPi * std::min (transTone, 0.45 * fs) / fs);
    }
    formantOn = (e.gen == Generator::digital && e.formant > 0.0) ? e.formant : 0.0;
    if (formantOn > 0.0)
    {
        fm1.set (520.0, 4.0 * formantOn, 0.33, fs); fm2.set (1250.0, 3.0 * formantOn, 0.40, fs);
        if (fresh) { fm1.reset(); fm2.reset(); }
    }
    traj.start (e.dropCents, e.dropS, e.tailCents, e.tailS, fs);
    res.start (e.punch, e.punchT60, e.decayT60, fs);
    sustainLevel = std::clamp (e.sustain, 0.0, 1.0);
    rel = 1.0; relMul = 1.0; relLeft = -1; relHold = 0.0;
    const double prevVelAmp = velAmp;
    velAmp = std::pow (v, 2.0 * std::clamp (e.dynamics, 0.0, 1.0));
    // attack: raised cosine from the current level (in-place retrigger) or from 0. 0.5.2 (E1): the ramp starts from the
    // current OUTPUT level (envelope x velocity gain), so an in-place re-strike at another velocity no longer steps the
    // sounding waveform by the velocity ratio (25 dB event score, Reese Sub with pedal, `xevents --bisect`).
    const double velRatio = velAmp > 1.0e-9 ? prevVelAmp / velAmp : 1.0;
    atkFrom = fresh ? 0.0 : std::clamp (prevEnv * velRatio, 0.0, 4.0);
    const double atk = std::max (e.attackS, fresh ? kMinAttackS : kRetriggerSlewS);
    atkPos = 0.0; atkInc = 1.0 / (atk * fs);
    relOneShot = std::exp (-kLn1000 / (std::max (0.002, e.releaseS) * fs));

    // 808 residual reference (5.4): normalised once per strike against the bright spectrum, never re-normalised as it darkens
    betaBright = 2.6 - 1.9 * 0.5 * (std::clamp (e.shapeEnv, -1.0, 1.0) + 1.0);
    residOdd = p.sy.wave == SynthWave::triangle || p.sy.wave == SynthWave::square;
    {
        double n2 = 0.0;
        for (int k = 2; k <= kResidualHarm; ++k)
            if (! residOdd || (k & 1)) n2 += std::exp (-2.0 * betaBright * lnK()[(size_t) k]);
        residNorm = n2 > 0 ? 1.0 / std::sqrt (n2) : 0.0;
    }

    // click (5.4): 808/SUSTAIN a damped tone pulse, DIGITAL a seeded band-passed contact noise
    clickGain = e.clickGain;
    clickNoise = gen == Generator::digital;
    if (clickGain > 0.0)
    {
        const double fc = std::clamp (10.0 * noteToHz (note + p.tuningSemis), 900.0, 3500.0);
        clickRe = 0.0; clickIm = 1.0; clickCr = std::cos (kTwoPi * fc / fs); clickCi = std::sin (kTwoPi * fc / fs);
        clickEnv = 1.0; clickDecay = std::exp (-1.0 / ((clickNoise ? 0.004 : 0.0015) * fs));
        clickOn = 0.0; clickOnInc = 1.0 / (0.00025 * fs);
        clickRng.s = seed ^ (0x9E3779B9u * (strikeCount + 7u)); clickBp.reset();
    }
    else clickEnv = 0.0;
    ctrlLeft = 0;   // the control grid restarts at the strike: identical output for any host block size
}

void SynthVoice::glideTo (int note, float glideMs) noexcept
{
    currentNote = note; gated = true;
    if (glideMs <= 0.0f) { pitch = glideFrom = glideTarget = note; glideT = 1.0; return; }
    startGlide (pitch, note, glideMs);   // mid-slide retarget starts at the current interpolated pitch; phase never resets
}

void SynthVoice::release (bool choke, double releaseS) noexcept
{
    if (! active) return;
    if (choke) { beginStealFade(); chokeOnly = true; gated = false; return; }
    gated = false;
    const double T = std::max (0.002, releaseS);
    relMul = std::exp (-kLn1000 / (T * fs));
    // snapshot the level actually sounding (attack ramp included) and end the attack: the release starts continuous
    relHold = envNow; atkPos = 1.0;
    relLeft = std::max (1L, (long) std::lround (T * fs));
    relFadeLen = std::min (relLeft, std::max (1L, (long) std::lround (0.005 * fs)));
}

void SynthVoice::ungate() noexcept
{
    // one-shot: the decaying part rings out, the sustain floor (held variant) fades with the release
    gated = false; oneShot = true;
}

void SynthVoice::beginStealFade() noexcept
{
    stealLen = std::max (1, (int) (0.004 * fs));
    stealFade = stealLen; stealGain = 1.0f;
}

double SynthVoice::envelope() noexcept
{
    const double dec = res.amp(); res.advance();
    lastResA = sustainLevel + (1.0 - sustainLevel) * dec;   // pre-attack normalised reservoir incl. the held level (level bend)
    double a;
    if (gated) a = sustainLevel + (1.0 - sustainLevel) * dec;
    else if (oneShot) a = sustainLevel * rel + (1.0 - sustainLevel) * dec;
    else if (relLeft < 0) a = (sustainLevel + (1.0 - sustainLevel) * dec) * rel;   // choke (4 ms fade applied in render): unchanged
    else
    {
        a = relHold * rel;
        {
            if (relLeft < relFadeLen) a *= 0.5 - 0.5 * std::cos (kPi * (double) relLeft / (double) relFadeLen);   // -> exact 0 at T
            if (relLeft > 0) --relLeft;
        }
    }
    if (! gated) rel *= oneShot ? relOneShot : relMul;
    if (atkPos < 1.0) { const double w = 0.5 - 0.5 * std::cos (kPi * atkPos); a = atkFrom + (a - atkFrom) * w; atkPos += atkInc; }
    return a;
}

void SynthVoice::control (const Patch& p, const SynthEffective& e) noexcept
{
    constexpr int N = kControl;
    const double dtBlock = N / fs;

    // ---- pitch: glide (semitones), smoothed bend, drift (low-passed seeded noise on log frequency, 6.2)
    glideCurve = e.glideCurve;
    if (glideT < 1.0)
    {
        glideT = std::min (1.0, glideT + glideInc * N);
        const double u = glideCurve == 1 ? std::expm1 (-4.0 * glideT) / std::expm1 (-4.0) : glideT;   // ease: exact endpoint, no overshoot
        pitch = glideFrom + (glideTarget - glideFrom) * u;
    }
    // ---- 0.5.1 modulation: one LFO per voice (control rate, block midpoint), smoothed pressure and wheel
    {
        const auto& m = e.mod;
        const double sm = std::exp (-dtBlock / 0.010);
        wheelSm = e.wheel + sm * (wheelSm - e.wheel); pressSm = e.pressure + sm * (pressSm - e.pressure);
        if (snap) { wheelSm = e.wheel; pressSm = e.pressure; }
        const bool any = m.lfoPitchCents > 0 || m.lfoCutSemis > 0 || m.lfoGrowl > 0 || m.lfoDriveDb > 0 || m.pressVibCents > 0 || wheelSm > 0;
        if (any)
        {
            const double ph = lfoPhase + 0.5 * std::clamp ((double) m.lfoRateHz, 0.01, 40.0) * dtBlock;
            const double fr = ph - std::floor (ph);
            const double wv = m.lfoShape == 1 ? (fr < 0.5 ? 4.0 * fr - 1.0 : 3.0 - 4.0 * fr) : std::sin (kTwoPi * fr);
            const double dl = std::max (0.0, (double) m.lfoDelayMs) * 0.001, fd = std::max (0.0, (double) m.lfoFadeMs) * 0.001;
            const double amt = lfoAge < dl ? 0.0 : fd > 0.0 ? std::min (1.0, (lfoAge - dl) / fd) : 1.0;
            lfoVal = wv * amt;
        }
        else lfoVal = 0.0;
        lfoPhase += std::clamp ((double) m.lfoRateHz, 0.01, 40.0) * dtBlock; lfoPhase -= std::floor (lfoPhase);
        lfoAge += dtBlock;
    }
    const double modPitchCents = lfoVal * (e.mod.lfoPitchCents + e.mod.pressVibCents * pressSm + 50.0 * wheelSm);
    const double cb = snap ? 0.0 : std::exp (-dtBlock / 0.004);
    bendSm = bend + cb * (bendSm - bend);
    if (e.drift > 0.0)
    {
        const double a = std::exp (-kTwoPi * 0.7 * dtBlock);
        driftState[0] = (1.0 - a) * driftRng.next() * kDriftNorm + a * driftState[0];   // 2-pole low-pass, ~0.7 Hz
        driftState[1] = (1.0 - a) * driftState[0] + a * driftState[1];
        driftCents = e.drift * 6.0 * driftState[1];
    }
    else driftCents = 0.0;
    const double semisEnd = pitch + bendSm + p.tuningSemis + (driftCents + modPitchCents) * 0.01;
    if (snap) semis = semisEnd;
    semisInc = (semisEnd - semis) / N;

    // frequency at the start of this block (pitch drop included) for mip and taper choices; the drop only falls
    const double fNow = noteToHz (semis) * std::exp2 (traj.cents() / 1200.0);
    const double fMax = std::max (fNow, noteToHz (semisEnd) * std::exp2 (traj.cents() / 1200.0)) * std::exp2 (levelBend / 1200.0);
    const double shapeEff = std::clamp (e.shape + lfoVal * e.mod.lfoGrowl, 0.0, 1.0);   // LFO -> growl (normalised units)

    // ---- 808 residual (5.4): a_k = amount k^-beta(t) W(k f / fs) / n_ref, alternating sign (saw phase)
    const double tMid = t + 0.5 * dtBlock;
    kResid = 0;
    residAmount = gen == Generator::resonant ? 0.6 * shapeEff : 0.0;
    std::array<double, kBasisHarmMax + 1> rEnd {};
    if (residAmount > 0.0)
    {
        const double beta = residualBeta (tMid + 0.5 * dtBlock, 2.6, betaBright, e.toneS);
        for (int k = 2; k <= kResidualHarm; ++k)
        {
            if (! (k * fMax < 0.48 * fs)) break;
            if (residOdd && ! (k & 1)) continue;
            rEnd[(size_t) k] = residAmount * residNorm * std::exp (-beta * lnK()[(size_t) k]) * taper (k * fMax / fs) * ((k & 1) ? 1.0 : -1.0);
            kResid = k;
        }
    }
    // ---- drive projection (8.2): T_k(g A) at the block's envelope; A multiplies per sample
    const double vDrive = 8.0 * std::clamp (e.velTone, 0.0, 1.0) * (std::sqrt (velAmp) - 0.5);
    const double g = std::max (0.0, std::pow (10.0, std::clamp (e.driveDb + vDrive + lfoVal * e.mod.lfoDriveDb, 0.0, 48.0) / 20.0) - 1.0);
    satG = g; satMk = vanta::driveMakeup (g);
    kDrive = 0;
    std::array<double, kBasisHarmMax + 1> dEnd {};
    const bool cand48 = e.in.driveHarm > kDriveHarm;
    if (g > 1.0e-4 && ! cand48)
    {
        float T[kDriveHarm - 1];
        const double as = e.in.asymEnvMax >= 0.0 ? asymForLevel (envNow * velAmp, e.in.asymEnvMax, e.in.asymA50) : e.asym;
        DriveTable::get().lookup (g * std::max (envNow, 1.0e-6) * velAmp, as, T);
        for (int k = 2; k <= kDriveHarm; ++k)
        {
            if (! (k * fMax < 0.48 * fs)) break;
            dEnd[(size_t) k] = (double) T[k - 2] * taper (k * fMax / fs);
            kDrive = k;
        }
    }
    else if (g > 1.0e-4)
    {   // candidate: projection to harmonic 48, taper 0.40 -> 0.45 fs
        float T[kDriveHarmMax - 1];
        const int K = std::min (e.in.driveHarm, kDriveHarmMax);
        const double as = e.in.asymEnvMax >= 0.0 ? asymForLevel (envNow * velAmp, e.in.asymEnvMax, e.in.asymA50) : e.asym;
        DriveTable48::get().lookup (g * std::max (envNow, 1.0e-6) * velAmp, as, K, T);
        for (int k = 2; k <= K; ++k)
        {
            if (! (k * fMax < 0.45 * fs)) break;
            dEnd[(size_t) k] = (double) T[k - 2] * taper45 (k * fMax / fs);
            kDrive = k;
        }
    }
    // 0.5.1 body law: harmonics move from the normalised projection (fundamental-relative) toward the protected literal
    // waveform (absolute B_k / g: they shrink as the shaper compresses the fundamental). Fundamental stays exact.
    if (kDrive >= 2 && e.bodySat > 0.0)
    {
        const double as = e.in.asymEnvMax >= 0.0 ? asymForLevel (envNow * velAmp, e.in.asymEnvMax, e.in.asymA50) : e.asym;
        const double c = DriveTable48::get().compression (g * std::max (envNow, 1.0e-6) * velAmp, as);
        const double sc = (1.0 - e.bodySat) + e.bodySat * c;
        for (int k = 2; k <= kDrive; ++k) dEnd[(size_t) k] *= sc;
    }
    // weight-preserving share cap (808 only: its residual is analytic). Bins: fundamental (+ sub octave) and residual k
    // (sine phase, signed amplitude) as v; drive k as d (odd k sine, even k cosine). Largest l in [0,1] keeping the
    // [20,120) Hz power share >= eta. l = -1 (base already violates) -> no added drive.
    driveLambda = 1.0;
    if (kDrive >= 2 && e.in.shareCapDb < 0.0 && gen == Generator::resonant)
    {
        ShareBin bins[kBasisHarmMax + 2]; int nb = 0;
        const double eta = std::pow (10.0, e.in.shareCapDb / 10.0);
        bins[nb++] = { 1.0, 0.0, 0.0, 0.0, fNow >= 20.0 && fNow < 120.0 };
        if (subLevel > 0.0) bins[nb++] = { subLevel, 0.0, 0.0, 0.0, 0.5 * fNow >= 20.0 && 0.5 * fNow < 120.0 };
        for (int k = 2; k <= std::max (kResid, kDrive); ++k)
        {
            const double fkHz = k * fNow;
            // v: residual sin(k th) coefficient -> phasor (re: sin part). d: odd k sin, even k cos.
            const double vr = rEnd[(size_t) k], dr = (k & 1) ? dEnd[(size_t) k] : 0.0, di = (k & 1) ? 0.0 : dEnd[(size_t) k];
            bins[nb++] = { vr, 0.0, dr, di, fkHz >= 20.0 && fkHz < 120.0 };
        }
        const double l = feasibleGain (bins, nb, eta);
        driveLambda = std::max (0.0, l);
        for (int k = 2; k <= kDrive; ++k) dEnd[(size_t) k] *= driveLambda;
    }
    const int kTop = cand48 || e.in.lockPolicy != 0 ? kBasisHarmMax : kBasisHarm;
    for (int k = 2; k <= kTop; ++k)
    {
        if (snap) { rc[(size_t) k] = rEnd[(size_t) k]; dc[(size_t) k] = dEnd[(size_t) k]; }
        rcInc[(size_t) k] = (rEnd[(size_t) k] - rc[(size_t) k]) / N;
        dcInc[(size_t) k] = (dEnd[(size_t) k] - dc[(size_t) k]) / N;
    }
    kBasis = std::max (kResid, kDrive);
    // a coefficient ramping to zero keeps its basis for this block
    for (int k = kBasis + 1; k <= kTop; ++k) if (rc[(size_t) k] != 0.0 || dc[(size_t) k] != 0.0) kBasis = k;

    // ---- tables: spectral-flow position (SUSTAIN) or attack-frame timeline (DIGITAL)
    if (gen != Generator::resonant)   // the mip choice uses this patch's detune
        detuneRatio = std::exp2 (std::clamp (e.detuneCents, 0.0, 50.0) / 1200.0);
    mip = chooseMip (fMax * std::max (1.0, detuneRatio), fs);
    auto posAt = [&] (double tt)
    {
        if (gen == Generator::sustained)
            return 2.0 * smoothstep (std::clamp (shapeEff + e.shapeEnv * std::exp (-tt / std::max (e.toneS, 1.0e-4)), 0.0, 1.0));
        const double sc = std::max (e.toneS, 0.005) / 0.040;
        const double ms = tt * 1000.0 / sc;
        const double x = ms < 8 ? ms / 8 : ms < 40 ? 1 + (ms - 8) / 32 : ms < 120 ? 2 + (ms - 40) / 80 : 3.0;
        return std::min (x, 3.0 - shapeEff);
    };
    if (gen != Generator::resonant)
    {
        // 0.5.2 (E1): an in-place re-strike (free phase) restarts the position timeline at its attack frame. The table
        // used to switch to that frame in one sample on a continuing phase (26 dB event score, Bite Saw). The offset
        // from the previous position decays over 3 ms; a fresh voice has none.
        if (t == 0.0 && lastPos >= 0.0 && ! snap) posGlide = lastPos - posAt (0.0);
        const double gT = 0.003;
        const double p0 = posAt (t) + posGlide * std::exp (-t / gT), p1 = posAt (t + dtBlock) + posGlide * std::exp (-(t + dtBlock) / gT);
        lastPos = p1;
        if (t > 10.0 * gT) posGlide = 0.0;
        frameA = std::clamp ((int) std::floor (0.5 * (p0 + p1)), 0, frames - 2);
        const double w0 = std::clamp (p0 - frameA, 0.0, 1.0), w1 = std::clamp (p1 - frameA, 0.0, 1.0);
        wFrame = w0; wFrameInc = (w1 - w0) / N;
        layerLevel = std::clamp (e.layer, 0.0, 1.0);
        detuneRatio = std::exp2 (std::clamp (e.detuneCents, 0.0, 50.0) / 1200.0);
    }
    else layerLevel = 0.0;
    subLevel = std::clamp (e.sub, 0.0, 1.0);

    // ---- 0.5.0 expanded lock (candidate): k = 2, 3 with c(k f) from 1 at 90 Hz to 0 at 150 Hz move to the bypass.
    // 808: weight on the analytic residual. SUSTAIN: the table's own k-th coefficient (frame crossfade x mip taper).
    kLock = 0;
    if (e.in.lockPolicy == 1 && e.subLock && e.filter != SynthFilter::off && gen != Generator::digital)
    {
        // 0.5.2 (E1): the route weight moves toward lockWeight(k f) with a 6 ms time constant instead of jumping. An
        // in-place pitch change (free phase, legato, octave jump) used to move H2/H3 between the unfiltered low path and
        // the ladder path in one control block: a step of the harmonic's filtered/unfiltered difference (41.8 dB event
        // score on Reese Sub, `xevents --bisect`). The first block after a strike snaps (a fresh voice has no history).
        const double aLock = lockSnap ? 0.0 : std::exp (-dtBlock / 0.006);
        for (int k = 2; k <= 3; ++k)
        {
            const double cT = lockWeight (k * fNow);
            lockC[k] = cT + aLock * (lockC[k] - cT);
            if (cT <= 0.0 && lockC[k] < 1.0e-4) lockC[k] = 0.0;   // settled out of the lock (residual step < -80 dB re the harmonic)
            const double c = lockC[k];
            if (c <= 0.0) { lock808[k] = 0; lkS[(size_t) k] = lkC[(size_t) k] = lkSInc[(size_t) k] = lkCInc[(size_t) k] = 0; continue; }
            kLock = k;
            lock808[k] = gen == Generator::resonant ? c : 0.0;
            if (gen == Generator::sustained && mip.hi >= 0)
            {
                const auto& bank = WaveBank::get();
                const int base = bank.firstFrame[(size_t) std::clamp (family, 0, (int) Family::count - 1)];
                auto lt = [&] (int j) { return j < 0 ? 0.0 : (k <= WaveBank::levelHarmonics (j) ? WaveBank::levelTaper (k, WaveBank::levelHarmonics (j)) : 0.0); };
                const double m = (1.0 - mip.wHi) * lt (mip.lo) + mip.wHi * lt (mip.hi);
                auto coef = [&] (int fr, double& S, double& C)
                { const double a = bank.lowA[(size_t) (base + fr) * 4 + (size_t) k], ph = bank.lowPh[(size_t) (base + fr) * 4 + (size_t) k]; S = a * std::cos (ph); C = a * std::sin (ph); };
                double Sa, Ca, Sb, Cb; coef (frameA, Sa, Ca); coef (frameA + 1, Sb, Cb);
                const double w0 = wFrame, w1 = wFrame + wFrameInc * N;
                // 0.5.2: the protected coefficients follow their target (mip taper x frame x route weight) through the same
                // 6 ms smoother, continuing from where the previous block's ramp ended: a mip-level change at a pitch jump
                // no longer steps the unfiltered path. A fresh strike starts on the target.
                const double tS = c * m * (Sa + w1 * (Sb - Sa)), tC = c * m * (Ca + w1 * (Cb - Ca));
                if (lockSnap) { lkS[(size_t) k] = c * m * (Sa + w0 * (Sb - Sa)); lkC[(size_t) k] = c * m * (Ca + w0 * (Cb - Ca)); }
                const double eS = lockSnap ? tS : tS + aLock * (lkS[(size_t) k] - tS), eC = lockSnap ? tC : tC + aLock * (lkC[(size_t) k] - tC);
                lkSInc[(size_t) k] = (eS - lkS[(size_t) k]) / N; lkCInc[(size_t) k] = (eC - lkC[(size_t) k]) / N;
            }
            else { lkS[(size_t) k] = lkC[(size_t) k] = lkSInc[(size_t) k] = lkCInc[(size_t) k] = 0; }
        }
        lockSnap = false;
    }

    // ---- filters
    if (e.filter != SynthFilter::off)
    {
        const double fenv = std::exp (-tMid / std::max (e.fdecayS, 0.001));
        const double vb = 2.0 * strikeVel - 1.0;   // raw strike velocity, bipolar
        const double fenvAmt = e.fenvSemis * std::max (0.0, 1.0 + e.velFenv * vb);
        const double cs = e.cutoffSemis + fenvAmt * fenv + e.keyTrack * (pitch - 36.0)
                        + e.velCutSemis * vb + lfoVal * e.mod.lfoCutSemis + e.mod.pressCutSemis * pressSm;
        const double fc = std::clamp (440.0 * std::exp2 (cs / 12.0), 20.0, 0.45 * fs);
        const float gT = (float) std::tan (kPi * fc / fs);
        if (snap) fg = gT;
        fgInc = (gT - fg) / N;
        fk = (float) (2.0 - 1.92 * std::clamp (e.reso, 0.0, 1.0));
        ladK = 3.9 * std::clamp (e.reso, 0.0, 1.0);
        if (e.in.ladderComp == (int) LadderComp::hpFeedback || e.in.ladderComp == (int) LadderComp::parallelRestore)
        {   // B: loop HP corner at ratio x f0 (default 0.75); C: restoration corner at ratio x f0 (default 2), < 0.45 fs
            const bool hpB = e.in.ladderComp == (int) LadderComp::hpFeedback;
            const double ratio = e.in.ladderAuxRatio > 0.0 ? e.in.ladderAuxRatio : (hpB ? 0.75 : 2.0);
            ladAuxG = std::tan (kPi * std::clamp (ratio * fNow, 1.0, 0.45 * fs) / fs);
        }
    }
    if (gen == Generator::digital && e.color > 0.0)
    {
        const double fref = 16000.0 * std::pow (1500.0 / 16000.0, std::clamp (e.color, 0.0, 1.0));
        const double fcCol = std::clamp (fref * std::sqrt (fNow / 110.0), 200.0, 0.45 * fs);   // fc = fref (f / fref_note)^0.5
        colorG = (float) std::tan (kPi * fcCol / fs);
    }
    const double levT = e.level * kGain;
    if (snap) lev = levT;
    levInc = (levT - lev) / N;
    snap = false;
    ctrlLeft = N;
}

void SynthVoice::render (float* out, int n, const Patch& p, const SynthEffective& e, float bendSemis) noexcept
{
    bend = bendSemis;
    const auto& bank = WaveBank::get();
    const int base = bank.firstFrame[(size_t) std::clamp (family, 0, (int) Family::count - 1)];
    // 0.5.2 (E10): performance layers, smoothed per sample (20 ms); a fresh voice starts at the current values
    const double kSm = 1.0 - std::exp (-1.0 / (0.020 * fs));
    if (layersSnap) { wSm = e.weight; bSm = e.bite; mSm = e.motion; layersSnap = false; }
    int i = 0;
    while (i < n && isActive())
    {
        if (ctrlLeft == 0) control (p, e);
        // 0.5.2 (E10) WEIGHT: a key-tracked body boost (peaking, 1.6 octaves at 2.5 f0, up to +7 dB) on the residual, so the
        // H2/H3 a patch already has grow in their own phase; sparse sources (808 body, sine) get phase-locked H2/H3 added
        weightAdd = gen == Generator::resonant || family == (int) Family::sine;
        if (wSm > 1.0e-5 && fPrev > 0.0) { weightEqGain = 7.0 * wSm; weightEq.set (2.5 * fPrev, weightEqGain, 1.6, fs); }
        int len = std::min (n - i, ctrlLeft);
        if (stealFade > 0) len = std::min (len, stealFade);
        const bool tables = gen != Generator::resonant && mip.hi >= 0;
        const float* tA[2] = { nullptr, nullptr }; const float* tB[2] = { nullptr, nullptr };
        if (tables)
        {
            tA[1] = bank.table (base + frameA, mip.hi); tB[1] = bank.table (base + frameA + 1, mip.hi);
            if (mip.lo >= 0) { tA[0] = bank.table (base + frameA, mip.lo); tB[0] = bank.table (base + frameA + 1, mip.lo); }
        }
        const float wHi = mip.wHi;
        for (int s = 0; s < len; ++s)
        {
            // pitch and phase (5.2): y[n] uses phase[n]; phase[n+1] = phase[n] + (f[n] + f[n+1]) / (2 fs)
            if (fPrev <= 0.0) fPrev = 440.0 * std::exp2 ((semis - 69.0) / 12.0 + traj.cents() / 1200.0);   // f[0] at the strike
            const double th = kTwoPi * phase, thSub = kTwoPi * phaseSub;
            semis += semisInc;
            traj.advance();
            if (levelBend > 0.0) lbCents = std::max (0.0, levelBend * (lastResA * lastResA - sustainLevel * sustainLevel));   // clamped >= 0 on release
            const double fNext = 440.0 * std::exp2 ((semis - 69.0) / 12.0 + (traj.cents() + lbCents) / 1200.0);
            const double fAvg = 0.5 * (fPrev + fNext);
            fPrev = fNext;
            const double phaseNow = phase;
            phase += fAvg / fs; phase -= std::floor (phase);
            phaseSub += 0.5 * fAvg / fs; phaseSub -= std::floor (phaseSub);
            const double s1 = std::sin (th), c1 = std::cos (th);
            wSm += kSm * (e.weight - wSm); bSm += kSm * (e.bite - bSm); mSm += kSm * (e.motion - mSm);
            // 0.5.2 (E10) MOTION: tape wow + flutter on every partial above H1. The residual runs on theta + delta, delta the
            // integral of the frequency deviation f (2^{c/1200} - 1); H1 (and the sub octave) stay on theta, so the centre
            // is steady. With MOTION at 0 delta relaxes back to 0 over ~0.5 s (a few millicents).
            double s1R = s1, c1R = c1;
            if (mSm > 1.0e-4)
            {
                const double tt = tapeT;
                const double wow = std::sin (kTwoPi * 0.45 * tt + 0.3) * (0.85 + 0.15 * std::sin (kTwoPi * 0.13 * tt + 1.7));
                const double cents = mSm * (8.0 * wow + 1.5 * std::sin (kTwoPi * 4.2 * tt + 1.1));
                tapeDelta += kTwoPi * fAvg * (std::exp2 (cents / 1200.0) - 1.0) / fs;
            }
            else if (tapeDelta != 0.0) { tapeDelta *= 1.0 - 2.0 / fs; if (std::abs (tapeDelta) < 1.0e-9) tapeDelta = 0.0; }
            tapeT += 1.0 / fs;
            if (tapeDelta != 0.0) { s1R = std::sin (th + tapeDelta); c1R = std::cos (th + tapeDelta); }
            const double tapeCycles = tapeDelta / kTwoPi;

            // harmonic basis by complex recurrence z_k = z_{k-1} z_1 (double; error ~ k ulp)
            double resid = 0.0, drv = 0.0;
            if (kBasis >= 2)
            {
                double zr = c1R, zi = s1R;
                for (int k = 2; k <= kBasis; ++k)
                {
                    const double nr = zr * c1R - zi * s1R, ni = zr * s1R + zi * c1R;
                    zr = nr; zi = ni;
                    resid += rc[(size_t) k] * zi;
                    drv += dc[(size_t) k] * ((k & 1) ? zi : zr);
                    rc[(size_t) k] += rcInc[(size_t) k]; dc[(size_t) k] += dcInc[(size_t) k];
                }
            }
            // residual tables (frame crossfade x mip crossfade)
            double table = 0.0, layerOut = 0.0;
            if (tables)
            {
                auto readAt = [&] (double ph)
                {
                    const float a1 = WaveBank::read (tA[1], ph), b1 = WaveBank::read (tB[1], ph);
                    float hi = a1 + (float) wFrame * (b1 - a1);
                    if (tA[0] != nullptr && wHi < 1.0f)
                    {
                        const float a0 = WaveBank::read (tA[0], ph), b0 = WaveBank::read (tB[0], ph);
                        const float lo = a0 + (float) wFrame * (b0 - a0);
                        return (double) (lo + wHi * (hi - lo));
                    }
                    return (double) (wHi * hi);
                };
                auto wrap1 = [] (double x) { return x - std::floor (x); };
                table = readAt (tapeCycles != 0.0 ? wrap1 (phaseNow + tapeCycles) : phaseNow);
                if (layerLevel > 0.0)
                {
                    layerOut = layerLevel * readAt (tapeCycles != 0.0 ? wrap1 (phase2 + tapeCycles) : phase2);
                    phase2 += fAvg * detuneRatio / fs; phase2 -= std::floor (phase2);
                }
                wFrame += wFrameInc;
                if (gen == Generator::digital && e.color > 0.0)
                {
                    float lp, bp, hp; colorSvf.tick ((float) table, colorG, 1.4142f, lp, bp, hp); table = lp;
                }
                if (formantOn > 0.0) { const double tl = fm2.tick (fm1.tick (table + layerOut)); table = tl; layerOut = 0.0; }   // fixed-Hz formants on the residual only
            }
            const double A = envelope();
            envNow = A;
            const bool post = e.in.drivePlace == 1;
            double protect = 0.0;
            if (kLock >= 2)
            {   // expanded lock: protected low harmonics, synchronous with the oscillator (with MOTION, with the residual)
                const double s2 = 2.0 * s1R * c1R, c2 = c1R * c1R - s1R * s1R, s3 = s2 * c1R + c2 * s1R, c3 = c2 * c1R - s2 * s1R;
                protect = lock808[2] * rc[2] * s2 + lkS[2] * s2 + lkC[2] * c2;
                if (kLock >= 3) protect += lock808[3] * rc[3] * s3 + lkS[3] * s3 + lkC[3] * c3;
                for (int k = 2; k <= 3; ++k) { lkS[(size_t) k] += lkSInc[(size_t) k]; lkC[(size_t) k] += lkCInc[(size_t) k]; }
            }
            // 0.5.2 (E10) WEIGHT > 0: phase-locked H2 (0.15) and H3 (0.08) of H1 and up to +1.5 dB on H1, on the low path;
            // WEIGHT < 0 thins the residual. MOTION adds a restrained moving H2/H3 so a pure sub still carries the wobble.
            // BITE scales the residual only (H1 never), with a short attack accent.
            double layers = 0.0, h1Gain = 1.0, residGain = 1.0;
            if (wSm > 1.0e-5 || mSm > 1.0e-4)
            {
                const double w = std::max (wSm, 0.0);
                const double s2 = 2.0 * s1 * c1, s3 = s2 * c1 + (c1 * c1 - s1 * s1) * s1;
                const double s2R = 2.0 * s1R * c1R, s3R = s2R * c1R + (c1R * c1R - s1R * s1R) * s1R;
                layers = (weightAdd ? w * (0.15 * s2 + 0.08 * s3) : 0.0) + mSm * (0.05 * s2R + 0.025 * s3R);
                h1Gain = 1.0 + 0.19 * w;
            }
            if (wSm < -1.0e-5) residGain = 1.0 + 0.5 * wSm;
            // BITE travel: +9 dB on a sparse residual (808 body, sine), +5 dB on a rich one (its residual already dominates)
            if (bSm > 1.0e-5) residGain *= std::exp (0.11512925 * (weightAdd ? 7.0 : 5.0) * bSm) * (1.0 + (weightAdd ? 0.3 : 0.0) * bSm * std::exp (-(t + s / fs) / 0.015));
            else if (bSm < -1.0e-5) residGain *= std::exp (0.11512925 * 4.0 * bSm);
            // headroom: the layers re-balance rather than only add level (up to -2 dB at WEIGHT 1, -2.5 dB at BITE 1, whole voice)
            const double makeup = (wSm > 1.0e-5 || bSm > 1.0e-5) ? std::exp (-0.11512925 * (2.0 * std::max (wSm, 0.0) + 2.5 * std::max (bSm, 0.0))) : 1.0;
            const double low = kLock >= 2 ? A * (h1Gain * s1 + subLevel * std::sin (thSub) + protect + layers)
                                          : A * (h1Gain * s1 + subLevel * std::sin (thSub) + layers);
            double high = residGain * (kLock >= 2 ? A * (resid + table + layerOut + (post ? 0.0 : drv) - protect)
                                                  : A * (resid + table + layerOut + (post ? 0.0 : drv)));
            if (wSm > 1.0e-5) high = weightEq.tick (high); else if (weightEqGain != 0.0) { weightEq.reset(); weightEqGain = 0.0; }
            // 0.5.1 Saturate: true saturation of the residual (fundamental + sub stay outside) at 2x with exact first-order ADAA;
            // the clean low part is delayed by the same 16 samples, so dry and wet stay aligned
            double lowIn = low, highIn = high;
            if (satOn)
            {
                float u0, u1;
                up.process ((float) high, u0, u1);
                const float d0 = sat2x.process (u0, (float) satG, true), d1 = sat2x.process (u1, (float) satG, true);
                highIn = satMk * (double) down.process (d0, d1);
                lowIn = (double) lowDelay.process ((float) low);
            }
            double y;
            if (e.filter == SynthFilter::off) y = lowIn + highIn;
            else
            {
                fg += fgInc;
                const double x = e.subLock ? highIn : lowIn + highIn;
                double fy;
                if (e.filter == SynthFilter::ladder)
                    fy = e.in.ladderComp == 0 ? ladder.tick (x, fg, ladK) * std::sqrt (1.0 + ladK)
                                              : ladCand.tick ((LadderComp) e.in.ladderComp, x, fg, ladK, ladAuxG);
                else { float lp, bp, hp; svf.tick ((float) x, fg, fk, lp, bp, hp); fy = e.filter == SynthFilter::bp ? (double) (fk * bp) : (double) lp; }
                y = e.subLock ? lowIn + fy : fy;
            }
            double extra = post ? A * residGain * drv : 0.0;   // post: oscillator-synchronous drive bank injected after the filter (not waveshaping)
            if (transLeft > 0)
            {   // 0.5.1 transient: 2-8 ms raised-cosine onset/fade, seeded band-passed noise + phase-zero descending sinusoid
                const int k = transLen - transLeft; const double L = transLen, q = 0.25 * L;
                const double on = k < q ? 0.5 - 0.5 * std::cos (kPi * k / q) : 1.0;
                const double off = k > L - q ? 0.5 + 0.5 * std::cos (kPi * (k - (L - q)) / q) : 1.0;
                float lp, bp, hp; transBp.tick (transRng.next(), transG, 0.7f, lp, bp, hp);
                const double f = transTone * (2.0 - (double) k / L);
                transPh += f / fs;
                extra += transGain * on * off * std::exp (-k / (0.5 * L)) * (0.6 * bp + 0.4 * std::sin (kTwoPi * transPh));
                --transLeft;
            }
            if (clickEnv > 1.0e-6)
            {
                double c;
                if (clickNoise) { float lp, bp, hp; clickBp.tick (clickRng.next(), (float) std::tan (kPi * std::min (2500.0, 0.45 * fs) / fs), 0.9f, lp, bp, hp); c = bp; }
                else { const double r = clickRe * clickCr - clickIm * clickCi, im = clickRe * clickCi + clickIm * clickCr; clickRe = r; clickIm = im; c = clickRe; }
                const double on = clickOn < 1.0 ? 0.5 - 0.5 * std::cos (kPi * clickOn) : 1.0;
                clickOn += clickOnInc;
                extra += clickGain * clickEnv * on * c * (clickNoise ? 2.0 : 1.0);
                clickEnv *= clickDecay;
            }
            y += satOn ? (double) extraDelay.process ((float) extra) : extra;
            lev += levInc;
            float o = (float) (y * velAmp * lev * makeup);
            if (stealFade > 0)
            {
                {   // raised-cosine 4 ms choke (no slope step at either end)
                    const int k = stealLen - stealFade + s + 1;
                    stealGain = (float) (0.5 + 0.5 * std::cos (kPi * std::min (1.0, (double) k / stealLen)));
                }
                o *= stealGain;
            }
            out[i + s] += o;
        }
        t += len / fs;
        ctrlLeft -= len;
        i += len;
        // deterministic retirement: once the gate is open and the envelope is below -100 dB the voice ends
        // (evaluated on the strike-relative control grid only, so the end sample is the same for every host block size)
        if (ctrlLeft == 0 && stealFade == 0 && clickEnv < 1.0e-6 && transLeft == 0 && envNow < kRetire && (! gated || (sustainLevel <= 0.0 && t > 0.01)))
        {
            if (satOn && satDrain < 64) satDrain += len;   // drain the 2x stage and delays (16 host samples + margin)
            else { hardReset(); break; }
        }
        if (stealFade > 0 && (stealFade -= len) == 0)
        {
            const int pn = pendingNote; const float pv = pendingVel; const bool chk = chokeOnly;
            hardReset();
            if (pn >= 0 && ! chk) strike (pn, pv, p, e);
        }
    }
}
} // namespace xe
