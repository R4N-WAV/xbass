// X - VANTA factory presets. Each preset is a playing situation on the same physical model (pluck, contact, pickup,
// string); the SYNTH family uses the model synthetically (harmonic string, strike excitation, fast settle = the
// "filter pluck" of classic mono synths). Sustained synth basses (808s, held subs, analog mono basses) need a synth
// source and arrive with the 0.4.0 engine.
//
// `out` (level trim, dB; stored in the preset's Level) is measured by `xrender --level` for equal short-term loudness on the reference riff and
// written back by tools/apply_levels.py; never tune it by hand.
//
// Macro convention (all presets): WEIGHT = darker/rounder <-> brighter (damping, pickup; 0 offset at 50 %),
// BITE = contact hardness + drive (0 offset at 30 %), MOTION = settle + tension (0 offset at 0 %; the mod wheel adds).
#pragma once
#include "Params.h"
#include <string>
#include <vector>

namespace xe
{
struct FactoryPreset { std::string name, category, description; Patch patch; };

namespace presetdata
{
enum Flags : int { kPoly = 1, kLegato = 2, kOneShot = 4, kGlideAlways = 8 };
struct Spec
{
    const char* name; const char* cat; const char* desc;
    float sustain, damping, stiff, tension, settle, settleMs, pluck, contact, strike, noiseDb, pickup, width, toneHz, drive, releaseMs;
    float velTone; int flags; float glideMs; float out;
};
//  name                 cat         description                                                   sust  damp  stif  tens  setl  stMs   plk   cont  strk  noise  pu     wid   tone  drv  rel   vTone fl glide  out
inline const Spec kSpecs[] = {
    { "Init",            "INIT",     "Neutral starting point: plain string, no drive, settle, tension or noise", 4.5f, 0.30f, 1.0f, 0.00f, 0.00f, 60, 0.23f, 0.50f, 0.00f, -60, 0.155f, 0.40f, 3500, 0, 180, 0.50f, 0, 0, 1.23f },
    { "Foundation",      "FINGER",   "Fingerstyle over the neck pickup: round, even, defined",     4.5f, 0.30f, 1.0f, 0.30f, 0.40f, 60,  0.23f, 0.35f, 0.15f, -40, 0.155f, 0.40f, 3500,  6, 180, 0.50f, 0, 0, 1.38f },
    { "Bridge Pick",     "PICK",     "Pick near the bridge, bridge pickup, driven upper band",      3.5f, 0.20f, 1.8f, 0.35f, 0.50f, 40,  0.07f, 0.90f, 0.20f, -32, 0.08f,  0.30f, 4200, 10, 140, 0.50f, 0, 0, 2.20f },
    { "Thumb Strike",    "SLAP",     "Struck string: hard attack that settles fast into the body", 2.5f, 0.25f, 1.5f, 0.50f, 0.80f, 25,  0.12f, 0.65f, 0.85f, -28, 0.12f,  0.35f, 4500,  9, 110, 0.80f, 0, 0, 1.89f },
    { "Low Authority",   "FINGER",   "Soft fingers mid-string, wide neck pickup: deep and solid",  3.0f, 0.47f, 0.6f, 0.20f, 0.30f, 80,  0.24f, 0.15f, 0.05f, -48, 0.22f,  0.60f, 2400,  4, 160, 0.50f, 0, 0, 0.54f },
    { "Fretless Glide",  "FRETLESS", "Legato slides on a long, singing string",                    6.5f, 0.13f, 0.5f, 0.25f, 0.25f, 120, 0.20f, 0.25f, 0.10f, -46, 0.14f,  0.40f, 3000,  3, 260, 0.50f, 2, 110, 1.97f },
    { "Palm Mute",       "MUTED",    "Palm-muted pick: short, thick, percussive",                  0.9f, 0.70f, 0.8f, 0.15f, 0.20f, 30,  0.10f, 0.55f, 0.10f, -44, 0.16f,  0.50f, 2800,  5,  60, 0.50f, 0, 0, -2.27f },
    { "Grind",           "DRIVEN",   "Saturated upper band over an untouched fundamental",         3.5f, 0.25f, 1.2f, 0.35f, 0.45f, 50,  0.10f, 0.80f, 0.30f, -36, 0.10f,  0.35f, 3800, 24, 150, 0.50f, 0, 0, 3.91f },
    { "Six Strings",     "POLY",     "Polyphonic stiff strings for chords and octaves",            5.0f, 0.20f, 3.0f, 0.20f, 0.35f, 70,  0.15f, 0.45f, 0.15f, -44, 0.15f,  0.40f, 3600,  4, 300, 0.50f, 1, 0, 1.68f },
    // ---- finger
    { "Round Wound",     "FINGER",   "Fresh roundwound strings: bright, long, articulate",         5.0f, 0.18f, 1.4f, 0.30f, 0.45f, 60,  0.21f, 0.40f, 0.15f, -38, 0.13f,  0.35f, 4200,  5, 200, 0.50f, 0, 0, 1.69f },
    { "Flat Wound",      "FINGER",   "Old flatwounds: dark, short, thumpy",                        2.2f, 0.62f, 0.5f, 0.15f, 0.20f, 90,  0.25f, 0.20f, 0.05f, -52, 0.20f,  0.50f, 2600,  3, 150, 0.40f, 0, 0, -0.33f },
    { "Jazz Neck",       "FINGER",   "Neck pickup alone: warm, hollow mids",                        4.0f, 0.34f, 1.0f, 0.25f, 0.35f, 70,  0.28f, 0.30f, 0.10f, -44, 0.24f,  0.45f, 3000,  4, 190, 0.50f, 0, 0, 1.23f },
    { "Jazz Bridge",     "FINGER",   "Bridge pickup alone: nasal growl, tight lows",               3.6f, 0.26f, 1.2f, 0.30f, 0.45f, 50,  0.12f, 0.40f, 0.15f, -40, 0.06f,  0.30f, 4400,  6, 170, 0.55f, 0, 0, 1.46f },
    { "Motown Thumb",    "FINGER",   "Thumb over a foam mute: dark, short, round",                 1.6f, 0.66f, 0.6f, 0.20f, 0.25f, 60,  0.30f, 0.05f, 0.05f, -50, 0.20f,  0.55f, 2300,  4, 120, 0.40f, 0, 0, -1.08f },
    { "Deep Pocket",     "FINGER",   "Laid-back fingers, heavy body, gentle top",                  3.2f, 0.45f, 0.8f, 0.25f, 0.30f, 70,  0.26f, 0.20f, 0.08f, -46, 0.18f,  0.50f, 2700,  5, 160, 0.50f, 0, 0, 0.68f },
    { "Studio Upright",  "FINGER",   "Upright-style pluck: slow bloom, woody, short",              2.0f, 0.55f, 0.4f, 0.35f, 0.50f, 120, 0.30f, 0.10f, 0.10f, -36, 0.30f,  0.70f, 2200,  2, 220, 0.50f, 0, 0, -0.39f },
    { "Hard Fingers",    "FINGER",   "Dug-in fingerstyle: more snap and drive with velocity",      4.0f, 0.28f, 1.3f, 0.40f, 0.50f, 45,  0.18f, 0.55f, 0.20f, -36, 0.13f,  0.35f, 3900,  9, 170, 0.80f, 0, 0, 1.37f },
    // ---- pick
    { "Punk Pick",       "PICK",     "Hard pick, driven, aggressive top",                          2.8f, 0.22f, 2.0f, 0.40f, 0.55f, 35,  0.09f, 1.00f, 0.25f, -30, 0.10f,  0.30f, 4600, 16, 110, 0.60f, 0, 0, 2.53f },
    { "Clean Pick",      "PICK",     "Clean pick attack, open and even",                           4.0f, 0.20f, 1.5f, 0.30f, 0.40f, 45,  0.10f, 0.85f, 0.15f, -34, 0.12f,  0.35f, 4000,  4, 170, 0.50f, 0, 0, 1.30f },
    { "Felt Pick",       "PICK",     "Felt pick: rounded attack, warm body",                       3.0f, 0.40f, 1.2f, 0.25f, 0.35f, 55,  0.12f, 0.60f, 0.10f, -42, 0.14f,  0.40f, 3200,  6, 150, 0.50f, 0, 0, 0.55f },
    { "Steel Key",       "PICK",     "Stiff steel string, glassy overtones",                       4.5f, 0.12f, 2.6f, 0.30f, 0.50f, 40,  0.08f, 0.95f, 0.30f, -30, 0.07f,  0.25f, 5200,  8, 190, 0.50f, 0, 0, 2.26f },
    { "Muted Pick",      "PICK",     "Pick with light palm: tight and punchy",                     1.4f, 0.55f, 1.4f, 0.25f, 0.35f, 30,  0.09f, 0.90f, 0.20f, -34, 0.10f,  0.35f, 3800,  8,  80, 0.50f, 0, 0, -0.59f },
    // ---- slap
    { "Pop Line",        "SLAP",     "Bright pop: snappy strike, fast settle",                     2.2f, 0.18f, 1.6f, 0.55f, 0.85f, 20,  0.08f, 0.80f, 0.90f, -26, 0.10f,  0.30f, 5200, 10, 100, 0.85f, 0, 0, 2.14f },
    { "Muted Slap",      "SLAP",     "Slap into a muted string: short percussive thump",           0.9f, 0.55f, 1.2f, 0.40f, 0.70f, 20,  0.12f, 0.60f, 0.80f, -28, 0.12f,  0.40f, 4200,  8,  60, 0.80f, 0, 0, -0.09f },
    { "Funk Thumb",      "SLAP",     "Thumb slap with body: groove-ready",                         2.0f, 0.30f, 1.4f, 0.45f, 0.75f, 30,  0.14f, 0.55f, 0.75f, -30, 0.13f,  0.35f, 4400,  7, 110, 0.80f, 0, 0, 0.66f },
    // ---- fretless
    { "Mwah",            "FRETLESS", "Fretless growl: slow bloom, singing sustain",                6.0f, 0.18f, 0.4f, 0.30f, 0.15f, 160, 0.22f, 0.30f, 0.10f, -50, 0.15f,  0.40f, 3600,  5, 260, 0.50f, 2, 140, 1.76f },
    { "Singing Slide",   "FRETLESS", "Long glides, bright and vocal",                              7.0f, 0.22f, 0.6f, 0.25f, 0.20f, 140, 0.18f, 0.35f, 0.10f, -48, 0.13f,  0.40f, 3800,  6, 300, 0.50f, 2, 220, 2.03f },
    { "Dark Fretless",   "FRETLESS", "Rounded fretless, deep and smooth",                          5.5f, 0.42f, 0.4f, 0.20f, 0.15f, 150, 0.26f, 0.20f, 0.05f, -52, 0.20f,  0.55f, 2600,  3, 240, 0.40f, 2, 120, 1.63f },
    // ---- muted
    { "Foam Mute",       "MUTED",    "Foam under the strings: thud and pitch, little ring",        0.6f, 0.80f, 0.6f, 0.10f, 0.20f, 30,  0.20f, 0.30f, 0.05f, -46, 0.18f,  0.50f, 2600,  4,  50, 0.50f, 0, 0, -2.93f },
    { "Dead Thump",      "MUTED",    "Fully muted: a dark thump for tight grooves",                0.4f, 0.90f, 0.5f, 0.10f, 0.10f, 30,  0.25f, 0.10f, 0.05f, -50, 0.22f,  0.60f, 2000,  3,  40, 0.40f, 0, 0, -3.21f },
    { "Staccato Pick",   "MUTED",    "Short picked notes for driving eighths",                     0.7f, 0.60f, 1.4f, 0.20f, 0.35f, 25,  0.08f, 0.90f, 0.20f, -34, 0.10f,  0.35f, 3800,  8,  50, 0.50f, 0, 0, -1.35f },
    // ---- driven
    { "Fuzz Rail",       "DRIVEN",   "Heavy fuzz on the upper band, clean sub",                    3.5f, 0.20f, 1.2f, 0.40f, 0.50f, 45,  0.10f, 0.90f, 0.35f, -34, 0.09f,  0.30f, 4000, 34, 140, 0.50f, 0, 0, 5.59f },
    { "Overdrive Finger","DRIVEN",   "Fingerstyle into a warm overdrive",                          4.0f, 0.28f, 1.0f, 0.30f, 0.40f, 60,  0.20f, 0.40f, 0.20f, -40, 0.14f,  0.40f, 3600, 18, 170, 0.60f, 0, 0, 1.53f },
    { "Tube Growl",      "DRIVEN",   "Mid growl that opens with velocity",                         3.0f, 0.32f, 1.1f, 0.35f, 0.45f, 50,  0.15f, 0.60f, 0.30f, -36, 0.12f,  0.40f, 3200, 26, 150, 0.80f, 0, 0, 2.52f },
    // ---- poly
    { "Chord Strings",   "POLY",     "Soft polyphonic strings for chords",                         6.0f, 0.30f, 2.0f, 0.15f, 0.30f, 90,  0.20f, 0.40f, 0.15f, -46, 0.16f,  0.40f, 3400,  3, 450, 0.50f, 1, 0, 1.69f },
    { "Octave Harp",     "POLY",     "Bright stiff strings, octaves and arpeggios",                5.0f, 0.15f, 3.0f, 0.20f, 0.40f, 60,  0.12f, 0.80f, 0.20f, -40, 0.10f,  0.30f, 4800,  4, 350, 0.50f, 1, 0, 1.70f },
    // ---- synth: the string as a synth voice (harmonic, strike-excited, settle = filter pluck)
    { "Square Pluck",    "SYNTH",    "Odd harmonics (centre pluck), filter-style settle",          2.5f, 0.55f, 0.0f, 0.00f, 0.90f, 140, 0.50f, 1.00f, 0.90f, -60, 0.25f,  0.10f, 5000, 14, 120, 0.60f, 0, 0, 1.33f },
    { "Saw Pluck",       "SYNTH",    "All harmonics (bridge strike), bright decay",                2.5f, 0.50f, 0.0f, 0.00f, 0.85f, 120, 0.04f, 1.00f, 1.00f, -60, 0.03f,  0.05f, 6000, 12, 120, 0.60f, 0, 0, 7.14f },
    { "Classic Mono Pluck","SYNTH",  "Mono-synth style filter pluck: fat, round, punchy",         3.0f, 0.70f, 0.0f, 0.00f, 1.00f, 220, 0.50f, 1.00f, 0.95f, -60, 0.20f,  0.10f, 3000, 20, 140, 0.70f, 0, 0, 2.09f },
    { "Rubber Pluck",    "SYNTH",    "Short, bouncy, dark pluck",                                  1.2f, 0.80f, 0.0f, 0.00f, 0.60f, 90,  0.30f, 0.50f, 0.60f, -60, 0.20f,  0.30f, 2200,  8,  90, 0.60f, 0, 0, -1.58f },
    { "Glass Pluck",     "SYNTH",    "Inharmonic, bell-like pluck",                                5.0f, 0.20f, 4.0f, 0.00f, 0.50f, 80,  0.13f, 1.00f, 0.70f, -60, 0.11f,  0.20f, 6500,  2, 300, 0.50f, 0, 0, 1.54f },
    { "Analog Stab",     "SYNTH",    "Very short, driven stab",                                    0.8f, 0.60f, 0.0f, 0.00f, 0.90f, 60,  0.50f, 1.00f, 1.00f, -60, 0.25f,  0.10f, 4000, 22,  60, 0.70f, 0, 0, 1.74f },
    { "Snap Bass",       "SYNTH",    "Hard snap into a short body",                                1.5f, 0.65f, 0.0f, 0.00f, 1.00f, 40,  0.10f, 1.00f, 0.90f, -60, 0.10f,  0.10f, 4500, 16, 100, 0.70f, 0, 0, 3.67f },
    { "Sub Pluck",       "SYNTH",    "Near-sine pluck: a decaying sub (held subs come in 0.4.0)",  6.0f, 1.00f, 0.0f, 0.00f, 0.00f, 60,  0.50f, 0.00f, 0.00f, -60, 0.35f,  1.00f, 1200,  0, 220, 0.30f, 0, 0, 1.18f },
    { "Mono Lead Bass",  "SYNTH",    "Legato synth line with glide and long decay",                6.0f, 0.45f, 0.0f, 0.00f, 0.60f, 120, 0.50f, 1.00f, 0.90f, -60, 0.25f,  0.10f, 4200, 16, 160, 0.60f, 2, 60, 3.18f },
    { "Wire Pluck",      "SYNTH",    "Thin, wiry, metallic pluck",                                 3.0f, 0.30f, 3.0f, 0.00f, 0.60f, 60,  0.05f, 1.00f, 1.00f, -60, 0.05f,  0.05f, 6000, 10, 140, 0.60f, 0, 0, 3.24f },
    { "Wooden Synth",    "SYNTH",    "Soft, woody, dark synth pluck",                              2.0f, 0.75f, 0.0f, 0.00f, 0.50f, 100, 0.40f, 0.40f, 0.40f, -60, 0.30f,  0.40f, 1800,  6, 120, 0.50f, 0, 0, -0.63f },
    { "Brass Pluck",     "SYNTH",    "Bright, saturated, horn-like attack",                        2.5f, 0.35f, 0.0f, 0.00f, 0.70f, 90,  0.50f, 1.00f, 1.00f, -60, 0.20f,  0.10f, 5000, 28, 120, 0.70f, 0, 0, 4.89f },
    { "Retro Mono",      "SYNTH",    "Glide-always mono synth bass",                               3.0f, 0.55f, 0.0f, 0.00f, 0.80f, 150, 0.45f, 1.00f, 0.85f, -60, 0.25f,  0.10f, 3600, 14, 130, 0.60f, 8, 40, 0.62f },
};
} // namespace presetdata

inline std::vector<FactoryPreset> makeFactoryPresets()
{
    using namespace presetdata;
    std::vector<FactoryPreset> out;
    for (const auto& s : kSpecs)
    {
        Patch p;
        p.macros[0] = {{ { Target::damping, 0.2f, -0.2f }, { Target::pickup, 0.03f, -0.03f } }};
        p.macros[1] = {{ { Target::contact, -0.15f, 0.35f }, { Target::driveDb, -3.0f, 7.0f } }};
        p.macros[2] = {{ { Target::settle, 0.0f, 0.5f }, { Target::tension, 0.0f, 0.5f } }};
        auto& v = p.vt;
        v.sustainS = s.sustain; v.damping = s.damping; v.stiffness = s.stiff; v.tension = s.tension; v.settle = s.settle;
        v.settleMs = s.settleMs; v.pluck = s.pluck; v.contact = s.contact; v.strike = s.strike; v.noiseDb = s.noiseDb;
        v.pickup = s.pickup; v.pickupWidth = s.width; v.pickupToneHz = s.toneHz; v.driveDb = s.drive; v.releaseMs = s.releaseMs;
        v.velTone = s.velTone;
        p.poly = (s.flags & kPoly) != 0; p.polyVoices = p.poly ? 6 : 4;
        p.legato = (s.flags & kLegato) != 0; p.oneShot = (s.flags & kOneShot) != 0;
        p.glideAlways = (s.flags & kGlideAlways) != 0; p.glideMs = s.glideMs;
        if (p.glideAlways) p.legato = true;
        v.levelDb = s.out;   // the measured trim lives in the preset's Level: the user's Output knob starts at 0 dB on every preset
        out.push_back ({ s.name, s.cat, s.desc, p });
    }
    return out;
}
// Index of a factory preset by name (-1 if absent). Startup and tests refer to presets by name, never by position.
inline int presetIndex (const std::vector<FactoryPreset>& all, const std::string& name)
{
    for (size_t i = 0; i < all.size(); ++i) if (all[i].name == name) return (int) i;
    return -1;
}
inline constexpr const char* kStartupPreset = "Foundation";   // new instances; "Init" is the neutral starting point
} // namespace xe
