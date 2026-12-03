// X - factory patches. Phase 3 proof-of-concept set: one patch per required sound family
// (master prompt 3.3). Each carries a visible macro mapping. Values are starting points tuned by
// measurement (levels) and listening; see audio_tests/LISTENING_NOTES.md.
#pragma once
#include "Params.h"
#include <string>
#include <vector>

namespace xe
{
struct FactoryPreset { std::string name, category, description; Patch patch; };

inline std::vector<FactoryPreset> makeFactoryPresets()
{
    std::vector<FactoryPreset> out;
    auto base = []
    {
        Patch p;
        p.a.levelDb = -96; p.b.levelDb = -96; p.subLevelDb = -96;
        p.filter = FilterType::lp24; p.cutoffHz = 18000; p.resonance = 0.0f; p.keyTrack = 0.0f;
        p.amp = { 3, 400, 1.0f, 120 };
        return p;
    };

    { // 01 clean sine sub
        Patch p = base();
        p.subLevelDb = -3; p.subOctave = 0; p.subWave = SubWave::sine;
        p.amp = { 4, 300, 1.0f, 140 };
        p.macros[0] = {{ { Target::subLevelDb, -6, 2 } }};
        p.macros[1] = {{ { Target::subHarm, 0, 0.5f } }};
        p.outputDb = -4.0f;
        out.push_back ({ "Bedrock", "SUB", "Clean centred sine foundation", p });
    }
    { // 02 harmonically enhanced sub (missing-fundamental assist)
        Patch p = base();
        p.subLevelDb = -4; p.subOctave = 0; p.subWave = SubWave::round; p.subHarm = 0.45f;
        p.a = { Wave::triangle, 0, 0, 0, -20 };
        p.cutoffHz = 900; p.driveDb = 6; p.driveShape = 0; p.route = DriveRoute::split;
        p.macros[0] = {{ { Target::subLevelDb, -6, 2 } }};
        p.macros[1] = {{ { Target::subHarm, -0.3f, 0.4f }, { Target::driveDb, 0, 10 } }};
        p.outputDb = -3.5f;
        out.push_back ({ "Low Signal", "SUB", "Sub with phase-locked 2nd/3rd harmonics", p });
    }
    { // 03 classic 808 with pitch drop
        Patch p = base();
        p.subLevelDb = -3; p.subOctave = 0; p.subWave = SubWave::sine;
        p.a = { Wave::triangle, 0, 0, 0, -18 };
        p.oneShot = true; p.amp = { 1, 1400, 0.0f, 300 };
        p.pitchEnvSemis = 14; p.pitchEnvMs = 70; p.pitchEnvCurve = 0.85f;
        p.transientDb = -22; p.transientDecayMs = 8; p.transientTone = 0.6f; p.transientClick = 0.6f;
        p.cutoffHz = 1500; p.driveDb = 9; p.driveShape = 0; p.route = DriveRoute::split;
        p.glideMs = 60; p.legato = true;
        p.macros[0] = {{ { Target::subLevelDb, -4, 2 }, { Target::ampDecayScale, -0.4f, 0.6f } }};
        p.macros[1] = {{ { Target::driveDb, -6, 12 }, { Target::oscALevelDb, -6, 8 } }};
        p.macros[2] = {{ { Target::pitchEnvSemis, -8, 10 } }};
        p.outputDb = -4.0f;
        out.push_back ({ "Drop Point", "808", "Pronounced pitch-drop 808", p });
    }
    { // 04 round analog synth bass
        Patch p = base();
        p.a = { Wave::saw, 0, 0, 0, -9 };
        p.b = { Wave::pulse, -1, 0, 0, -14, 0.5f };
        p.subLevelDb = -10; p.subOctave = -1;
        p.cutoffHz = 420; p.resonance = 0.25f; p.filterEnvSemis = 30; p.keyTrack = 0.5f;
        p.filt = { 2, 260, 0.15f, 160 }; p.amp = { 3, 600, 0.75f, 120 };
        p.driveDb = 4; p.route = DriveRoute::fullBand;
        p.macros[0] = {{ { Target::subLevelDb, -6, 4 } }};
        p.macros[1] = {{ { Target::cutoffSemis, -6, 14 }, { Target::driveDb, 0, 8 } }};
        p.macros[2] = {{ { Target::lfoAmount, 0, 0.3f } }}; p.lfoRateHz = 0.6f;
        p.outputDb = -2.0f;
        out.push_back ({ "Warm Circuit", "ANALOG", "Round saw/pulse bass with envelope filter", p });
    }
    { // 05 reese
        Patch p = base();
        p.a = { Wave::saw, 0, 0, 0, -12 };
        p.b = { Wave::saw, 0, 0, 0, -9 }; p.bDetuneCents = 22; p.bWidth = 0.6f;
        p.subLevelDb = -8; p.subOctave = 0;
        p.cutoffHz = 900; p.resonance = 0.2f; p.keyTrack = 0.3f;
        p.amp = { 6, 400, 1.0f, 200 };
        p.driveDb = 6; p.route = DriveRoute::split;
        p.lfoRateHz = 0.35f; p.lfoAmount = 0.1f; p.lfoDest = LfoDest::filter;
        p.macros[0] = {{ { Target::subLevelDb, -8, 3 } }};
        p.macros[1] = {{ { Target::driveDb, 0, 12 }, { Target::cutoffSemis, -4, 10 } }};
        p.macros[2] = {{ { Target::lfoAmount, 0, 0.35f }, { Target::detuneCents, -10, 18 } }};
        p.outputDb = -1.0f;
        out.push_back ({ "Dark Rotor", "REESE", "Detuned saws, mono sub, wide top", p });
    }
    { // 06 pluck
        Patch p = base();
        p.a = { Wave::saw, 0, 0, 0, 0 };
        p.subLevelDb = -2; p.subOctave = 0;
        p.cutoffHz = 180; p.resonance = 0.3f; p.filterEnvSemis = 48; p.keyTrack = 0.6f;
        p.filt = { 1, 140, 0.0f, 100 }; p.amp = { 1, 380, 0.0f, 90 };
        p.transientDb = -20; p.transientDecayMs = 5; p.transientTone = 0.8f;
        p.legato = false;
        p.macros[0] = {{ { Target::subLevelDb, -6, 4 } }};
        p.macros[1] = {{ { Target::cutoffSemis, -6, 12 }, { Target::transientDb, -6, 6 } }};
        p.macros[2] = {{ { Target::ampDecayScale, -0.4f, 1.0f } }};
        out.push_back ({ "Pick Attack", "PLUCK", "Short transient-led pluck", p });
    }
    { // 07 aggressive / distorted, sub protected
        Patch p = base();
        p.a = { Wave::saw, 0, 0, 0, -8 };
        p.b = { Wave::pulse, 1, 0, 0, -12, 0.3f };
        p.texture = Texture::fold; p.texAmount = 0.35f;
        p.subLevelDb = -5; p.subOctave = 0;
        p.cutoffHz = 1800; p.resonance = 0.35f; p.filterEnvSemis = 12; p.filt = { 2, 300, 0.4f, 200 };
        p.amp = { 2, 300, 0.9f, 140 };
        p.driveDb = 18; p.driveShape = 1; p.driveTone = 0.55f; p.route = DriveRoute::split;
        p.lfoRateHz = 3.0f; p.lfoDest = LfoDest::texture; p.lfoShape = 1;
        p.macros[0] = {{ { Target::subLevelDb, -6, 3 } }};
        p.macros[1] = {{ { Target::driveDb, -8, 10 }, { Target::textureAmount, -0.2f, 0.4f } }};
        p.macros[2] = {{ { Target::lfoAmount, 0, 0.6f } }};
        p.outputDb = -2.5f;
        out.push_back ({ "Split Jaw", "GROWL", "Clean sub, folded and driven top", p });
    }
    { // 08 FM / metallic
        Patch p = base();
        p.texture = Texture::pm; p.texRatio = 3.5f; p.texAmount = 0.45f; p.texEnvAmt = 0.7f; p.texFeedback = 0.15f;
        p.mod = { 1, 220, 0.2f, 120 };
        p.a = { Wave::sine, 0, 0, 0, -96 };
        p.subLevelDb = -6; p.subOctave = 0;
        p.cutoffHz = 6000; p.resonance = 0.05f;
        p.amp = { 2, 500, 0.7f, 160 };
        p.driveDb = 4; p.route = DriveRoute::split;
        p.macros[0] = {{ { Target::subLevelDb, -6, 3 } }};
        p.macros[1] = {{ { Target::textureAmount, -0.3f, 0.45f } }};
        p.macros[2] = {{ { Target::lfoAmount, 0, 0.5f } }}; p.lfoDest = LfoDest::texture; p.lfoRateHz = 1.5f;
        p.outputDb = -5.0f;
        out.push_back ({ "Alloy", "FM", "Phase-modulated metallic bass", p });
    }

    //==========================================================================================================
    // SCME presets (engine = scme). Appended after the classic set so existing program numbers never move.
    // Macro convention: WEIGHT moves the body tilt (darker <-> brighter body, 0 offset at 50 %), BITE moves the
    // attack tilt and drive (0 offset at 30 %), MOTION lengthens the ring and moves the pluck (0 offset at 0 %).
    auto scme = []
    {
        Patch p;
        p.engine = EngineType::scme;
        p.legato = false; p.glideMs = 0;
        p.macros[0] = {{ { Target::scBodyTilt, -5, 5 } }};
        p.macros[1] = {{ { Target::scAttackTilt, -3, 7 }, { Target::scDriveDb, -3, 7 } }};
        p.macros[2] = {{ { Target::scDecayScale, 0, 1.0f }, { Target::scPluck, 0, 0.12f } }};
        return p;
    };
    { // S1 finger-style: mid-string pluck, neck-ish pickup, rounded attack
        Patch p = scme();
        auto& c = p.sc;
        c.modes = 24; c.pluck = 0.22f; c.pickup = 0.16f; c.attackTiltDb = 12; c.bodyTiltDb = 7; c.transientMs = 40;
        c.t60Base = 3.0f; c.t60Min = 0.25f; c.damping = 0.25f; c.dampingCurve = 1.2f; c.driveDb = 4;
        c.cutoffHz = 6000; c.releaseMs = 160;
        p.outputDb = -4.10f;
        out.push_back ({ "Modal Finger", "MODAL", "Finger-plucked modal string: soft attack, round body", p });
    }
    { // S2 pick near the bridge: bright, slightly stiff string, harder drive
        Patch p = scme();
        auto& c = p.sc;
        c.modes = 32; c.pluck = 0.08f; c.pickup = 0.08f; c.attackTiltDb = 16; c.bodyTiltDb = 9; c.transientMs = 20;
        c.inharmonicity = 0.00025f; c.t60Base = 2.5f; c.t60Min = 0.08f; c.damping = 0.5f; c.dampingCurve = 1.2f;
        c.driveDb = 10; c.cutoffHz = 9000; c.releaseMs = 120;
        p.outputDb = -2.82f;
        out.push_back ({ "Steel Pick", "MODAL", "Bridge pick, stiff string, driven attack", p });
    }
    { // S3 short thumb-pop articulation: very fast bright transient into a dark body
        Patch p = scme();
        auto& c = p.sc;
        c.modes = 28; c.pluck = 0.12f; c.pickup = 0.10f; c.attackTiltDb = 18; c.bodyTiltDb = 4; c.transientMs = 10;
        c.t60Base = 1.8f; c.t60Min = 0.06f; c.damping = 0.8f; c.dampingCurve = 1.0f; c.driveDb = 14;
        c.cutoffHz = 11000; c.releaseMs = 90; c.velBright = 0.8f;
        p.outputDb = -0.08f;
        out.push_back ({ "Thumb Pop", "MODAL", "Percussive bright strike, quick decay to a dark body", p });
    }
    { // S4 fretless: legato glide, long ring, hollow (even modes lowered)
        Patch p = scme();
        auto& c = p.sc;
        c.modes = 24; c.pluck = 0.30f; c.pickup = 0.20f; c.attackTiltDb = 9; c.bodyTiltDb = 6; c.transientMs = 80;
        c.oddEvenDb = 4; c.t60Base = 6.0f; c.t60Min = 0.3f; c.damping = 0.12f; c.dampingCurve = 1.5f; c.driveDb = 3;
        c.cutoffHz = 5000; c.releaseMs = 220;
        p.legato = true; p.glideMs = 110;
        p.outputDb = -3.14f;
        out.push_back ({ "Fretless Line", "MODAL", "Legato glide, long hollow ring", p });
    }
    { // S5 palm-muted dub: heavy upper damping, dark body, short release
        Patch p = scme();
        auto& c = p.sc;
        c.modes = 20; c.pluck = 0.22f; c.pickup = 0.18f; c.attackTiltDb = 8; c.bodyTiltDb = 2; c.transientMs = 20;
        c.t60Base = 0.9f; c.t60Min = 0.05f; c.damping = 0.5f; c.dampingCurve = 1.0f; c.driveDb = 6;
        c.cutoffHz = 1800; c.releaseMs = 80;
        p.outputDb = 0.31f;
        out.push_back ({ "Muted Dub", "MODAL", "Palm-muted, deep and short", p });
    }
    { // S6 polyphonic: stretched partials, bright long body (chords, octaves)
        Patch p = scme();
        auto& c = p.sc;
        c.modes = 24; c.pluck = 0.18f; c.pickup = 0.12f; c.attackTiltDb = 15; c.bodyTiltDb = 8; c.transientMs = 40;
        c.inharmonicity = 0.0004f; c.t60Base = 4.0f; c.t60Min = 0.2f; c.damping = 0.3f; c.dampingCurve = 1.4f;
        c.driveDb = 2; c.cutoffHz = 12000; c.releaseMs = 300;
        p.poly = true; p.polyVoices = 6;
        p.outputDb = -5.65f;
        out.push_back ({ "Iron Strings", "MODAL", "Polyphonic stretched-string body", p });
    }
    return out;
}

// Index of the first SCME preset (new plugin instances start here).
inline int firstScmePreset (const std::vector<FactoryPreset>& presets)
{
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].patch.engine == EngineType::scme) return (int) i;
    return 0;
}
} // namespace xe
