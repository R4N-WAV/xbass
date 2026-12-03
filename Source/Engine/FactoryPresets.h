// X - VANTA factory presets. Each preset is a playing situation on the same physical model (pluck, contact,
// pickup, string), not a different engine. Output levels are set by measurement (`xrender --level`) so every preset
// reaches the same short-term loudness on the reference riff; see Documentation/VALIDATION.md.
//
// Macro convention (all presets): WEIGHT = darker/rounder <-> brighter (damping, pickup position; 0 offset at 50 %),
// BITE = contact hardness + drive (0 offset at 30 %), MOTION = settle + tension (0 offset at 0 %; the mod wheel adds).
#pragma once
#include "Params.h"
#include <string>
#include <vector>

namespace xe
{
struct FactoryPreset { std::string name, category, description; Patch patch; };

// Output trim per preset (dB), measured: equal short-term loudness on the reference riff.
inline constexpr float kPresetLevel[8] = { -4.10f, -2.10f, -1.04f, -4.06f, -3.14f, -4.55f, -0.29f, -3.21f };

inline std::vector<FactoryPreset> makeFactoryPresets()
{
    std::vector<FactoryPreset> out;
    auto base = []
    {
        Patch p;
        p.macros[0] = {{ { Target::damping, 0.2f, -0.2f }, { Target::pickup, 0.03f, -0.03f } }};
        p.macros[1] = {{ { Target::contact, -0.15f, 0.35f }, { Target::driveDb, -3.0f, 7.0f } }};
        p.macros[2] = {{ { Target::settle, 0.0f, 0.5f }, { Target::tension, 0.0f, 0.5f } }};
        return p;
    };
    { // the default instrument: fingerstyle over the neck pickup
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 4.5f; v.damping = 0.3f; v.stiffness = 1.0f; v.tension = 0.3f; v.settle = 0.4f; v.settleMs = 60;
        v.pluck = 0.23f; v.contact = 0.35f; v.strike = 0.15f; v.noiseDb = -40;
        v.pickup = 0.155f; v.pickupWidth = 0.4f; v.pickupToneHz = 3500; v.driveDb = 6; v.releaseMs = 180;
        p.outputDb = kPresetLevel[0];
        out.push_back ({ "Foundation", "FINGER", "Fingerstyle string over the neck pickup: round, even, defined", p });
    }
    { // pick near the bridge, bridge pickup: bright, tight, more drive
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 3.5f; v.damping = 0.2f; v.stiffness = 1.8f; v.tension = 0.35f; v.settle = 0.5f; v.settleMs = 40;
        v.pluck = 0.07f; v.contact = 0.9f; v.strike = 0.2f; v.noiseDb = -32;
        v.pickup = 0.08f; v.pickupWidth = 0.3f; v.pickupToneHz = 4200; v.driveDb = 10; v.releaseMs = 140;
        p.outputDb = kPresetLevel[1];
        out.push_back ({ "Bridge Pick", "PICK", "Pick close to the bridge, bridge pickup, driven upper band", p });
    }
    { // thumb strike: initial velocity excitation, fast settle, audible contact
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 2.5f; v.damping = 0.25f; v.stiffness = 1.5f; v.tension = 0.5f; v.settle = 0.8f; v.settleMs = 25;
        v.pluck = 0.12f; v.contact = 0.65f; v.strike = 0.85f; v.noiseDb = -28; v.velTone = 0.8f;
        v.pickup = 0.12f; v.pickupWidth = 0.35f; v.pickupToneHz = 4500; v.driveDb = 9; v.releaseMs = 110;
        p.outputDb = kPresetLevel[2];
        out.push_back ({ "Thumb Strike", "SLAP", "Struck string: hard attack that settles fast into the body", p });
    }
    { // heavy, dark and controlled
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 3.0f; v.damping = 0.47f; v.stiffness = 0.6f; v.tension = 0.2f; v.settle = 0.3f; v.settleMs = 80;
        v.pluck = 0.24f; v.contact = 0.15f; v.strike = 0.05f; v.noiseDb = -48;
        v.pickup = 0.22f; v.pickupWidth = 0.6f; v.pickupToneHz = 2400; v.driveDb = 4; v.releaseMs = 160;
        p.outputDb = kPresetLevel[3];
        out.push_back ({ "Low Authority", "FINGER", "Soft fingers mid-string, wide neck pickup: deep and solid", p });
    }
    { // fretless: legato slides, long hollow ring
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 6.5f; v.damping = 0.13f; v.stiffness = 0.5f; v.tension = 0.25f; v.settle = 0.25f; v.settleMs = 120;
        v.pluck = 0.2f; v.contact = 0.25f; v.strike = 0.1f; v.noiseDb = -46;
        v.pickup = 0.14f; v.pickupWidth = 0.4f; v.pickupToneHz = 3000; v.driveDb = 3; v.releaseMs = 260;
        p.legato = true; p.glideMs = 110;
        p.outputDb = kPresetLevel[4];
        out.push_back ({ "Fretless Glide", "FRETLESS", "Legato slides on a long, singing string", p });
    }
    { // palm-muted: short, heavily damped upper modes
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 0.9f; v.damping = 0.7f; v.stiffness = 0.8f; v.tension = 0.15f; v.settle = 0.2f; v.settleMs = 30;
        v.pluck = 0.1f; v.contact = 0.55f; v.strike = 0.1f; v.noiseDb = -44;
        v.pickup = 0.16f; v.pickupWidth = 0.5f; v.pickupToneHz = 2800; v.driveDb = 5; v.releaseMs = 60;
        p.outputDb = kPresetLevel[5];
        out.push_back ({ "Palm Mute", "MUTED", "Palm-muted pick: short, thick, percussive", p });
    }
    { // driven: hard contact into heavy upper-band saturation, clean low band
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 3.5f; v.damping = 0.25f; v.stiffness = 1.2f; v.tension = 0.35f; v.settle = 0.45f; v.settleMs = 50;
        v.pluck = 0.1f; v.contact = 0.8f; v.strike = 0.3f; v.noiseDb = -36;
        v.pickup = 0.1f; v.pickupWidth = 0.35f; v.pickupToneHz = 3800; v.driveDb = 24; v.releaseMs = 150;
        p.outputDb = kPresetLevel[6];
        out.push_back ({ "Grind", "DRIVEN", "Saturated upper band over an untouched fundamental", p });
    }
    { // polyphonic: stiff strings, long ring, chords and octaves
        Patch p = base(); auto& v = p.vt;
        v.sustainS = 5.0f; v.damping = 0.2f; v.stiffness = 3.0f; v.tension = 0.2f; v.settle = 0.35f; v.settleMs = 70;
        v.pluck = 0.15f; v.contact = 0.45f; v.strike = 0.15f; v.noiseDb = -44;
        v.pickup = 0.15f; v.pickupWidth = 0.4f; v.pickupToneHz = 3600; v.driveDb = 4; v.releaseMs = 300;
        p.poly = true; p.polyVoices = 6;
        p.outputDb = kPresetLevel[7];
        out.push_back ({ "Six Strings", "POLY", "Polyphonic stiff strings for chords and octaves", p });
    }
    return out;
}
} // namespace xe
