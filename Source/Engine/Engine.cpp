#include "Engine.h"
#include <type_traits>

namespace xe
{
namespace
{
inline float oscSample (Wave w, double& ph, double dt, float pw) noexcept
{
    const double t = ph;
    float v = 0.0f;
    switch (w)
    {
        case Wave::sine:     v = (float) std::sin (kTwoPi * t); break;
        case Wave::triangle: v = (float) (4.0 * std::abs (t - 0.5) - 1.0); break;   // 1/k^2 spectrum: low alias at bass pitch
        case Wave::saw:      v = (float) (2.0 * t - 1.0) - polyBlep (t, dt); break;
        case Wave::pulse:
        {
            v = t < pw ? 1.0f : -1.0f;
            v += polyBlep (t, dt);
            double t2 = t - pw; if (t2 < 0.0) t2 += 1.0;
            v -= polyBlep (t2, dt);
            v -= 2.0f * pw - 1.0f;                       // remove the pulse's DC component
            break;
        }
    }
    ph += dt;
    if (ph >= 1.0) ph -= 1.0;
    return v;
}

inline float onePoleCoef (double hz, double fs) noexcept { return (float) std::exp (-kTwoPi * hz / fs); }
} // namespace

//==============================================================================
void Voice::prepare (double internalFs, uint32_t seed) noexcept
{
    fs = internalFs;
    rng.s = seed;
    cutoffSm.setTime (0.004f, fs);
    subSm.setTime (0.010f, fs);
    aSm.setTime (0.010f, fs);
    bSm.setTime (0.010f, fs);
    driveSm.setTime (0.015f, fs);
    sideG = (float) std::tan (kPi * 150.0 / fs);
    hardReset();
}

void Voice::hardReset() noexcept
{
    amp.kill(); filt.kill(); mod.kill();
    svfL1.reset(); svfL2.reset(); svfR1.reset(); svfR2.reset(); protL.reset(); protR.reset(); sideHp.reset(); sideHp2.reset();
    shL.reset(); shR.reset();
    toneL = toneR = trLp = trHpState = trEnv = 0.0f; modFb = 0.0f;
    gated = false; stealFade = 0; stealGain = 1.0f;
}

void Voice::updateEnvelopes (const Patch& p, const Effective& e) noexcept
{
    const float sus = p.oneShot ? 0.0f : p.amp.sustain;
    amp.set (p.amp.attackMs, p.amp.decayMs * e.ampDecayScale, sus, p.amp.releaseMs, fs);
    filt.set (p.filt.attackMs, p.filt.decayMs, p.filt.sustain, p.filt.releaseMs, fs);
    mod.set (p.mod.attackMs, p.mod.decayMs, p.mod.sustain, p.mod.releaseMs, fs);
    trCoef = (float) std::exp (-1.0 / (std::max (0.5f, p.transientDecayMs) * 0.001 * fs * 0.25));
}

void Voice::start (int note, float velocity, bool glideFromCurrent, float glideMs, const Patch& p, const Effective& e) noexcept
{
    const bool silent = ! amp.active() || amp.value < 1.0e-3f;
    currentNote = note; vel = velocity; gated = true;
    if (glideFromCurrent && glideMs > 0.0f && ! silent)
    {
        glideFrom = pitch; glideTo_ = note; glideT = 0.0; glideInc = 1.0 / (glideMs * 0.001 * fs);
    }
    else
    {
        pitch = glideFrom = glideTo_ = note; glideT = 1.0;
    }
    if (silent)
    {
        // a silent voice may reset phase freely: sub starts at its zero crossing (no click, consistent 808 attack)
        phSub = 0.0; phCar = 0.0; phMod = 0.0; phClick = 0.0;
        if (! p.a.freePhase) phA = 0.0;
        if (! p.b.freePhase) { phB1 = 0.0; phB2 = 0.37; }   // decorrelated pair for detune
        svfL1.reset(); svfL2.reset(); svfR1.reset(); svfR2.reset(); protL.reset(); protR.reset();
        shL.reset(); shR.reset(); toneL = toneR = 0.0f;
        cutoffSm.reset (e.cutoffSemis); subSm.reset (e.subGain); aSm.reset (e.aGain); bSm.reset (e.bGain); driveSm.reset (e.driveGain);
    }
    sinceOn = 0.0; trEnv = 1.0f;
    updateEnvelopes (p, e);
    amp.gateOn(); filt.gateOn(); mod.gateOn();
}

void Voice::glideTo (int note, float glideMs) noexcept
{
    currentNote = note; gated = true;
    if (glideMs <= 0.0f) { pitch = glideFrom = glideTo_ = note; glideT = 1.0; return; }
    glideFrom = pitch; glideTo_ = note; glideT = 0.0; glideInc = 1.0 / (glideMs * 0.001 * fs);
}

void Voice::release() noexcept
{
    gated = false;
    amp.gateOff(); filt.gateOff(); mod.gateOff();
}

void Voice::beginStealFade() noexcept
{
    stealFade = std::max (1, (int) (0.004 * fs));   // 4 ms linear fade, then the pending note starts
    stealGain = 1.0f;
}

void Voice::tick (const Patch& p, const Effective& e, float bendSemis, float lfo, float& l, float& r) noexcept
{
    // ---- pitch: glide in semitone space, exponential/linear blend pitch envelope (dossier 7.1)
    if (glideT < 1.0) { glideT = std::min (1.0, glideT + glideInc); pitch = glideFrom + (glideTo_ - glideFrom) * glideT; }
    float pe = 0.0f;
    if (e.pitchEnvSemis != 0.0f)
    {
        const double u = sinceOn / std::max (0.001, p.pitchEnvMs * 0.001);
        const float lin = (float) std::max (0.0, 1.0 - u);
        const float ex = (float) std::exp (-5.0 * u);
        pe = e.pitchEnvSemis * lerp (lin, ex, p.pitchEnvCurve);
    }
    sinceOn += 1.0 / fs;
    const double lfoPitch = p.lfoDest == LfoDest::pitch ? lfo * e.lfoAmount : 0.0;
    const double f0 = noteToHz (pitch + bendSemis + pe + lfoPitch);

    const float ampV = amp.next(), filtV = filt.next(), modV = mod.next();

    // ---- character sources
    const float pw = std::clamp (p.a.pulseWidth + (p.lfoDest == LfoDest::pulseWidth ? 0.4f * lfo * e.lfoAmount : 0.0f), 0.05f, 0.95f);
    const double dtA = std::min (0.45, f0 * e.ratioA / fs);
    const float oa = oscSample (p.a.wave, phA, dtA, pw) * aSm.next (e.aGain);

    const float bGain = bSm.next (e.bGain);
    float bL = 0.0f, bR = 0.0f;
    if (bGain > 1.0e-5f)
    {
        const double dtB = f0 * e.ratioB / fs;
        const float b1 = oscSample (p.b.wave, phB1, std::min (0.45, dtB * e.detuneRatio), p.b.pulseWidth);
        const float b2 = oscSample (p.b.wave, phB2, std::min (0.45, dtB / e.detuneRatio), p.b.pulseWidth);
        const float mid = 0.5f * (b1 + b2);
        float sLp, sBp, side;
        sideHp.tick (0.5f * (b1 - b2) * e.width, sideG, 1.4142f, sLp, sBp, side);   // keep the low band mono (dossier 6.5):
        sideHp2.tick (side, sideG, 1.4142f, sLp, sBp, side);                       // 24 dB/oct high-pass on the side signal
        bL = (mid + side) * bGain; bR = (mid - side) * bGain;
    }

    float tex = 0.0f;
    const float texEnv = std::clamp (1.0f - p.texEnvAmt + p.texEnvAmt * modV * 2.0f, 0.0f, 2.0f);
    const float texAmt = std::clamp (e.texAmount * texEnv + (p.lfoDest == LfoDest::texture ? 0.5f * lfo * e.lfoAmount : 0.0f), 0.0f, 2.0f);
    if (p.texture == Texture::pm && texAmt > 0.0f)
    {
        const float m = (float) std::sin (kTwoPi * phMod + p.texFeedback * 2.5f * modFb);
        modFb = m;
        tex = 0.5f * (float) std::sin (kTwoPi * phCar + texAmt * 6.0f * m);
        phMod += std::min (0.45, f0 * e.texRatio / fs); if (phMod >= 1.0) phMod -= 1.0;
        phCar += f0 / fs; if (phCar >= 1.0) phCar -= 1.0;
    }
    else if (p.texture == Texture::phaseDist && texAmt > 0.0f)
    {
        const double d = 0.5 - 0.47 * std::min (1.0f, texAmt);
        const double t = phCar;
        const double tw = t < d ? t * 0.5 / d : 0.5 + (t - d) * 0.5 / (1.0 - d);
        tex = 0.5f * (float) std::sin (kTwoPi * tw);
        phCar += f0 / fs; if (phCar >= 1.0) phCar -= 1.0;
    }

    float cL = oa + bL + tex, cR = oa + bR + tex;
    if (p.texture == Texture::fold && texAmt > 0.0f)
    {
        const float k = 1.0f + 5.0f * texAmt, mix = std::min (1.0f, texAmt * 2.0f);
        cL = lerp (cL, std::sin (cL * k), mix);
        cR = lerp (cR, std::sin (cR * k), mix);
    }

    // ---- filter (TPT SVF), cutoff in semitones so envelope/keytrack/LFO add musically
    const float lfoFilt = p.lfoDest == LfoDest::filter ? 24.0f * lfo * e.lfoAmount : 0.0f;
    const float semis = cutoffSm.next (e.cutoffSemis) + p.filterEnvSemis * filtV + p.keyTrack * (float) (pitch - 60.0) + lfoFilt;
    const double fc = std::clamp (440.0 * std::pow (2.0, semis / 12.0), 16.0, 0.45 * fs);
    const float g = (float) std::tan (kPi * fc / fs);
    const float k = 2.0f - 1.96f * std::clamp (e.resonance, 0.0f, 1.0f);
    auto filterCh = [&] (Svf& s1, Svf& s2, float x)
    {
        float lp, bp, hp;
        switch (p.filter)
        {
            case FilterType::lp12: s1.tick (x, g, k, lp, bp, hp); return lp;
            case FilterType::lp24: s1.tick (x, g, 1.4142f, lp, bp, hp); s2.tick (lp, g, k, lp, bp, hp); return lp;
            case FilterType::bp12: s1.tick (x, g, k, lp, bp, hp); return bp;
            case FilterType::hp12: s1.tick (x, g, k, lp, bp, hp); return hp;
        }
        return x;
    };
    float yL = filterCh (svfL1, svfL2, cL);
    float yR = filterCh (svfR1, svfR2, cR);

    // ---- transient layer (after the filter so attack detail survives a dark patch)
    if (trEnv > 1.0e-4f && e.transientGain > 0.0f)
    {
        const float n = rng.next();
        const float toneC = onePoleCoef (800.0 * std::pow (16.0, p.transientTone), fs);
        trLp = n + toneC * (trLp - n);
        const float hpC = onePoleCoef (150.0, fs);
        trHpState = trLp + hpC * (trHpState - trLp);
        const float noise = trLp - trHpState;
        const float click = (float) std::sin (kTwoPi * phClick) * p.transientClick * trEnv;
        phClick += std::min (0.45, f0 * 8.0 / fs); if (phClick >= 1.0) phClick -= 1.0;
        const float t = (noise + click) * trEnv * e.transientGain;
        yL += t; yR += t;
        trEnv *= trCoef;
    }

    // ---- drive: gain-staged, ADAA shaper, tone, mix; "split" adds only drive products above ~110 Hz
    const float dg = driveSm.next (e.driveGain);
    const Shape shape = (Shape) std::clamp (p.driveShape, 0, 3);
    const bool aa = p.quality != Quality::eco;
    const float comp = 1.0f / std::sqrt (std::max (1.0f, dg));
    const float toneC = onePoleCoef (900.0 * std::pow (22.0, p.driveTone), fs);
    auto driveCh = [&] (Adaa1& sh, float& tone, Svf& prot, float y)
    {
        if (dg <= 1.0001f && shape != Shape::fold) return y;   // 0 dB drive = true bypass
        float d = sh.process (shape, y * dg, aa) * comp;
        tone = d + toneC * (tone - d);
        const float driven = lerp (y, tone, p.driveMix);
        if (p.route == DriveRoute::fullBand) return driven;
        float lp, bp, hp;
        prot.tick (driven - y, (float) std::tan (kPi * 110.0 / fs), 1.4142f, lp, bp, hp);
        return y + hp;
    };
    yL = driveCh (shL, toneL, protL, yL);
    yR = driveCh (shR, toneR, protR, yR);

    // ---- dedicated sub: mono, phase-locked partials, never through the drive
    const double dtS = std::min (0.45, f0 * e.subRatio / fs);
    const double t = phSub;
    float sub = 0.0f;
    switch (p.subWave)
    {
        case SubWave::sine:     sub = (float) std::sin (kTwoPi * t) + 0.35f * e.subHarm * (float) std::sin (2.0 * kTwoPi * t); break;
        case SubWave::triangle: sub = (float) (4.0 * std::abs (t - 0.5) - 1.0) * -1.0f; break;
        case SubWave::round:    sub = (float) (std::sin (kTwoPi * t) + e.subHarm * (0.5 * std::sin (2.0 * kTwoPi * t) + 0.3 * std::sin (3.0 * kTwoPi * t))); break;
    }
    phSub += dtS; if (phSub >= 1.0) phSub -= 1.0;
    sub *= subSm.next (e.subGain);

    // ---- amp
    float gain = ampV * (0.65f + 0.35f * vel);
    if (stealFade > 0)
    {
        stealGain = std::max (0.0f, stealGain - 1.0f / (float) std::max (1, (int) (0.004 * fs)));
        gain *= stealGain;
        if (--stealFade == 0) { hardReset(); return; }
    }
    l += (yL + sub) * gain;
    r += (yR + sub) * gain;
}

//==============================================================================
void Engine::prepare (double hostSampleRate) noexcept
{
    hostFs = hostSampleRate;
    os = p.quality == Quality::high ? 2 : 1;
    for (size_t i = 0; i < voices.size(); ++i)
        voices[i].prepare (hostFs * os, 0x1234567u + (uint32_t) i * 7919u);
    for (auto& v : scme) v.prepare (hostFs * os);
    decL.reset(); decR.reset();
    delayL.fill (0.0f); delayR.fill (0.0f); delayPos = 0;
    dcxL = dcyL = dcxR = dcyR = 0.0f;
    outSm.setTime (0.02f, hostFs);
    outSm.reset (dbToGain (p.outputDb));
    stackSize = 0; lfoPhase = 0.0; keyDown.fill (false); lastPolyNote = -1;
    eff = computeEffective (p, modWheel);
}

Effective Engine::computeEffective (const Patch& p, float modWheel) noexcept
{
    std::array<float, (size_t) Target::count> off {};
    const float m[3] = { p.weight, p.bite, std::clamp (p.motion + modWheel, 0.0f, 1.0f) };
    for (int i = 0; i < 3; ++i)
        for (const auto& s : p.macros[(size_t) i])
            if (s.target != Target::none)
                off[(size_t) s.target] += lerp (s.min, s.max, m[i]);

    auto o = [&] (Target t) { return off[(size_t) t]; };
    Effective e;
    e.subGain = dbToGain (p.subLevelDb + o (Target::subLevelDb));
    e.subHarm = std::clamp (p.subHarm + o (Target::subHarm), 0.0f, 1.0f);
    e.ampDecayScale = std::max (0.05f, 1.0f + o (Target::ampDecayScale));
    e.driveGain = dbToGain (std::clamp (p.driveDb + o (Target::driveDb), 0.0f, 48.0f));
    e.cutoffSemis = 12.0f * std::log2 (std::max (16.0f, p.cutoffHz) / 440.0f) + o (Target::cutoffSemis);
    e.aGain = dbToGain (p.a.levelDb + o (Target::oscALevelDb));
    e.bGain = dbToGain (p.b.levelDb + o (Target::oscBLevelDb));
    e.texAmount = std::clamp (p.texAmount + o (Target::textureAmount), 0.0f, 1.0f);
    e.lfoAmount = std::clamp (p.lfoAmount + o (Target::lfoAmount), 0.0f, 1.0f);
    e.pitchEnvSemis = p.pitchEnvSemis + o (Target::pitchEnvSemis);
    e.detuneCents = std::max (0.0f, p.bDetuneCents + o (Target::detuneCents));
    e.resonance = std::clamp (p.resonance + o (Target::resonance), 0.0f, 1.0f);
    e.transientGain = dbToGain (p.transientDb + o (Target::transientDb));
    e.width = std::clamp (p.bWidth + o (Target::width), 0.0f, 1.0f);
    e.ratioA = std::pow (2.0, (12.0 * p.a.octave + p.a.semi + p.a.fineCents * 0.01) / 12.0);
    e.ratioB = std::pow (2.0, (12.0 * p.b.octave + p.b.semi + p.b.fineCents * 0.01) / 12.0);
    e.detuneRatio = std::pow (2.0, e.detuneCents / 2400.0);
    e.subRatio = std::pow (2.0, (double) std::clamp (p.subOctave, -2, 0));
    e.texRatio = std::max (0.25f, p.texRatio);
    // SCME
    e.scAttackTilt = std::clamp (p.sc.attackTiltDb + o (Target::scAttackTilt), -24.0f, 24.0f);
    e.scBodyTilt = std::clamp (p.sc.bodyTiltDb + o (Target::scBodyTilt), -24.0f, 24.0f);
    e.scT60Scale = std::max (0.05f, 1.0f + o (Target::scDecayScale));
    e.scDriveGain = dbToGain (std::clamp (p.sc.driveDb + o (Target::scDriveDb), 0.0f, 36.0f));
    e.scPluck = std::clamp (p.sc.pluck + o (Target::scPluck), 0.02f, 0.5f);
    e.scCutoffSemis = 12.0f * std::log2 (std::max (16.0f, p.sc.cutoffHz) / 440.0f) + o (Target::scCutoffSemis);
    e.scLevel = dbToGain (std::clamp (p.sc.levelDb, -60.0f, 24.0f));
    return e;
}

void Engine::setPatch (const Patch& np) noexcept
{
    const bool qualityChanged = np.quality != p.quality;
    const bool engineChanged = np.engine != p.engine;
    p = np;
    if (engineChanged)
    {
        // notes of the previous engine release naturally; new notes go to the selected engine
        for (auto& v : voices) if (v.isGated()) v.release();
        for (auto& v : scme) if (v.isGated()) v.release();
        stackSize = 0;
    }
    eff = computeEffective (p, modWheel);
    if (qualityChanged)
    {
        // internal rate changes: voices restart (documented: quality is a setup choice, not a performance control)
        os = p.quality == Quality::high ? 2 : 1;
        for (size_t i = 0; i < voices.size(); ++i)
            voices[i].prepare (hostFs * os, 0x1234567u + (uint32_t) i * 7919u);
        for (auto& v : scme) v.prepare (hostFs * os);
        decL.reset(); decR.reset();
    }
    for (auto& v : voices)
        if (v.isActive()) v.updateEnvelopes (p, eff);
}

template <class V> V* Engine::findVoiceIn (std::array<V, 8>& pool) noexcept
{
    V* oldest = nullptr;
    for (auto& v : pool)
    {
        if (&v - pool.data() >= std::clamp (p.polyVoices, 1, maxVoices)) break;
        if (! v.isActive() && v.pendingNote < 0) return &v;
        if (v.pendingNote < 0 && (oldest == nullptr || v.age < oldest->age)) oldest = &v;
    }
    return oldest;
}

void Engine::noteOn (int note, float velocity) noexcept
{
    lastNote = note;
    if (note >= 0 && note < 128) keyDown[(size_t) note] = true;
    // note stack (mono priority: last note); velocities kept alongside
    for (int i = 0; i < stackSize; ++i)
        if (stack[(size_t) i] == note)
        {
            for (int j = i; j < stackSize - 1; ++j) { stack[(size_t) j] = stack[(size_t) j + 1]; stackVel[(size_t) j] = stackVel[(size_t) j + 1]; }
            --stackSize; break;
        }
    if (stackSize == (int) stack.size())
    {
        for (int j = 0; j < stackSize - 1; ++j) { stack[(size_t) j] = stack[(size_t) j + 1]; stackVel[(size_t) j] = stackVel[(size_t) j + 1]; }
        --stackSize;
    }
    stack[(size_t) stackSize] = note; stackVel[(size_t) stackSize] = velocity; ++stackSize;

    if (isScme()) noteOnIn (scme, note, velocity);
    else          noteOnIn (voices, note, velocity);
}

template <class V> void Engine::noteOnIn (std::array<V, 8>& pool, int note, float velocity) noexcept
{
    if (! p.poly)
    {
        V& v = pool[0];
        if (p.legato && v.isActive() && v.isGated())
            v.glideTo (note, p.glideMs);                              // legato: pitch moves, envelopes continue
        else
            v.start (note, velocity, p.glideAlways, p.glideMs, p, eff);
        v.age = ++ageCounter;
        return;
    }
    V* v = findVoiceIn (pool);
    if (v == nullptr) return;
    if (v->isActive()) { v->beginStealFade(); v->pendingNote = note; v->pendingVel = velocity; }
    else if constexpr (std::is_same_v<V, ScmeVoice>)
    {
        // poly portamento (SCME only, so the classic engine is unchanged): glide mode "Always" glides each new
        // voice from the previous note
        const bool porta = p.glideAlways && p.glideMs > 0.0f && lastPolyNote >= 0;
        v->start (note, velocity, false, porta ? p.glideMs : 0.0f, p, eff, porta ? lastPolyNote : -1);
    }
    else { v->start (note, velocity, false, 0.0f, p, eff); }
    v->age = ++ageCounter;
    lastPolyNote = note;
}

void Engine::noteOff (int note) noexcept
{
    if (note >= 0 && note < 128) keyDown[(size_t) note] = false;
    if (isScme()) noteOffIn (scme, note);
    else          noteOffIn (voices, note);
}

template <class V> void Engine::noteOffIn (std::array<V, 8>& pool, int note) noexcept
{
    for (int i = 0; i < stackSize; ++i)
        if (stack[(size_t) i] == note)
        {
            for (int j = i; j < stackSize - 1; ++j) { stack[(size_t) j] = stack[(size_t) j + 1]; stackVel[(size_t) j] = stackVel[(size_t) j + 1]; }
            --stackSize; break;
        }

    if (! p.poly)
    {
        V& v = pool[0];
        if (v.note() != note || ! v.isGated()) return;
        if (stackSize > 0)
        {
            const int back = stack[(size_t) stackSize - 1];
            lastNote = back;
            // classic keeps its historical fixed 0.8; SCME re-strikes with the held note's own velocity
            const float backVel = isScme() ? stackVel[(size_t) stackSize - 1] : 0.8f;
            if (p.legato) v.glideTo (back, p.glideMs);
            else v.start (back, backVel, p.glideAlways, p.glideMs, p, eff);
        }
        else if (sustainDown) {}                     // held by the pedal; released on pedal up
        else if (p.oneShot) v.ungate();
        else v.release();
        return;
    }
    for (auto& v : pool)
    {
        if (v.pendingNote == note && ! sustainDown) v.pendingNote = -1;
        if (v.isGated() && v.note() == note && ! sustainDown) { if (p.oneShot) v.ungate(); else v.release(); }
    }
}

void Engine::setSustainPedal (bool down) noexcept
{
    if (down == sustainDown) return;
    sustainDown = down;
    if (! down) { pedalUpIn (voices); pedalUpIn (scme); }
}

template <class V> void Engine::pedalUpIn (std::array<V, 8>& pool) noexcept
{
    for (auto& v : pool)
    {
        const int n = v.note();
        const bool held = n >= 0 && n < 128 && keyDown[(size_t) n];
        if (v.pendingNote >= 0 && ! keyDown[(size_t) std::clamp (v.pendingNote, 0, 127)]) v.pendingNote = -1;
        if (v.isGated() && ! held) { if (p.oneShot) v.ungate(); else v.release(); }
    }
}

void Engine::allNotesOff (bool hard) noexcept
{
    stackSize = 0; keyDown.fill (false); sustainDown = false;
    for (auto& v : voices) { v.pendingNote = -1; if (hard) v.hardReset(); else v.release(); }
    for (auto& v : scme)   { v.pendingNote = -1; if (hard) v.hardReset(); else v.release(); }
}

int Engine::activeVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices) n += v.isActive() ? 1 : 0;
    for (const auto& v : scme) n += v.isActive() ? 1 : 0;
    return n;
}

