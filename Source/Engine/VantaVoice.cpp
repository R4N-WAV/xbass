#include "VantaVoice.h"

namespace xe
{
using namespace vanta;

namespace
{
inline double onePole (double seconds, double fs, int n) noexcept { return std::exp (-(double) n / (std::max (1.0e-5, seconds) * fs)); }

// Note-range calibration (spec 12): a smooth, gentle gain over pitch measured with `xrender --calibrate`.
// It compensates the loudness proxy, it does not equalise spectra or force equal RMS.
inline double noteCalibration (double note) noexcept
{
    const double x = std::clamp ((note - 40.0) / 24.0, -1.0, 1.5);   // E2 = 0
    return std::pow (10.0, (kCalibSlopeDb * x) / 20.0);
}
} // namespace

void VantaVoice::prepare (double sampleRate, uint32_t s) noexcept
{
    fs = sampleRate > 0.0 && std::isfinite (sampleRate) ? sampleRate : 48000.0;
    seed = s;
    strikeCount = 0;   // 0.4.0 fix: the strike-seeded contact noise restarts at prepare(), so every bounce after prepareToPlay is identical
    hardReset();
}

void VantaVoice::hardReset() noexcept
{
    for (auto& md : modes) { std::fill (std::begin (md.re), std::end (md.re), 0.0f); std::fill (std::begin (md.im), std::end (md.im), 0.0f); }
    for (auto& l : layers) { l.active = false; l.h = 0.0; l.noiseEnv = 0.0f; l.noiseBp.reset(); }
    relNoiseEnv = 0.0f; relNoiseBp.reset();
    drive.reset();
    gated = false; stealFade = 0; stealGain = 1.0f; ctrlLeft = 0; snap = true; tailLeft = 0; tablesValid = false;
    tensionDelta = 0.0; muteSigma = muteTarget = 0.0; pendingNote = -1;
}

void VantaVoice::smoothParams (const VantaEffective& e, bool now) noexcept
{
    const double c = now ? 0.0 : onePole (0.020, fs, kControlBlock);
    // converged values snap to their target, so an unchanged parameter really is unchanged (tables are then reused)
    auto sm = [c] (double& s, double t) { s = t + c * (s - t); if (std::abs (s - t) <= 1.0e-9 * std::max (1.0, std::abs (t))) s = t; };
    sm (sT60Low, e.t60Low);
    sm (sDamp, e.damping);
    sm (sPickup, e.pickup);
    sm (sWidth, e.pickupWidth);
    sm (sToneLog, std::log2 (e.pickupToneHz));
    sm (sDriveDb, e.driveDb + velDriveDb);
    sm (sLevel, e.level * noteCalibration (pitch));
}

void VantaVoice::updateTables (const Patch& p, const VantaEffective& e) noexcept
{
    const double newF0 = noteToHz (std::clamp (pitch + bendSm + p.tuningSemis, 0.0, 127.0)) * (1.0 + tensionDelta);
    // Recompute only when something the tables depend on moved (spec 13.5: update only the state that must change).
    // Pitch counts as unchanged below 1e-7 relative (0.0002 cent): far under audibility and under the float
    // resolution of the rotation coefficients, so skipping it cannot be heard or measured in the output.
    const TableKey key { newF0, sT60Low, sDamp, muteSigma, e.inharmonicity, e.settle, sPickup, sWidth, sToneLog, (int) p.internal.sensing, p.internal.settle };
    if (tablesValid && std::abs (newF0 / tableKey.f0 - 1.0) < 1.0e-7 && key.sameExceptPitch (tableKey))
    {
        for (int j = 0; j < kLayers; ++j)
            if (layers[(size_t) j].active && layers[(size_t) j].h > 0.0) layerCoefficients (j);   // settle still moving
        return;
    }
    tableKey = key; tablesValid = true;
    f0 = newF0;
    const LossModel lm = lossModel (sT60Low, t60At1kFromDamping (sT60Low, sDamp));
    const double B = std::clamp (e.inharmonicity, 0.0, kMaxInharm);
    const double settleAmt = p.internal.settle ? std::clamp (e.settle, 0.0, 1.0) * kSettleMax : 0.0;
    for (int k = 0; k < m; ++k)
    {
        const double f = modeFrequency (f0, k + 1, B);
        const double w = std::min (kTwoPi * f / fs, 0.98 * kPi);   // modes above 0.45 fs are muted by C_k anyway
        freq[(size_t) k] = f;
        omega[(size_t) k] = kTwoPi * f;
        sigma[(size_t) k] = lossRate (lm, f) + muteSigma;
        const double s = std::sin (0.5 * w);
        gam[(size_t) k] = 2.0 * s * s;
        sinw[(size_t) k] = std::sin (w);
        const double d = decayFromRate (sigma[(size_t) k] / fs);
        bar[k] = (float) (-(d + gam[(size_t) k]) + d * gam[(size_t) k]);
        bai[k] = (float) ((1.0 - d) * sinw[(size_t) k]);
        // settle: extra early loss rising with frequency (integrated over tau: settle * 12/s * tau * f/1kHz nepers),
        // e.g. settle 1, tau 60 ms -> -6 dB at 1 kHz, -25 dB at 4 kHz by the time the strike has settled
        settleSigma[(size_t) k] = std::min (kSettleCap, settleAmt * (f / 1000.0));
    }
    for (int j = 0; j < kLayers; ++j)
        if (layers[(size_t) j].active) layerCoefficients (j);

    PickupShape pu;
    pu.position = sPickup; pu.width = sWidth; pu.toneHz = std::exp2 (sToneLog); pu.sensing = p.internal.sensing;
    cplx c[kMaxModes];
    sensingWeights (pu, m, freq.data(), sigma.data(), f0, fs, c);
    for (int k = 0; k < m; ++k) { cr[k] = (float) c[k].real(); ci[k] = (float) c[k].imag(); }
}

void VantaVoice::layerCoefficients (int j) noexcept
{
    auto& L = modes[(size_t) j];
    const double h = layers[(size_t) j].h;
    if (h < 1.0e-6)
    {
        std::copy (bar, bar + m, L.ar);
        std::copy (bai, bai + m, L.ai);
        return;
    }
    for (int k = 0; k < m; ++k)
    {
        const double d = decayFromRate ((sigma[(size_t) k] + settleSigma[(size_t) k] * h) / fs);
        L.ar[k] = (float) (-(d + gam[(size_t) k]) + d * gam[(size_t) k]);
        L.ai[k] = (float) ((1.0 - d) * sinw[(size_t) k]);
    }
}

double VantaVoice::tensionEnergy() const noexcept
{
    // sum_k k^2 |q_k|^2 with q_k = sum_j z_jk: proportional to the string's extra length (spec 8.2). The modal
    // magnitude is used (not Re^2) so the estimate carries no 2 f ripple.
    double e = 0.0;
    for (int k = 0; k < m; ++k)
    {
        float re = 0.0f, im = 0.0f;
        for (int j = 0; j < kLayers; ++j)
            if (layers[(size_t) j].active) { re += modes[(size_t) j].re[k]; im += modes[(size_t) j].im[k]; }
        e += (double) (k + 1) * (k + 1) * ((double) re * re + (double) im * im);
    }
    return e;
}

void VantaVoice::control (const Patch& p, const VantaEffective& e) noexcept
{
    constexpr int N = kControlBlock;

    // ---- pitch: glide (semitones), bend (smoothed: MIDI bend arrives in steps), tension (smoothed energy)
    if (glideT < 1.0) { glideT = std::min (1.0, glideT + glideInc * N); pitch = glideFrom + (glideTarget - glideFrom) * glideT; }
    const double cb = snap ? 0.0 : onePole (0.004, fs, N);
    bendSm = bend + cb * (bendSm - bend);
    const double target = p.internal.tension ? std::clamp (e.tension, 0.0, 1.0) * kTensionMax * std::min (tensionEnergy(), 2.0) : 0.0;
    tensionDelta = target + (snap ? 0.0 : onePole (0.004, fs, N)) * (tensionDelta - target);

    // ---- parameters, mute
    smoothParams (e, snap);
    muteSigma = muteTarget + onePole (0.003, fs, N) * (muteSigma - muteTarget);
    if (std::abs (muteSigma - muteTarget) <= 1.0e-9 * std::max (1.0, muteTarget)) muteSigma = muteTarget;
    if (muteTarget == 0.0 && muteSigma < 1.0e-6) muteSigma = 0.0;

    // ---- settle states advance; the coefficients of this block use the mid-block value
    for (auto& l : layers)
        if (l.active) l.h = l.h < 1.0e-9 ? 0.0 : l.h * onePole (std::max (0.005, e.settleS), fs, N / 2);
    updateTables (p, e);
    for (auto& l : layers)
        if (l.active) l.h = l.h < 1.0e-9 ? 0.0 : l.h * onePole (std::max (0.005, e.settleS), fs, N / 2);

    // ---- layer lifetime: silent layers end; tiny modes are flushed (no subnormals)
    for (int j = 0; j < kLayers; ++j)
    {
        auto& l = layers[(size_t) j];
        if (! l.active) continue;
        flushTinyModes (modes[(size_t) j], l.live, kModeFloor);
        int top = l.live;
        while (top > 0 && modes[(size_t) j].re[top - 1] == 0.0f && modes[(size_t) j].im[top - 1] == 0.0f) --top;
        l.live = std::min (m, ((top + kLanes - 1) / kLanes) * kLanes);   // decayed upper modes cost nothing
        if (l.t > l.contactS && l.noiseEnv < 1.0e-6f && layerEnergy (modes[(size_t) j], l.live) < kLayerSilence)
        {
            l.active = false;
            std::fill (std::begin (modes[(size_t) j].re), std::end (modes[(size_t) j].re), 0.0f);
            std::fill (std::begin (modes[(size_t) j].im), std::end (modes[(size_t) j].im), 0.0f);
        }
    }

    // ---- per-sample interpolation targets
    const float gT = (float) std::pow (10.0, sDriveDb / 20.0);
    const float mkT = (float) driveMakeup (gT);
    const float lT = (float) sLevel;
    if (snap) { g = gT; mk = mkT; lev = lT; }
    gInc = (gT - g) / N; mkInc = (mkT - mk) / N; levInc = (lT - lev) / N;
    snap = false;
    ctrlLeft = N;
}

int VantaVoice::freeLayerForStrike() noexcept
{
    for (int j = 0; j < kLayers; ++j)
        if (! layers[(size_t) j].active) return j;
    // All layers busy (spec 6.3 retirement policy): merge the two most settled layers. Layers whose settle state has
    // reached 0 obey identical linear dynamics, so adding one's state into the other is exact. If they have not fully
    // settled the merged energy joins the layer with the LARGER remaining settle loss: it can only get slightly
    // darker, never brighter (no re-brightening), and the sum of states is continuous (no click).
    int a = -1, b = -1; double best = 1.0e300;
    for (int x = 0; x < kLayers; ++x)
        for (int y = x + 1; y < kLayers; ++y)
        {
            const double cost = std::max (layers[(size_t) x].h, layers[(size_t) y].h);
            if (cost < best) { best = cost; a = x; b = y; }
        }
    const int host = layers[(size_t) a].h >= layers[(size_t) b].h ? a : b;
    const int freed = host == a ? b : a;
    auto& H = modes[(size_t) host]; auto& F = modes[(size_t) freed];
    auto& lh = layers[(size_t) host]; auto& lf = layers[(size_t) freed];
    const float s = lf.cal / std::max (lh.cal, 1.0e-20f);   // output-exact: the host's calibration gain applies after the merge
    for (int k = 0; k < kMaxModes; ++k) { H.re[k] += s * F.re[k]; H.im[k] += s * F.im[k]; F.re[k] = 0.0f; F.im[k] = 0.0f; }
    lh.live = std::max (lh.live, lf.live);
    lh.t = std::max (lh.t, lf.t);   // attack ramps are complete for any layer older than one contact time
    lf.active = false; lf.noiseEnv = 0.0f;
    return freed;
}

void VantaVoice::strike (int note, float velocity, const Patch& p, const VantaEffective& e, double fromPitch, float glideMs) noexcept
{
    const bool fresh = ! isActive();
    const double v = std::isfinite (velocity) ? std::clamp ((double) velocity, 0.0, 1.0) : 1.0;
    if (fresh)
    {
        hardReset();
        quality = std::clamp ((int) p.quality, 0, 2);
        drive.prepare (fs, p.internal.splitRho > 0.0 ? std::clamp (p.internal.splitRho * noteToHz (note + p.tuningSemis), 50.0, 400.0)
                                                     : p.internal.crossoverHz);
        drive.aa = p.internal.stringAA > 0 ? p.internal.stringAA : (p.model >= 1 ? 5 : 1);   // 0.5.1: 4x IIR halfband stages (v3/v4 states keep model 0: the 0.4.0 FIR pair)
    }
    // a new strike lifts the finger mute at once: a still-fading mute would also damp the new strike (-1.4 dB in 0.3.0)
    currentNote = note; gated = true; muteTarget = 0.0; muteSigma = 0.0;
    if (fromPitch >= 0.0 && glideMs > 0.0f)
    { pitch = glideFrom = fromPitch; glideTarget = note; glideT = 0.0; glideInc = 1.0 / (glideMs * 0.001 * fs); }
    else if (fresh || glideT >= 1.0)
    { pitch = glideFrom = glideTarget = note; glideT = 1.0; }
    velDriveDb = p.internal.drive ? velocityDriveDb (v, e.velTone) : 0.0;

    if (fresh)
    {
        // mode count: quality ceiling, and nothing at or above 0.45 fs at the strike pitch (padded to the lane width)
        const int qModes = quality == 0 ? kEcoModes : quality == 1 ? kNormalModes : kHighModes;
        const double fStrike = noteToHz (std::clamp (pitch + bendSm + p.tuningSemis, 0.0, 127.0));
        const double B = std::clamp (e.inharmonicity, 0.0, kMaxInharm);
        int fit = 0;
        while (fit < qModes && modeFrequency (fStrike, fit + 1, B) < kModeLimit * fs) ++fit;
        m = std::clamp (((std::max (fit, 1) + kLanes - 1) / kLanes) * kLanes, kLanes, kMaxModes);
        bendSm = bend;
        smoothParams (e, true);
        updateTables (p, e);
    }
    else
        updateTables (p, e);   // the mute was just lifted: losses and calibration must use the string's own loss

    // ---- excitation of a fresh layer (never touches the state of the other layers: spec 6.2)
    const int j = freeLayerForStrike();
    auto& L = layers[(size_t) j];
    auto& Z = modes[(size_t) j];
    StrikeShape sh;
    sh.pluck = e.pluck; sh.strike = e.strike;
    // 0.5.1 finger variation: alternating finger (sign by strike parity; the strike counter restarts in prepare(), never
    // per block): pluck position moves by sign 0.008 (0.3 + 0.7 v) string lengths, contact release time x (1 + sign 0.04).
    // Calibration below uses the varied shape, so loudness stays matched (repeat level < 2 dB); 0 = 0.4.0 exactly.
    double fingerSign = 0.0;
    if (e.finger > 0.0)
    {
        fingerSign = (strikeCount & 1u) ? 1.0 : -1.0;
        sh.pluck = std::clamp (e.pluck + e.finger * fingerSign * 0.008 * (0.3 + 0.7 * v), vanta::kPluckMin, vanta::kPluckMax);
    }
    sh.contact = contactWidth (e.contact, v, e.velTone);
    sh.contactRef = contactWidth (e.contact, 1.0, e.velTone);
    sh.releaseT = contactTimeSeconds (e.contact, v, e.velTone) * (1.0 + e.finger * fingerSign * 0.04);
    sh.releaseTRef = contactTimeSeconds (e.contact, 1.0, e.velTone) * (1.0 + e.finger * fingerSign * 0.04);
    int nEx = 0;
    while (nEx < m && freq[(size_t) nEx] < kModeLimit * fs) ++nEx;
    cplx z0[kMaxModes], zr[kMaxModes], c[kMaxModes];
    strikeStates (sh, nEx, sigma.data(), omega.data(), z0);
    StrikeShape ref = sh; ref.contact = sh.contactRef; ref.releaseT = sh.releaseTRef;
    strikeStates (ref, nEx, sigma.data(), omega.data(), zr);
    for (int k = 0; k < nEx; ++k) c[k] = cplx (cr[k], ci[k]);
    // Calibrate against the string's own loss only. A string still being muted by a previous note-off has a much higher
    // loss rate for a few ms; counting it made the calibration think the new strike was short and boosted it by up to
    // +11 dB (0.3.0 bug: repeated notes jumped in level and hit the drive harder).
    double stringSigma[kMaxModes];
    for (int k = 0; k < nEx; ++k) stringSigma[k] = std::max (1.0e-6, sigma[(size_t) k] - muteSigma);
    const double loud = earlyLoudness (zr, c, stringSigma, nEx);
    const double A = velocityAmplitude (v, e.dynamics);   // states stay in displacement units (tension reads them)
    for (int k = 0; k < kMaxModes; ++k)
    {
        Z.re[k] = k < nEx ? (float) (A * z0[k].real()) : 0.0f;
        Z.im[k] = k < nEx ? (float) (A * z0[k].imag()) : 0.0f;
    }
    L.active = true;
    L.live = m;
    L.h = p.internal.settle && e.settle > 0.0 ? 1.0 : 0.0;
    L.t = 0.0;
    L.cal = loud > 1.0e-30 ? (float) (kStrikeLoudness / std::sqrt (loud)) : 0.0f;
    L.contactS = sh.releaseT;
    // contact noise (spec 11): deterministic seeded burst, band-passed, velocity-scaled, decays within ms
    L.rng.s = seed ^ (0x9E3779B9u * (strikeCount + 1u));
    L.noiseBp.reset();
    L.noiseGain = p.internal.noise ? (float) (e.noiseGain * std::pow (v, 1.5)) : 0.0f;
    L.noiseEnv = L.noiseGain > 0.0f ? 1.0f : 0.0f;
    L.noiseCoef = (float) std::exp (-1.0 / ((0.0015 + 2.0 * L.contactS) * fs));
    L.noiseG = (float) std::tan (kPi * std::min (0.45 * fs, 1500.0 * std::pow (4.0, std::clamp (e.contact, 0.0, 1.0))) / fs);
    L.noiseK = 1.0f;
    layerCoefficients (j);
    relNoiseLevel = e.releaseNoiseGain * std::pow (v, 1.5);
    ++strikeCount;
    ctrlLeft = 0;   // the control grid restarts at the strike: identical result for any host block size
}

void VantaVoice::glideTo (int note, float glideMs) noexcept
{
    currentNote = note; gated = true; muteTarget = 0.0;
    if (glideMs <= 0.0f) { pitch = glideFrom = glideTarget = note; glideT = 1.0; return; }
    glideFrom = pitch; glideTarget = note; glideT = 0.0; glideInc = 1.0 / (glideMs * 0.001 * fs);
}

void VantaVoice::release (bool fretChange, double releaseS) noexcept
{
    gated = false;
    const double t = fretChange ? std::min (releaseS, 0.04) : releaseS;   // a fret change mutes within 40 ms
    muteTarget = kLn1000 / std::max (0.005, t);
    if (! fretChange && relNoiseLevel > 0.0 && anyLayer())
    {   // finger lifting off the string: faster mutes are shorter and louder
        const double dur = std::clamp (0.25 * t, 0.003, 0.040);
        relNoiseGain = (float) (relNoiseLevel * (0.5 + 0.5 * std::min (1.0, 0.05 / std::max (t, 0.005))));
        relNoiseEnv = 1.0f; relNoiseCoef = (float) std::exp (-1.0 / (dur * fs));
        relRng.s = seed ^ (0xC2B2AE35u * (strikeCount + 11u)); relNoiseBp.reset();
        relNoiseG = (float) std::tan (kPi * std::min (0.45 * fs, 1800.0) / fs);
    }
}

void VantaVoice::beginStealFade() noexcept
{
    stealLen = std::max (1, (int) (0.004 * fs));   // 4 ms linear fade, then the pending note starts
    stealFade = stealLen;
    stealGain = 1.0f;
}

void VantaVoice::render (float* out, int n, const Patch& p, const VantaEffective& e, float bendSemis) noexcept
{
    bend = bendSemis;
    const bool driveOn = p.internal.drive;
    int i = 0;
    while (i < n && isActive())
    {
        if (ctrlLeft == 0) control (p, e);
        int len = std::min (n - i, ctrlLeft);
        if (stealFade > 0) len = std::min (len, stealFade);
        else if (! anyLayer()) len = std::min (len, tailLeft);   // exactly kTail samples after the last layer, any block size

        float sum[kControlBlock] {}, tmp[kControlBlock];
        for (int j = 0; j < kLayers; ++j)
        {
            auto& L = layers[(size_t) j];
            if (! L.active) continue;
            if (L.live > 0) modalKernel (modes[(size_t) j], cr, ci, L.live, tmp, len);
            else std::fill (tmp, tmp + len, 0.0f);
            for (int s = 0; s < len; ++s)
            {
                const double t = L.t + (double) s / fs;
                const float ga = L.cal * (t < L.contactS ? (float) (0.5 - 0.5 * std::cos (kPi * t / L.contactS)) : 1.0f);
                float y = ga * tmp[s];
                if (L.noiseEnv > 1.0e-6f)
                {
                    float lp, bp, hp;
                    L.noiseBp.tick (L.rng.next(), L.noiseG, L.noiseK, lp, bp, hp);
                    y += bp * L.noiseEnv * L.noiseGain;
                    L.noiseEnv *= L.noiseCoef;
                }
                sum[s] += y;
            }
            L.t += (double) len / fs;
        }
        if (relNoiseEnv > 1.0e-6f)
            for (int s = 0; s < len; ++s)
            {
                float lp, bp, hp; relNoiseBp.tick (relRng.next(), relNoiseG, 1.2f, lp, bp, hp);
                sum[s] += bp * relNoiseEnv * relNoiseGain; relNoiseEnv *= relNoiseCoef;
            }
        for (int s = 0; s < len; ++s)
        {
            g += gInc; mk += mkInc; lev += levInc;
            const float x = sum[s] * lev;
            float y = driveOn ? drive.process (x, g, mk, quality) : (quality == 2 ? drive.lowDelay.process (x) : x);
            if (stealFade > 0) { stealGain = std::max (0.0f, stealGain - 1.0f / (float) stealLen); y *= stealGain; }
            out[i + s] += y;
        }
        ctrlLeft -= len;
        i += len;
        if (anyLayer() || stealFade > 0) tailLeft = kTail;
        else tailLeft = std::max (0, tailLeft - len);

        if (stealFade > 0 && (stealFade -= len) == 0)
        {
            const int pn = pendingNote; const float pv = pendingVel;
            hardReset();
            if (pn >= 0) strike (pn, pv, p, e);
        }
    }
}
} // namespace xe
