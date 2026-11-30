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
    return out;
}
} // namespace xe