void Engine::render (float* left, float* right, int numSamples) noexcept
{
    for (int done = 0; done < numSamples; done += kChunk)
        renderChunk (left + done, right + done, std::min (kChunk, numSamples - done));
}

void Engine::renderChunk (float* left, float* right, int numSamples) noexcept
{
    // SCME voices render a whole chunk at the internal rate (mono); added below in the same place as the
    // classic voices. With no SCME voice sounding this adds 0.0f, leaving the classic output unchanged.
    float sc[2 * kChunk] {};
    const float bendSemis = bendNorm * p.bendRange;
    for (auto& v : scme) if (v.isActive()) v.render (sc, numSamples * os, p, eff, bendSemis);

    const float bend = bendNorm * p.bendRange;
    const double lfoInc = std::max (0.0f, p.lfoRateHz) / hostFs;
    const float outTarget = dbToGain (p.outputDb);
    const float dcR = (float) std::exp (-kTwoPi * 8.0 / hostFs);   // 8 Hz DC blocker

    for (int n = 0; n < numSamples; ++n)
    {
        // global LFO
        const double ph = lfoPhase;
        float lfo = 0.0f;
        switch (p.lfoShape)
        {
            case 1:  lfo = (float) (1.0 - 4.0 * std::abs (ph - 0.5)); break;
            case 2:  lfo = ph < 0.5 ? 1.0f : -1.0f; break;
            case 3:  lfo = (float) (1.0 - 2.0 * ph); break;
            default: lfo = (float) std::sin (kTwoPi * ph); break;
        }
        lfoPhase += lfoInc; if (lfoPhase >= 1.0) lfoPhase -= 1.0;

        float l = 0.0f, r = 0.0f;
        if (os == 2)
        {
            float l0 = 0, r0 = 0, l1 = 0, r1 = 0;
            for (auto& v : voices) if (v.isActive()) v.tick (p, eff, bend, lfo, l0, r0);
            for (auto& v : voices) if (v.isActive()) v.tick (p, eff, bend, lfo, l1, r1);
            l0 += sc[2 * n]; r0 += sc[2 * n]; l1 += sc[2 * n + 1]; r1 += sc[2 * n + 1];
            l = decL.process (l0, l1);
            r = decR.process (r0, r1);
        }
        else
        {
            float l0 = 0, r0 = 0;
            for (auto& v : voices) if (v.isActive()) v.tick (p, eff, bend, lfo, l0, r0);
            l0 += sc[n]; r0 += sc[n];
            // match the 2x path's latency so reported latency is constant
            delayL[(size_t) delayPos] = l0; delayR[(size_t) delayPos] = r0;
            const int rd = (delayPos - latency + (int) delayL.size()) % (int) delayL.size();
            l = delayL[(size_t) rd]; r = delayR[(size_t) rd];
            delayPos = (delayPos + 1) % (int) delayL.size();
        }
        // start notes waiting behind a steal fade
        for (auto& v : voices)
            if (v.pendingNote >= 0 && ! v.isActive())
            {
                const int pn = v.pendingNote; v.pendingNote = -1;
                v.start (pn, v.pendingVel, false, 0.0f, p, eff);
            }

        // DC blocker, output gain, safety ceiling (soft knee above -0.45 dBFS; documented, D-009)
        const float yl = l - dcxL + dcR * dcyL; dcxL = l; dcyL = yl;
        const float yr = r - dcxR + dcR * dcyR; dcxR = r; dcyR = yr;
        const float g = outSm.next (outTarget);
        auto safe = [] (float x)
        {
            const float a = std::abs (x);
            if (a <= 0.95f) return x;
            return std::copysign (0.95f + 0.05f * std::tanh ((a - 0.95f) / 0.05f), x);
        };
        left[n] = safe (yl * g);
        right[n] = safe (yr * g);
    }
}
} // namespace xe
