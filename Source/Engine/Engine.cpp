#include "Engine.h"

namespace xe
{
void Engine::prepare (double hostSampleRate) noexcept
{
    hostFs = hostSampleRate > 0.0 && std::isfinite (hostSampleRate) ? hostSampleRate : 48000.0;
    for (size_t i = 0; i < voices.size(); ++i)
        voices[i].prepare (hostFs, 0x1234567u + (uint32_t) i * 7919u);
    padBuf.fill (0.0f); padPos = 0;
    dcx = dcy = 0.0f;
    outSm.setTime (0.02f, hostFs);
    outSm.reset (dbToGain (p.outputDb));
    stackSize = 0; keyDown.fill (false); sustainDown = false; monoIndex = -1; lastPolyNote = -1;
    samplePos = 0; lastOnSample = std::numeric_limits<int64_t>::min() / 2; lastVelIn = -1.0f; sameVelStreak = 0;
    eff = computeEffective (p, modWheel);
}

VantaEffective Engine::computeEffective (const Patch& p, float modWheel) noexcept
{
    std::array<float, (size_t) Target::count> off {};
    const float m[3] = { p.weight, p.bite, std::clamp (p.motion + modWheel, 0.0f, 1.0f) };
    for (int i = 0; i < 3; ++i)
        for (const auto& s : p.macros[(size_t) i])
            if (s.target != Target::none && s.target != Target::count)
                off[(size_t) s.target] += lerp (s.min, s.max, m[i]);
    auto o = [&] (Target t) { return (double) off[(size_t) t]; };
    auto fin = [] (float v, float d) { return std::isfinite (v) ? (double) v : (double) d; };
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
    e.releaseS     = std::clamp (fin (v.releaseMs, 180.0f), 10.0, 3000.0) * 0.001;
    e.level        = std::pow (10.0, std::clamp (fin (v.levelDb, 0.0f), -24.0, 12.0) / 20.0);
    return e;
}

void Engine::setPatch (const Patch& np) noexcept
{
    p = np;
    eff = computeEffective (p, modWheel);
}

VantaVoice* Engine::findVoice (int poolSize, int exclude) noexcept
{
    VantaVoice* oldest = nullptr;
    const int n = std::clamp (poolSize, 1, maxVoices);
    for (int i = 0; i < n; ++i)
    {
        auto& v = voices[(size_t) i];
        if (i == exclude) continue;
        if (! v.isActive() && v.pendingNote < 0) return &v;
        if (v.pendingNote < 0 && (oldest == nullptr || v.age < oldest->age)) oldest = &v;
    }
    return oldest;
}

void Engine::startOn (VantaVoice& v, int note, float velocity, double fromPitch, float glideMs) noexcept
{
    if (v.isActive() && v.pendingNote < 0)
    {
        // stealing a sounding string: 4 ms fade, then the voice starts the pending note itself
        v.beginStealFade(); v.pendingNote = note; v.pendingVel = velocity;
    }
    else
        v.strike (note, velocity, p, eff, fromPitch, glideMs);
    v.age = ++ageCounter;
}

void Engine::releaseVoice (VantaVoice& v) noexcept
{
    if (p.oneShot) v.ungate();
    else v.release (false, eff.releaseS);
}

void Engine::monoStart (int note, float velocity) noexcept
{
    VantaVoice* cur = monoIndex >= 0 ? &voices[(size_t) monoIndex] : nullptr;
    const bool sounding = cur != nullptr && cur->isActive() && cur->pendingNote < 0;
    if (sounding && cur->note() == note)
    {
        // repeated note on the same string: a new excitation layer; the old energy keeps ringing (spec 6)
        cur->strike (note, velocity, p, eff);
        cur->age = ++ageCounter;
        return;
    }
    // a different note on the mono string = a fret change: the old vibration is muted quickly on its own voice while
    // the new note starts on another; glide "Always" starts the new strike at the old pitch
    const double from = sounding && p.glideAlways && p.glideMs > 0.0f ? cur->pitchNow() : -1.0;
    if (sounding) cur->release (true, eff.releaseS);
    VantaVoice* v = findVoice (monoVoices, monoIndex);
    if (v == nullptr) return;
    startOn (*v, note, velocity, from, p.glideMs);
    monoIndex = (int) (v - voices.data());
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
    if (sameVelStreak >= 2) velocity = playAwareVelocity (velocity, dt, p.vt.dynamics);
    lastNote = note;
    keyDown[(size_t) note] = true;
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

    if (! p.poly)
    {
        VantaVoice* cur = monoIndex >= 0 ? &voices[(size_t) monoIndex] : nullptr;
        if (p.legato && cur != nullptr && cur->isActive() && cur->isGated() && cur->note() != note)
        {
            cur->glideTo (note, p.glideMs);   // legato: the string slides, no new strike
            cur->age = ++ageCounter;
            return;
        }
        monoStart (note, velocity);
        return;
    }
    // poly: the same note still sounding is re-struck on its own string (new layer, old tail continues)
    for (auto& v : voices)
        if (v.isActive() && v.pendingNote < 0 && v.note() == note)
        {
            v.strike (note, velocity, p, eff);
            v.age = ++ageCounter;
            lastPolyNote = note;
            return;
        }
    VantaVoice* v = findVoice (p.polyVoices, -1);
    if (v == nullptr) return;
    const bool porta = p.glideAlways && p.glideMs > 0.0f && lastPolyNote >= 0;
    startOn (*v, note, velocity, porta ? (double) lastPolyNote : -1.0, porta ? p.glideMs : 0.0f);
    lastPolyNote = note;
}

void Engine::noteOff (int note) noexcept
{
    if (note < 0 || note > 127) return;
    keyDown[(size_t) note] = false;
    for (int i = 0; i < stackSize; ++i)
        if (stack[(size_t) i] == note)
        {
            for (int j = i; j < stackSize - 1; ++j) { stack[(size_t) j] = stack[(size_t) j + 1]; stackVel[(size_t) j] = stackVel[(size_t) j + 1]; }
            --stackSize; break;
        }

    if (! p.poly)
    {
        if (monoIndex < 0) return;
        auto& v = voices[(size_t) monoIndex];
        if (v.note() != note || ! v.isGated()) return;
        if (stackSize > 0)
        {
            const int back = stack[(size_t) stackSize - 1];
            lastNote = back;
            if (p.legato) v.glideTo (back, p.glideMs);
            else monoStart (back, stackVel[(size_t) stackSize - 1]);
        }
        else if (! sustainDown) releaseVoice (v);
        return;
    }
    if (sustainDown) return;   // held by the pedal; released on pedal up
    for (auto& v : voices)
    {
        if (v.pendingNote == note) v.pendingNote = -1;
        if (v.isGated() && v.note() == note) releaseVoice (v);
    }
}

void Engine::setSustainPedal (bool down) noexcept
{
    if (down == sustainDown) return;
    sustainDown = down;
    if (down) return;
    for (auto& v : voices)
    {
        const int n = v.note();
        const bool held = n >= 0 && n < 128 && keyDown[(size_t) n];
        if (v.pendingNote >= 0 && ! keyDown[(size_t) std::clamp (v.pendingNote, 0, 127)]) v.pendingNote = -1;
        if (v.isGated() && ! held) releaseVoice (v);
    }
}

void Engine::allNotesOff (bool hard) noexcept
{
    stackSize = 0; keyDown.fill (false); sustainDown = false;
    for (auto& v : voices) { v.pendingNote = -1; if (hard) v.hardReset(); else if (v.isGated()) v.release (false, eff.releaseS); }
    if (hard) { padBuf.fill (0.0f); monoIndex = -1; }
}

int Engine::activeVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices) n += v.isActive() ? 1 : 0;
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
    // two buses: Eco/Normal voices (no internal delay) are padded by 16 samples here; High voices already carry the
    // 16-sample delay of their 2x stage. Reported latency is therefore 16 samples in every mode.
    float direct[kChunk] {}, delayed[kChunk] {};
    const float bendSemis = bendNorm * p.bendRange;
    for (auto& v : voices)
        if (v.isActive()) v.render (v.usesDelayedPath() ? delayed : direct, numSamples, p, eff, bendSemis);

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
        left[n] = s; right[n] = s;   // a bass string is mono: both channels identical (mono-safe by construction)
    }
}
} // namespace xe
