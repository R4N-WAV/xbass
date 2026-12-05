#include "Engine.h"

namespace xe
{
void Engine::prepare (double hostSampleRate) noexcept
{
    hostFs = hostSampleRate > 0.0 && std::isfinite (hostSampleRate) ? hostSampleRate : 48000.0;
    for (size_t i = 0; i < strings.size(); ++i)
        strings[i].prepare (hostFs, 0x1234567u + (uint32_t) i * 7919u);
    for (size_t i = 0; i < synths.size(); ++i)
        synths[i].prepare (hostFs, 0x5A17u + (uint32_t) i * 104729u);
    for (auto& v : scmes) v.prepare (2.0 * hostFs);   // SCME: 2x internal rate (its 0.2 High quality path)
    scmeDec.reset(); scmeTail = 0;
    padBuf.fill (0.0f); padPos = 0;
    dcx = dcy = 0.0f;
    hpA.reset(); hpB.reset(); hpGuard.reset(); hpGuard2.reset(); for (auto& a : ap) a.z = 0;
    for (int i = 0; i < 3; ++i) { const double fc = (i == 0 ? 350.0 : i == 1 ? 1300.0 : 4200.0); const double t = std::tan (kPi * std::min (fc, 0.45 * hostFs) / hostFs); apA[i] = (t - 1.0) / (t + 1.0); }
    widthSm = std::clamp ((double) p.width, 0.0, 1.0); logFc = std::log (std::clamp ((double) p.widthCutHz, 80.0, 1200.0)); widthActive = false;
    outSm.setTime (0.02f, hostFs);
    outSm.reset (dbToGain (p.outputDb));
    stackSize = 0; keyDown.fill (false); keyCount.fill (0); sustainDown = false; monoIndex = -1; lastPolyNote = -1; ageCounter = 0;
    samplePos = 0; lastOnSample = std::numeric_limits<int64_t>::min() / 2; lastVelIn = -1.0f; sameVelStreak = 0;
    pool = poolFor (p);
    updateEffective();
}

void Engine::updateEffective() noexcept
{
    eff = computeEffective (p, modWheel);
    syEff = computeSynthEffective (p, modWheel);
    syEff.pressure = pressure;
    scEff = computeScmeEffective (p, modWheel);
}

namespace
{
std::array<float, (size_t) Target::count> macroOffsets (const Patch& p, float modWheel) noexcept
{
    std::array<float, (size_t) Target::count> off {};
    const float wheelToMotion = p.mod.wheelMode == 1 ? 0.0f : modWheel;   // 0.5.1: vibrato mode never also moves MOTION
    const float m[3] = { p.weight, p.bite, std::clamp (p.motion + wheelToMotion, 0.0f, 1.0f) };
    for (int i = 0; i < 3; ++i)
        for (const auto& s : p.macros[(size_t) i])
            if (s.target != Target::none && s.target != Target::count)
                off[(size_t) s.target] += lerp (s.min, s.max, m[i]);
    return off;
}
inline double fin (float v, float d) noexcept { return std::isfinite (v) ? (double) v : (double) d; }
} // namespace

VantaEffective Engine::computeEffective (const Patch& p, float modWheel) noexcept
{
    const auto off = macroOffsets (p, modWheel);
    auto o = [&] (Target t) { return (double) off[(size_t) t]; };
    const auto& v = p.vt;
    VantaEffective e;
    e.t60Low       = std::clamp (fin (v.sustainS, 4.5f) * std::max (0.05, 1.0 + o (Target::sustain)), 0.3, 8.0);
    e.damping      = std::clamp (fin (v.damping, 0.3f) + o (Target::damping), 0.0, 1.0);
    e.inharmonicity = std::clamp (fin (v.stiffness, 1.0f), 0.0, 4.0) * 1.0e-4;
    e.tension      = std::clamp (fin (v.tension, 0.3f) + o (Target::tension), 0.0, 1.0);
    e.settle       = std::clamp (fin (v.settle, 0.4f) + o (Target::settle), 0.0, 1.0);
    e.settleS      = std::clamp (fin (v.settleMs, 60.0f), 5.0, 300.0) * 0.001;
    e.pluck        = std::clamp (fin (v.pluck, 0.23f) + o (Target::pluck), vanta::kPluckMin, vanta::kPluckMax);
    e.contact      = std::clamp (fin (v.contact, 0.35f) + o (Target::contact), 0.0, 1.0);
    e.strike       = std::clamp (fin (v.strike, 0.15f) + o (Target::strike), 0.0, 1.0);
    e.dynamics     = std::clamp (fin (v.dynamics, 0.6f), 0.0, 1.0);
    e.velTone      = std::clamp (fin (v.velTone, 0.5f), 0.0, 1.0);
    const double nDb = fin (v.noiseDb, -40.0f) + o (Target::noiseDb);
    e.noiseGain    = nDb <= -60.0 ? 0.0 : std::pow (10.0, std::min (nDb, -6.0) / 20.0);
    e.pickup       = std::clamp (fin (v.pickup, 0.155f) + o (Target::pickup), vanta::kPickupMin, vanta::kPickupMax);
    e.pickupWidth  = 0.01 + 0.07 * std::clamp (fin (v.pickupWidth, 0.4f), 0.0, 1.0);
    e.pickupToneHz = std::clamp (fin (v.pickupToneHz, 3500.0f) * std::pow (2.0, o (Target::pickupTone) / 12.0), 1200.0, 8000.0);
    e.driveDb      = std::clamp (fin (v.driveDb, 6.0f) + o (Target::driveDb), 0.0, 36.0);
    e.releaseS     = std::clamp (fin (v.releaseMs, 180.0f), 10.0, 12000.0) * 0.001;   // 0.5.2: to 12 s (the string's mute is bounded by its own ring)
    e.level        = std::pow (10.0, std::clamp (fin (v.levelDb, 0.0f), -24.0, 12.0) / 20.0);
    e.finger       = std::clamp (fin (v.finger, 0.0f), 0.0, 1.0);
    const double rn = fin (v.releaseNoiseDb, -60.0f);
    e.releaseNoiseGain = rn <= -60.0 ? 0.0 : std::pow (10.0, std::min (rn, -12.0) / 20.0);
    return e;
}

SynthEffective Engine::computeSynthEffective (const Patch& p, float modWheel) noexcept
{
    const auto off = macroOffsets (p, modWheel);
    auto o = [&] (Target t) { return (double) off[(size_t) t]; };
    const auto& s = p.sy; const auto& v = p.vt;
    SynthEffective e;
    e.gen = p.generator == Generator::string ? Generator::resonant : p.generator;
    e.family = e.gen == Generator::digital ? (int) synth::Family::hollow + std::clamp ((int) s.table, 0, 4)
                                          : std::clamp ((int) s.wave, 0, 4);
    e.shape     = std::clamp (fin (s.shape, 0.0f) + o (Target::syShape), 0.0, 1.0);
    e.shapeEnv  = std::clamp (fin (s.shapeEnv, 0.0f), -1.0, 1.0);
    e.toneS     = std::clamp (fin (s.toneMs, 120.0f), 5.0, 3000.0) * 0.001;
    e.dropCents = 100.0 * std::clamp (fin (s.dropSemis, 0.0f) + o (Target::syDrop), 0.0, 36.0);
    e.dropS     = std::clamp (fin (s.dropMs, 6.0f), 1.0, 80.0) * 0.001;
    e.tailCents = std::clamp (fin (s.tailCents, 0.0f), 0.0, 100.0);
    e.tailS     = std::clamp (fin (s.tailMs, 80.0f), 20.0, 400.0) * 0.001;
    e.punch     = std::clamp (fin (s.punch, 0.25f) + o (Target::syPunch), 0.0, 1.0);
    e.punchT60  = std::clamp (fin (s.punchMs, 120.0f), 10.0, 500.0) * 0.001;
    e.decayT60  = std::clamp (fin (s.decayS, 1.5f) * std::max (0.05, 1.0 + o (Target::syDecay)), 0.05, 30.0);
    e.sustain   = std::clamp (fin (s.sustain, 1.0f), 0.0, 1.0);
    e.attackS   = std::clamp (fin (s.attackMs, 0.0f), 0.0, 500.0) * 0.001;
    e.clickGain = fin (s.clickDb, -60.0f) <= -60.0 ? 0.0 : std::pow (10.0, std::min (fin (s.clickDb, -60.0f), 0.0) / 20.0);
    e.asym      = std::clamp (fin (s.asym, 0.0f), 0.0, 1.0);
    e.filter    = s.filter;
    e.cutoffSemis = 12.0 * std::log2 (std::clamp (fin (s.cutoffHz, 8000.0f), 20.0, 20000.0) / 440.0) + o (Target::syCutoff);
    e.reso      = std::clamp (fin (s.reso, 0.0f) + o (Target::syReso), 0.0, 1.0);
    e.fenvSemis = std::clamp (fin (s.fenvSemis, 0.0f), 0.0, 72.0);
    e.fdecayS   = std::clamp (fin (s.fdecayMs, 300.0f), 5.0, 3000.0) * 0.001;
    e.keyTrack  = std::clamp (fin (s.keyTrack, 0.5f), 0.0, 1.0);
    e.subLock   = s.subLock;
    e.detuneCents = std::clamp (fin (s.detuneCents, 0.0f), 0.0, 50.0);
    e.layer     = std::clamp (fin (s.layer, 0.0f), 0.0, 1.0);
    e.sub       = std::clamp (fin (s.sub, 0.0f), 0.0, 1.0);
    e.drift     = std::clamp (fin (s.drift, 0.0f), 0.0, 1.0);
    e.color     = std::clamp (fin (s.color, 0.0f), 0.0, 1.0);
    e.phase     = s.phase;
    // shared with the string: drive (and its BITE macro), release, level, dynamics, velocity tone
    e.driveDb   = std::clamp (fin (v.driveDb, 6.0f) + o (Target::driveDb), 0.0, 36.0);
    e.releaseS  = std::clamp (fin (v.releaseMs, 180.0f), 0.0, 12000.0) * 0.001;   // 0.5.2: 0..12 s (0 -> 2 ms de-click), finite
    e.level     = std::pow (10.0, std::clamp (fin (v.levelDb, 0.0f), -24.0, 12.0) / 20.0);
    e.dynamics  = std::clamp (fin (v.dynamics, 0.6f), 0.0, 1.0);
    e.velTone   = std::clamp (fin (v.velTone, 0.5f), 0.0, 1.0);
    e.in = p.syInternal;
    // 0.5.1 host parameters (their defaults leave the internal research switches untouched)
    if (s.ladderHold) { e.in.ladderComp = (int) synth::LadderComp::parallelRestore; e.in.ladderAuxRatio = 8.0; }
    if (s.lockMode == 1) e.in.lockPolicy = 1;
    if (s.drivePos == 1) e.in.drivePlace = 1;
    if (s.asymMode == 1) { e.in.asymEnvMax = e.asym; e.in.asymA50 = 0.25; }
    e.driveType = std::clamp (s.driveType, 0, 1); e.glideCurve = std::clamp (p.glideCurve, 0, 2);
    e.bodySat = std::clamp (fin (s.bodySat, 0.0f), 0.0, 1.0);
    e.levelBendCents = std::clamp (fin (s.levelBendCents, 0.0f), 0.0, 16.0);
    e.transGain = fin (s.transDb, -60.0f) <= -60.0 ? 0.0 : std::pow (10.0, std::min (fin (s.transDb, -60.0f), 0.0) / 20.0);
    e.transS = std::clamp (fin (s.transMs, 4.0f), 2.0, 8.0) * 0.001;
    e.transToneHz = std::clamp (fin (s.transToneHz, 2500.0f), 500.0, 8000.0);
    e.velCutSemis = std::clamp (fin (s.velCutSemis, 0.0f), -24.0, 24.0);
    e.velFenv = std::clamp (fin (s.velFenv, 0.0f), -1.0, 1.0);
    e.formant = std::clamp (fin (s.formant, 0.0f), 0.0, 1.0);
    e.mod = p.mod;
    e.wheel = p.mod.wheelMode == 1 ? (double) modWheel : 0.0;
    e.weight = std::clamp (o (Target::syWeight), -1.0, 1.0);
    e.bite   = std::clamp (o (Target::syBite), -1.0, 1.0);
    e.motion = std::clamp (o (Target::syMotion), 0.0, 1.0);
    return e;
}

// SCME macro application, as in X 0.2 (Engine::computeEffective, SCME part).
scme::Effective Engine::computeScmeEffective (const Patch& p, float modWheel) noexcept
{
    const auto off = macroOffsets (p, modWheel);
    auto o = [&] (Target t) { return off[(size_t) t]; };
    scme::Effective e;
    e.scAttackTilt = std::clamp (p.sc.attackTiltDb + o (Target::scAttackTilt), -24.0f, 24.0f);
    e.scBodyTilt = std::clamp (p.sc.bodyTiltDb + o (Target::scBodyTilt), -24.0f, 24.0f);
    e.scT60Scale = std::max (0.05f, 1.0f + o (Target::scDecayScale));
    e.scDriveGain = dbToGain (std::clamp (p.sc.driveDb + o (Target::scDriveDb), 0.0f, 36.0f));
    e.scPluck = std::clamp (p.sc.pluck + o (Target::scPluck), 0.02f, 0.5f);
    e.scCutoffSemis = 12.0f * std::log2 (std::max (16.0f, p.sc.cutoffHz) / 440.0f) + o (Target::scCutoffSemis);
    e.scLevel = dbToGain (std::clamp (p.sc.levelDb, -60.0f, 24.0f));
    return e;
}

double Engine::tailSeconds (const Patch& p, double fs) noexcept
{
    constexpr double k100 = 100.0 / 60.0;
    const double rate = fs > 0.0 && std::isfinite (fs) ? fs : 48000.0;
    const double drain = (Engine::latency + 64.0) / rate + 0.004 + 0.05;   // pad + decimator + choke + margin
    double t = 0.0;
    switch (poolFor (p))
    {
        case Pool::string:
        {
            const auto e = computeEffective (p, 1.0f);   // mod wheel up: the longest macro reading is not lower
            const auto e0 = computeEffective (p, 0.0f);
            // a string layer retires at -140 dB energy (VantaVoice::kLayerSilence), not -100 dB: 140 dB + 20 dB margin
            constexpr double k160 = 160.0 / 60.0;
            const double mute = e.releaseS;
            const double ring = std::max (e.t60Low, e0.t60Low);
            t = k160 * (p.oneShot ? std::max (ring, mute) : std::max (mute, 0.05));
            break;
        }
        case Pool::synth:
        {
            const auto e = computeSynthEffective (p, 1.0f), e0 = computeSynthEffective (p, 0.0f);
            const double rel = std::max (e.releaseS, 0.002);
            const double body = std::max ({ e.decayT60, e0.decayT60, e.punchT60, e0.punchT60 });
            // 0.5.2 gated release: one slope from the level at note-off, ending exactly at T (terminal fade inside T);
            // one-shot: the decaying part rings at body T60 while the sustain floor fades with the release
            t = p.oneShot ? k100 * std::max (rel, body) : rel + 0.010;
            break;
        }
        case Pool::scme:
        {
            const double rel = std::clamp ((double) p.sc.releaseMs, 5.0, 5000.0) * 0.001;
            const double ring = std::max ((double) p.sc.t60Base, (double) p.sc.t60Min) * 2.0;   // decay macro up to x2
            t = p.oneShot ? k100 * ring : 2.5 * rel;   // ADSR release constant reaches -40 dB at its displayed time
            break;
        }
    }
    return t + drain;
}

//==============================================================================
template <class V> auto& Engine::poolArray() noexcept
{
    if constexpr (std::is_same_v<V, VantaVoice>) return strings;
    else if constexpr (std::is_same_v<V, SynthVoice>) return synths;
    else return scmes;
}
template <class V> const auto& Engine::effFor() const noexcept
{
    if constexpr (std::is_same_v<V, VantaVoice>) return eff;
    else if constexpr (std::is_same_v<V, SynthVoice>) return syEff;
    else return scEff;
}
template <class V> double Engine::releaseFor() const noexcept
{
    if constexpr (std::is_same_v<V, SynthVoice>) return syEff.releaseS;
    else return eff.releaseS;
}

void Engine::switchPool (Pool to) noexcept
{
    // A patch moved new notes to another source: the old source's voices end within a bounded time (string: fret-mute
    // <= 40 ms; synth and SCME: 4 ms choke), so no tail keeps reading a patch that no longer belongs to it.
    for (auto& v : strings) { v.pendingNote = -1; if (v.isActive()) v.release (true, eff.releaseS); }
    for (auto& v : synths)  { v.pendingNote = -1; if (v.isActive()) v.release (true, syEff.releaseS); }
    for (auto& v : scmes)   { v.pendingNote = -1; if (v.isActive()) v.beginStealFade(); }
    pool = to; monoIndex = -1; lastPolyNote = -1;
}

void Engine::setPatch (const Patch& np) noexcept
{
    const Pool to = poolFor (np);
    const bool synthChanged = to == Pool::synth && pool == Pool::synth && np.generator != p.generator;
    if (to != pool || synthChanged)
    {
        pOut = p; effOut = eff; syEffOut = syEff; scEffOut = scEff;
        for (size_t i = 0; i < (size_t) maxVoices; ++i)
        { outStr[i] = strings[i].isActive(); outSyn[i] = synths[i].isActive(); outSc[i] = scmes[i].isActive(); }
    }
    p = np;
    updateEffective();
    if (to != pool || synthChanged) switchPool (to);
}

template <class V> V* Engine::findVoice (int poolSize, int exclude) noexcept
{
    auto& arr = poolArray<V>();
    V* oldest = nullptr;
    const int n = std::clamp (poolSize, 1, maxVoices);
    for (int i = 0; i < n; ++i)
    {
        auto& v = arr[(size_t) i];
        if (i == exclude) continue;
        if (! v.isActive() && v.pendingNote < 0) return &v;
        if (v.pendingNote < 0 && (oldest == nullptr || v.age < oldest->age)) oldest = &v;
    }
    return oldest;
}

template <class V> void Engine::startOn (V& v, int note, float velocity, double fromPitch, float glideMs) noexcept
{
    clearOutgoing (v);
    if (v.isActive() && v.pendingNote < 0)
    {
        // stealing a sounding voice: 4 ms fade, then the voice starts the pending note itself
        v.beginStealFade(); v.pendingNote = note; v.pendingVel = velocity;
    }
    else
        v.strike (note, velocity, p, effFor<V>(), fromPitch, glideMs);
    v.age = ++ageCounter;
}

template <class V> void Engine::releaseVoice (V& v) noexcept
{
    if (p.oneShot) v.ungate();
    else v.release (false, releaseFor<V>());
}

template <class V> void Engine::monoStart (int note, float velocity) noexcept
{
    auto& arr = poolArray<V>();
    V* cur = monoIndex >= 0 ? &arr[(size_t) monoIndex] : nullptr;
    const bool sounding = cur != nullptr && cur->isActive() && cur->pendingNote < 0;
    if (sounding && cur->monoInPlace (p, cur->note() == note))
    {
        // the same string re-struck (string: new excitation layer, old energy rings on), or a phase-continuous
        // synth / SCME voice restarted in place (no new phase, envelope continues from its current level)
        const double from = cur->note() != note && p.glideAlways && p.glideMs > 0.0f ? cur->pitchNow() : -1.0;
        clearOutgoing (*cur);
        cur->strike (note, velocity, p, effFor<V>(), from, p.glideMs);
        cur->age = ++ageCounter;
        return;
    }
    // a new voice: the old one is muted quickly (string fret change) or choked over 4 ms (synth phase reset); glide
    // "Always" starts the new note at the old pitch
    const double from = sounding && p.glideAlways && p.glideMs > 0.0f ? cur->pitchNow() : -1.0;
    if (sounding) cur->release (true, releaseFor<V>());
    V* v = findVoice<V> (monoVoices, monoIndex);
    if (v == nullptr) return;
    startOn (*v, note, velocity, from, p.glideMs);
    monoIndex = (int) (v - arr.data());
}

float Engine::playAwareVelocity (float velocity, double dt, float dynamics) noexcept
{
    const double dyn = std::clamp ((double) dynamics, 0.0, 1.0);
    if (dyn < 0.01) return velocity;
    const double db = 1.0 * std::clamp ((dt - 0.5) / 1.5, 0.0, 1.0) - 1.5 * std::clamp ((0.25 - dt) / 0.2, 0.0, 1.0);
    // amplitude law A = v^(2 dyn): a level change of db needs v x 10^(db / (40 dyn))
    return (float) std::clamp ((double) velocity * std::pow (10.0, db / (40.0 * dyn)), 0.02, 1.0);
}

void Engine::noteOn (int note, float velocity) noexcept
{
    if (note < 0 || note > 127) return;
    sameVelStreak = (velocity == lastVelIn) ? sameVelStreak + 1 : 0;   // exact: MIDI velocities are 7-bit steps
    lastVelIn = velocity;
    const double dt = (double) (samplePos - lastOnSample) / hostFs;
    lastOnSample = samplePos;
    if (playAware && sameVelStreak >= 2) velocity = playAwareVelocity (velocity, dt, p.vt.dynamics);
    lastNote = note;
    keyDown[(size_t) note] = true;
    if (keyCount[(size_t) note] < 255) ++keyCount[(size_t) note];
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

    switch (pool)
    {
        case Pool::string: noteOnIn<VantaVoice> (note, velocity); break;
        case Pool::synth:  noteOnIn<SynthVoice> (note, velocity); break;
        case Pool::scme:   noteOnIn<scme::ScmeVoice> (note, velocity); break;
    }
}

template <class V> void Engine::noteOnIn (int note, float velocity) noexcept
{
    auto& arr = poolArray<V>();
    if (! p.poly)
    {
        V* cur = monoIndex >= 0 ? &arr[(size_t) monoIndex] : nullptr;
        if (p.legato && cur != nullptr && cur->isActive() && cur->isGated() && cur->note() != note)
        {
            cur->glideTo (note, p.glideMs);   // legato: the pitch slides, no new strike
            cur->age = ++ageCounter;
            return;
        }
        monoStart<V> (note, velocity);
        return;
    }
    // poly: the same note still sounding is re-struck on its own string (new layer, old tail continues)
    for (auto& v : arr)
        if (v.polySameNoteInPlace() && v.isActive() && v.pendingNote < 0 && v.note() == note)
        {
            v.strike (note, velocity, p, effFor<V>());
            v.age = ++ageCounter;
            lastPolyNote = note;
            return;
        }
    V* v = findVoice<V> (p.polyVoices, -1);
    if (v == nullptr) return;
    const bool porta = p.glideAlways && p.glideMs > 0.0f && lastPolyNote >= 0;
    startOn (*v, note, velocity, porta ? (double) lastPolyNote : -1.0, porta ? p.glideMs : 0.0f);
    lastPolyNote = note;
}

template <class V> void Engine::monoNoteOff (int note) noexcept
{
    if (monoIndex < 0) return;
    auto& v = poolArray<V>()[(size_t) monoIndex];
    if (v.note() != note || ! v.isGated()) return;
    if (stackSize > 0)
    {
        const int back = stack[(size_t) stackSize - 1];
        lastNote = back;
        if (p.legato) v.glideTo (back, p.glideMs);
        else monoStart<V> (back, stackVel[(size_t) stackSize - 1]);
    }
    else if (! sustainDown) releaseVoice (v);
}

void Engine::noteOff (int note) noexcept
{
    if (note < 0 || note > 127) return;
    if (keyCount[(size_t) note] > 1) { --keyCount[(size_t) note]; return; }   // an older instance of a re-struck key: the newest note owns it
    keyCount[(size_t) note] = 0;
    keyDown[(size_t) note] = false;
    for (int i = 0; i < stackSize; ++i)
        if (stack[(size_t) i] == note)
        {
            for (int j = i; j < stackSize - 1; ++j) { stack[(size_t) j] = stack[(size_t) j + 1]; stackVel[(size_t) j] = stackVel[(size_t) j + 1]; }
            --stackSize; break;
        }

    if (! p.poly)
    {
        switch (pool)
        {
            case Pool::string: monoNoteOff<VantaVoice> (note); break;
            case Pool::synth:  monoNoteOff<SynthVoice> (note); break;
            case Pool::scme:   monoNoteOff<scme::ScmeVoice> (note); break;
        }
        return;
    }
    if (sustainDown) return;   // held by the pedal; released on pedal up
    auto off = [&] (auto& arr)
    {
        for (auto& v : arr)
        {
            if (v.pendingNote == note) v.pendingNote = -1;
            if (v.isGated() && v.note() == note) releaseVoice (v);
        }
    };
    off (strings); off (synths); off (scmes);
}

void Engine::setSustainPedal (bool down) noexcept
{
    if (down == sustainDown) return;
    sustainDown = down;
    if (down) return;
    auto up = [&] (auto& arr)
    {
        for (auto& v : arr)
        {
            const int n = v.note();
            const bool held = n >= 0 && n < 128 && keyDown[(size_t) n];
            if (v.pendingNote >= 0 && ! keyDown[(size_t) std::clamp (v.pendingNote, 0, 127)]) v.pendingNote = -1;
            if (v.isGated() && ! held) releaseVoice (v);
        }
    };
    up (strings); up (synths); up (scmes);
}

void Engine::allNotesOff (bool hard) noexcept
{
    stackSize = 0; keyDown.fill (false); keyCount.fill (0); sustainDown = false;
    for (auto& v : strings) { v.pendingNote = -1; if (hard) v.hardReset(); else if (v.isGated()) v.release (false, eff.releaseS); }
    for (auto& v : synths)  { v.pendingNote = -1; if (hard) v.hardReset(); else if (v.isGated()) v.release (false, syEff.releaseS); }
    for (auto& v : scmes)   { v.pendingNote = -1; if (hard) v.hardReset(); else if (v.isGated()) v.release(); }
    if (hard) { padBuf.fill (0.0f); scmeDec.reset(); scmeTail = 0; monoIndex = -1; }
}

int Engine::activeVoices() const noexcept
{
    int n = 0;
    for (const auto& v : strings) n += v.isActive() ? 1 : 0;
    for (const auto& v : synths) n += v.isActive() ? 1 : 0;
    for (const auto& v : scmes) n += v.isActive() ? 1 : 0;
    return n;
}

void Engine::render (float* left, float* right, int numSamples) noexcept
{
    for (int done = 0; done < numSamples; done += kChunk)
        renderChunk (left + done, right + done, std::min (kChunk, numSamples - done));
    samplePos += numSamples;
}

void Engine::renderChunk (float* left, float* right, int numSamples) noexcept
{
    // buses: `direct` (string Eco/Normal, synth: no internal delay) is padded by 16 samples here; `delayed` already
    // carries 16 samples (string High 2x drive stage, SCME 2x decimator). Reported latency: 16 samples for every source.
    float direct[kChunk] {}, delayed[kChunk] {};
    const float bendSemis = bendNorm * p.bendRange;
    for (size_t i = 0; i < strings.size(); ++i)
    {
        auto& v = strings[i];
        if (! v.isActive()) { outStr[i] = false; continue; }
        if (outStr[i]) v.render (v.usesDelayedPath() ? delayed : direct, numSamples, pOut, effOut, bendSemis);
        else v.render (v.usesDelayedPath() ? delayed : direct, numSamples, p, eff, bendSemis);
    }
    for (size_t i = 0; i < synths.size(); ++i)
    {   // 0.5.1: Saturate voices carry the 2x stage's 16 samples
        auto& v = synths[i];
        if (! v.isActive()) { outSyn[i] = false; continue; }
        if (outSyn[i]) v.render (v.usesDelayedPath() ? delayed : direct, numSamples, pOut, syEffOut, bendSemis);
        else v.render (v.usesDelayedPath() ? delayed : direct, numSamples, p, syEff, bendSemis);
    }
    bool scmeSounding = false;
    for (const auto& v : scmes) scmeSounding = scmeSounding || v.isActive();
    if (scmeSounding || scmeTail > 0)
    {
        float sc[2 * kChunk] {};
        for (size_t i = 0; i < scmes.size(); ++i)
        {
            auto& v = scmes[i];
            if (! v.isActive()) { outSc[i] = false; continue; }
            if (outSc[i]) v.render (sc, 2 * numSamples, pOut, scEffOut, bendSemis); else v.render (sc, 2 * numSamples, p, scEff, bendSemis);
        }
        for (int n = 0; n < numSamples; ++n) delayed[n] += scmeDec.process (sc[2 * n], sc[2 * n + 1]);
        scmeTail = scmeSounding ? 48 : std::max (0, scmeTail - numSamples);   // flushes the 65-tap decimator (33 host samples)
    }

    const float outTarget = dbToGain (p.outputDb);
    const float dcR = (float) std::exp (-kTwoPi * 5.0 / hostFs);   // 5 Hz DC blocker
    for (int n = 0; n < numSamples; ++n)
    {
        padBuf[(size_t) padPos] = direct[n];
        const float x = padBuf[(size_t) ((padPos - latency) & 31)] + delayed[n];
        padPos = (padPos + 1) & 31;
        float y = x - dcx + dcR * dcy; dcx = x;
        if (std::abs (y) < 1.0e-20f) y = 0.0f;   // the blocker's own decay must never reach subnormal range
        dcy = y;
        const float g = outSm.next (outTarget);
        // Safety ceiling (not a limiter): identity below 0.95, soft knee bounded at 1.0. Factory presets are levelled
        // so it does not engage in normal playing (checked by the tests).
        const float a = std::abs (y * g);
        const float s = a <= 0.95f ? y * g : std::copysign (0.95f + 0.05f * std::tanh ((a - 0.95f) / 0.05f), y);
        left[n] = s; right[n] = s;   // mid: the mono instrument (width 0: both channels identical, as in 0.5.1)
    }
    // ---- 0.5.2 width: side from the mid only, after every nonlinearity; the mid is never touched
    const double wT = std::clamp ((double) p.width, 0.0, 1.0);
    if (wT <= 0.0 && widthSm < 1.0e-6)
    {
        if (widthActive) { hpA.reset(); hpB.reset(); hpGuard.reset(); hpGuard2.reset(); for (auto& q : ap) q.z = 0; widthActive = false; }
        widthSm = 0.0;
        return;
    }
    widthActive = true;
    const double aW = 1.0 - std::exp (-1.0 / (0.020 * hostFs)), aF = 1.0 - std::exp (-1.0 / (0.035 * hostFs));
    const double fcT = std::log (std::clamp ((double) p.widthCutHz, 80.0, 1200.0));
    const double f0 = lowestFundamentalHz();
    const double guardT = std::log (std::clamp (1.9 * (f0 > 0.0 ? f0 : 40.0), 20.0, 0.45 * hostFs));
    const double nyq = 0.45 * hostFs;
    for (int n = 0; n < numSamples; ++n)
    {
        widthSm += aW * (wT - widthSm);
        logFc += aF * (fcT - logFc);
        logGuard += aF * (guardT - logGuard);
        const double m = left[n];
        double q = m;
        for (int i = 0; i < 3; ++i) q = ap[i].tick (q, apA[i]);
        const double g1 = std::tan (kPi * std::min (std::exp (logFc), nyq) / hostFs), gg = std::tan (kPi * std::min (std::exp (logGuard), nyq) / hostFs);
        double sd = hpB.tick (hpA.tick (hpGuard2.tick (hpGuard.tick (q, gg), gg), g1), g1);
        sd *= widthSm * kWidthSideGain;
        const double room = std::max (0.0, 0.995 - std::abs (m));   // |L|, |R| <= 0.995 without touching the mid
        sd = std::clamp (sd, -room, room);
        if (std::abs (sd) < 1.0e-20) sd = 0.0;
        left[n] = (float) (m + sd); right[n] = (float) (m - sd);
    }
}

double Engine::lowestFundamentalHz() const noexcept
{
    double f = 0.0;
    auto take = [&] (double semis) { const double hz = 440.0 * std::exp2 ((semis - 69.0) / 12.0); if (f <= 0.0 || hz < f) f = hz; };
    for (const auto& v : synths) if (v.isActive()) take (v.pitchNow() + p.tuningSemis);
    for (const auto& v : strings) if (v.isActive()) take (v.pitchNow() + p.tuningSemis);
    for (const auto& v : scmes) if (v.isActive()) take ((double) v.note() + p.tuningSemis);
    return f;
}
} // namespace xe
