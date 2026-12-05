// X - factory presets. Three tables:
//   kSpecs       VANTA STRING (0.3.x library, unchanged names, categories and sounds: saved projects keep their sound)
//   kSynthSpecs  VANTA 808 / SUSTAIN / DIGITAL sources (0.4.0): 808, SUB, ANALOG, DIGITAL categories
//   kScmeSpecs   SCME engine (the six MODAL presets of X 0.2, restored)
// The STRING SYNTH family uses the string model synthetically (harmonic string, strike excitation, fast settle = a
// "filter pluck"); sustained synth basses live in the 0.4.0 synth sources.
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
    { "Sub Pluck",       "SYNTH",    "Near-sine string pluck: a decaying sub (held subs: SUB)",  6.0f, 1.00f, 0.0f, 0.00f, 0.00f, 60,  0.50f, 0.00f, 0.00f, -60, 0.35f,  1.00f, 1200,  0, 220, 0.30f, 0, 0, 1.18f },
    { "Mono Lead Bass",  "SYNTH",    "Legato synth line with glide and long decay",                6.0f, 0.45f, 0.0f, 0.00f, 0.60f, 120, 0.50f, 1.00f, 0.90f, -60, 0.25f,  0.10f, 4200, 16, 160, 0.60f, 2, 60, 3.18f },
    { "Wire Pluck",      "SYNTH",    "Thin, wiry, metallic pluck",                                 3.0f, 0.30f, 3.0f, 0.00f, 0.60f, 60,  0.05f, 1.00f, 1.00f, -60, 0.05f,  0.05f, 6000, 10, 140, 0.60f, 0, 0, 3.24f },
    { "Wooden Synth",    "SYNTH",    "Soft, woody, dark synth pluck",                              2.0f, 0.75f, 0.0f, 0.00f, 0.50f, 100, 0.40f, 0.40f, 0.40f, -60, 0.30f,  0.40f, 1800,  6, 120, 0.50f, 0, 0, -0.63f },
    { "Brass Pluck",     "SYNTH",    "Bright, saturated, horn-like attack",                        2.5f, 0.35f, 0.0f, 0.00f, 0.70f, 90,  0.50f, 1.00f, 1.00f, -60, 0.20f,  0.10f, 5000, 28, 120, 0.70f, 0, 0, 4.89f },
    { "Retro Mono",      "SYNTH",    "Glide-always mono synth bass",                               3.0f, 0.55f, 0.0f, 0.00f, 0.80f, 150, 0.45f, 1.00f, 0.85f, -60, 0.25f,  0.10f, 3600, 14, 130, 0.60f, 8, 40, 0.62f },
};

// ---- 0.4.0 synth sources. gen: 1 = 808 (resonant), 2 = SUSTAIN, 3 = DIGITAL. wave: 0 sine 1 tri 2 saw 3 square 4 pulse;
// table: 0 hollow 1 wood 2 nasal 3 glass 4 keys; filter: 0 off 1 LP12 2 ladder 3 BP; ph: 0 reset 1 free.
// Times in ms unless marked s; shape/env/hold/punch/asym/reso/key/detune-layer/sub/drift/color 0..1; drive dB; out = measured trim (dB).
struct SynthSpec
{
    const char* name; const char* cat; const char* desc;
    int gen, wave, table; float shape, shapeEnv, toneMs, drop, dropMs, tail, tailMs, punch, punchMs, decayS, hold, attackMs, clickDb, drive, asym;
    int filter; float cutoff, reso, fenv, fdecayMs, key; int lock; float detune, layer, sub, drift; int ph; float color, releaseMs, dynamics, velTone;
    int flags; float glideMs; float out;
};
//  name                 cat       desc                                                        g wv tb shape senv  tone  drop dropT tail tailT punch punT decay hold  atk  click drv  asym  f  cut    res  fenv fdec  key lk det lay  sub  drft ph col  rel  dyn  vtn  fl glide out
inline const SynthSpec kSynthSpecs[] = {
    // ---- 808: resonant body, two-speed pitch drop, energy decay; mono legato slides unless one-shot
    { "Clean 808",       "808",    "Long clean 808: firm drop, pure body, slides on overlap",   1, 0, 0, 0.08f, 0.0f,  220, 9.0f, 9,  18, 90,  0.25f,110, 3.5f, 0.0f, 0,  -60,  3, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  140, 0.35f, 0.3f, 2, 70, 2.07f },
    { "Long 808",        "808",    "Eight-second tail with a slow growl that fades first",       1, 0, 0, 0.12f, 0.2f,  400, 7.0f, 10, 25, 120, 0.15f,120, 8.0f, 0.0f, 0,  -60,  6, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  220, 0.35f, 0.3f, 2, 80, 1.06f },
    { "Short Punch 808", "808",    "Tight, punchy, short: for fast trap patterns",               1, 0, 0, 0.15f, 0.3f,  120, 12.0f,7,  20, 70,  0.55f, 70, 0.9f, 0.0f, 0,  -26,  8, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,   90, 0.40f, 0.4f, 0, 0, 6.02f },
    { "Soft Round 808",  "808",    "Gentle drop, rounded top, no click",                         1, 0, 0, 0.00f, 0.0f,  200, 4.0f, 12, 10, 120, 0.10f,140, 2.5f, 0.0f, 2,  -60,  0, 0.0f, 1,  900, 0.0f, 0,  300, 0.2f, 1, 0,  0,   0,   0,   0, 0,  160, 0.30f, 0.2f, 2, 60, 1.78f },
    { "Vintage Boom",    "808",    "Drum-machine style one-shot: beater click, short boom",      1, 0, 0, 0.05f, 0.0f,  150, 3.0f, 18, 30, 150, 0.30f, 90, 1.8f, 0.0f, 0,  -30,  2, 0.0f, 1,  600, 0.15f,0,  300, 0.0f, 1, 0,  0,   0,   0,   0, 0,  200, 0.45f, 0.3f, 4, 0, 3.13f },
    { "Glide 808",       "808",    "Melodic 808 with long legato slides",                        1, 0, 0, 0.15f, 0.1f,  300, 6.0f, 8,  15, 90,  0.20f,110, 4.0f, 0.0f, 0,  -60,  6, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  160, 0.35f, 0.3f, 2, 140, 1.78f },
    { "Phone Growl 808", "808",    "Harmonic growl that carries on small speakers",              1, 2, 0, 0.55f, 0.6f,  350, 8.0f, 8,  20, 100, 0.25f,110, 3.0f, 0.0f, 0,  -60, 14, 0.3f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  150, 0.35f, 0.4f, 2, 80, 1.40f },
    { "Crunch 808",      "808",    "Saturated 808 with even-harmonic crunch",                    1, 0, 0, 0.30f, 0.3f,  250, 9.0f, 8,  20, 90,  0.40f,100, 2.2f, 0.0f, 0,  -40, 22, 0.45f,0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  140, 0.35f, 0.5f, 2, 70, 2.56f },
    { "Clipped 808",     "808",    "Hard-driven, near-square 808 for aggressive mixes",          1, 2, 0, 0.40f, 0.5f,  300, 10.0f,6,  25, 90,  0.30f,100, 2.5f, 0.0f, 0,  -60, 34, 0.15f,0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  140, 0.30f, 0.5f, 2, 70, 1.54f },
    { "Asym Knock 808",  "808",    "Asymmetric knock: punchy even harmonics, short body",        1, 0, 0, 0.20f, 0.4f,  120, 9.0f, 6,  10, 80,  0.45f, 80, 1.6f, 0.0f, 0,  -24, 16, 1.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  110, 0.40f, 0.5f, 0, 0, 3.74f },
    { "Double Body 808", "808",    "Two-stage decay: loud shoulder, then a long body",           1, 0, 0, 0.10f, 0.2f,  250, 5.0f, 10, 40, 200, 0.60f,250, 6.0f, 0.0f, 0,  -60,  5, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  200, 0.35f, 0.3f, 2, 90, 3.44f },
    { "Held 808",        "808",    "Held variant: the body settles to a steady level while held",1, 0, 0, 0.12f, 0.2f,  250, 7.0f, 8,  15, 90,  0.30f,110, 1.2f, 0.55f,0,  -60,  5, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  180, 0.35f, 0.3f, 2, 80, 1.61f },
    { "Square Knock 808","808",    "Odd-harmonic growl through a snapping ladder filter",        1, 3, 0, 0.45f, 0.5f,  150, 8.0f, 7,  15, 80,  0.35f, 90, 1.4f, 0.0f, 0,  -40, 10, 0.0f, 2, 1800, 0.2f, 24, 120, 0.3f, 1, 0,  0,   0,   0,   0, 0,  120, 0.40f, 0.4f, 0, 0, 3.53f },
    { "Distant 808",     "808",    "Dark, deep, far away: almost pure sub",                      1, 0, 0, 0.10f, 0.0f,  300, 5.0f, 14, 20, 150, 0.15f,150, 5.0f, 0.0f, 3,  -60,  2, 0.0f, 1,  300, 0.0f, 0,  300, 0.0f, 1, 0,  0,   0,   0,   0, 0,  300, 0.30f, 0.2f, 2, 90, 1.39f },
    // ---- SUB: held sine-based subs (never fade while the key is down)
    { "Sine Sub",        "SUB",    "Pure sine sub, held, clean release",                         2, 0, 0, 0.00f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 3,  -60,  0, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,   80, 0.30f, 0.0f, 0, 0, 0.11f },
    { "Warm Sub",        "SUB",    "Sine with second and third harmonic support",                2, 0, 0, 0.50f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 3,  -60,  4, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  100, 0.30f, 0.2f, 0, 0, -0.11f },
    { "Fat Sub",         "SUB",    "Thick sub: strong low harmonics, gentle asymmetric drive",   2, 0, 0, 1.00f, 0.0f,  120, 0.0f, 6,  0,  80,  0.10f,100, 1.5f, 0.9f, 3,  -60,  8, 0.2f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  100, 0.30f, 0.3f, 0, 0, -0.49f },
    { "Deep Pulse Sub",  "SUB",    "Square sub under a low filter; fundamental locked",          2, 4, 0, 0.00f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 3,  -60,  0, 0.0f, 1,  260, 0.1f, 0,  300, 0.3f, 1, 0,  0,   0,   0,   0, 0,   90, 0.30f, 0.2f, 0, 0, -0.30f },
    { "Rounded Tri Sub", "SUB",    "Triangle sub, free-running phase, slight drift",             2, 1, 0, 0.50f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 3,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0.15f,1,0,  100, 0.30f, 0.2f, 0, 0, 0.01f },
    { "Legato Sub",      "SUB",    "Sine sub for sliding lines: overlap to glide",               2, 0, 0, 0.20f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 3,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 1,  120, 0.30f, 0.2f, 2, 90, 0.09f },
    { "Octave Sub",      "SUB",    "Sine plus a phase-locked octave below",                      2, 0, 0, 0.30f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 3,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0.6f,0,   0, 0,  100, 0.30f, 0.2f, 0, 0, -1.33f },
    { "Pluck Sub",       "SUB",    "Sub with a warm harmonic attack that settles to a held tone",       2, 0, 0, 0.50f, 0.5f,   90, 0.0f, 6,  0,  80,  0.30f, 90, 0.6f, 0.6f, 1,  -60,  4, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  100, 0.40f, 0.4f, 0, 0, 1.71f },
    { "Reese Sub",       "SUB",    "Detuned saw layer over a locked, beat-free sub",             2, 2, 0, 0.30f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 4,  -60,  6, 0.0f, 2,  700, 0.1f, 0,  300, 0.4f, 1, 14, 1.0f,0,   0.3f,1, 0,  150, 0.30f, 0.3f, 0, 0, -2.93f },
    // ---- ANALOG: analog-inspired mono basses (not an emulation of any instrument)
    { "Warm Saw",        "ANALOG", "Warm ladder-filtered saw, drifting, free-running",           2, 2, 0, 0.50f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 0.8f, 1,  -60,  6, 0.0f, 2,  900, 0.25f,20, 300, 0.5f, 0, 0,  0,   0,   0.2f,1, 0,  110, 0.50f, 0.4f, 0, 0, 0.61f },
    { "Hollow Pulse",    "ANALOG", "30 % pulse, hollow and round",                              2, 4, 0, 0.50f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 0.9f, 1,  -60,  4, 0.0f, 1, 1400, 0.1f, 12, 250, 0.5f, 0, 0,  0,   0,   0.2f,1, 0,  110, 0.50f, 0.4f, 0, 0, -1.54f },
    { "Ladder Growl",    "ANALOG", "Resonant ladder sweep with drive: a growling mono bass",    2, 2, 0, 0.70f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 0.85f,1,  -60, 12, 0.0f, 2,  400, 0.6f, 36, 220, 0.5f, 0, 0,  0,   0,   0.1f,1, 0,  120, 0.50f, 0.5f, 0, 0, 0.45f },
    { "Filtered Tri",    "ANALOG", "Soft triangle under a gentle low-pass",                     2, 1, 0, 0.50f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 1.0f, 2,  -60,  2, 0.0f, 1, 1200, 0.0f, 0,  300, 0.4f, 0, 0,  0,   0,   0.1f,1, 0,  110, 0.40f, 0.2f, 0, 0, 0.02f },
    { "Detuned Saw",     "ANALOG", "Two saws' worth of motion, one clean fundamental",          2, 2, 0, 0.50f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 0.9f, 1,  -60,  6, 0.0f, 2, 1100, 0.2f, 18, 300, 0.5f, 1, 9,  0.7f,0,   0.25f,1,0,  120, 0.50f, 0.4f, 0, 0, -3.44f },
    { "Elastic Pluck",   "ANALOG", "Snappy filter pluck that decays to a soft hold",            2, 2, 0, 0.60f, 0.0f,  120, 0.0f, 6,  0,  80,  0.20f, 80, 0.45f,0.35f,0,  -60,  6, 0.0f, 2,  250, 0.45f,48, 160, 0.5f, 0, 0,  0,   0,   0.1f,0, 0,   90, 0.55f, 0.5f, 0, 0, 3.84f },
    { "Acid Line",       "ANALOG", "Squelchy resonant saw line with constant glide",            2, 2, 0, 0.60f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 0.6f, 0.5f, 0,  -60, 10, 0.0f, 2,  300, 0.8f, 42, 180, 0.5f, 0, 0,  0,   0,   0.05f,1,0,   80, 0.50f, 0.6f, 8, 60, 2.23f },
    { "Square Mono",     "ANALOG", "Woody square through a light ladder",                       2, 3, 0, 0.50f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 0.9f, 1,  -60,  4, 0.0f, 2,  800, 0.15f,20, 250, 0.5f, 0, 0,  0,   0,   0.15f,1,0,  110, 0.50f, 0.4f, 0, 0, 1.21f },
    { "Brass Mono",      "ANALOG", "Slow-opening brassy saw with a swell",                      2, 2, 0, 0.80f, 0.2f,  300, 0.0f, 6,  0,  80,  0.00f,120, 1.2f, 0.85f,12, -60,  8, 0.0f, 1,  600, 0.1f, 30, 400, 0.5f, 0, 0,  0,   0,   0.2f,1, 0,  140, 0.50f, 0.4f, 0, 0, -3.20f },
    { "Round Ladder",    "ANALOG", "Triangle-to-saw blend, round resonant ladder",              2, 1, 0, 0.90f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 0.9f, 1,  -60,  4, 0.0f, 2,  700, 0.3f, 14, 300, 0.5f, 0, 0,  0,   0,   0.25f,1,0,  120, 0.45f, 0.3f, 0, 0, 2.68f },
    { "Bite Saw",        "ANALOG", "Bright band-passed saw over an untouched fundamental",      2, 2, 0, 1.00f, 0.0f,  120, 0.0f, 6,  0,  80,  0.00f,120, 1.0f, 0.9f, 1,  -60,  8, 0.0f, 3,  900, 0.3f, 12, 200, 0.5f, 1, 0,  0,   0,   0.1f,1, 0,  110, 0.50f, 0.5f, 0, 0, -1.77f },
    { "Stab Bass",       "ANALOG", "Narrow pulse stab: short, percussive, resonant",            2, 4, 0, 0.90f, 0.0f,  120, 0.0f, 6,  0,  80,  0.20f, 60, 0.25f,0.25f,0,  -60,  6, 0.0f, 2,  500, 0.35f,40,  90, 0.5f, 0, 0,  0,   0,   0,   0, 0,   80, 0.55f, 0.5f, 0, 0, 0.25f },
    // ---- DIGITAL: original procedural spectral frames (no sampled or proprietary material)
    { "Hollow Digital",  "DIGITAL","Hollow odd-harmonic digital bass with a bright attack",     3, 0, 0, 0.00f, 0.0f,   40, 0.0f, 6,  0,  80,  0.10f,120, 1.5f, 0.7f, 0,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.25f,110,0.50f, 0.4f, 0, 0, -0.55f },
    { "Wood Keys",       "DIGITAL","Woody knock attack into a round body",                      3, 0, 1, 0.00f, 0.0f,   50, 0.0f, 6,  0,  80,  0.20f,120, 1.8f, 0.3f, 0,  -30,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.3f, 140,0.50f, 0.4f, 0, 0, 0.96f },
    { "Nasal Lead Bass", "DIGITAL","Formant-rich nasal bass that cuts through",                 3, 0, 2, 0.30f, 0.0f,   40, 0.0f, 6,  0,  80,  0.00f,120, 1.5f, 0.8f, 0,  -60,  4, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.2f, 110,0.50f, 0.4f, 0, 0, 0.07f },
    { "Glass Octave",    "DIGITAL","Glossy octave-rich tone with a slow detuned shimmer",       3, 0, 3, 0.50f, 0.0f,   40, 0.0f, 6,  0,  80,  0.00f,120, 2.0f, 0.75f,0,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 4,  0.3f,0,   0,   0, 0.1f, 160,0.50f, 0.3f, 0, 0, -3.26f },
    { "Keyboard Sub",    "DIGITAL","Bright key attack that rounds into a sub",                  3, 0, 4, 0.00f, 0.0f,   40, 0.0f, 6,  0,  80,  0.10f,120, 2.0f, 0.5f, 0,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,    120,0.50f, 0.3f, 0, 0, -0.03f },
    { "Workstation Pick","DIGITAL","Picked digital bass: contact click, quick settle",          3, 0, 1, 0.20f, 0.0f,   25, 0.0f, 6,  0,  80,  0.20f, 90, 1.0f, 0.4f, 0,  -22,  4, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.4f, 100,0.55f, 0.5f, 0, 0, 1.53f },
    { "Lo-Fi Digital",   "DIGITAL","Narrow-bandwidth hollow tone, darker up the keys",          3, 0, 0, 0.60f, 0.0f,   40, 0.0f, 6,  0,  80,  0.00f,120, 1.5f, 0.8f, 0,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.8f, 110,0.50f, 0.3f, 0, 0, -0.59f },
    { "Bright Keys Bass","DIGITAL","Keys family held on a brighter frame",                      3, 0, 4, 1.00f, 0.0f,   80, 0.0f, 6,  0,  80,  0.00f,120, 1.5f, 0.8f, 0,  -60,  3, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.15f,110,0.50f, 0.4f, 0, 0, -0.35f },
    { "Digital Slap",    "DIGITAL","Fast nasal attack, contact snap, short body",               3, 0, 2, 0.50f, 0.0f,   20, 0.0f, 6,  0,  80,  0.40f, 70, 0.7f, 0.35f,0,  -18,  6, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.2f,  90,0.60f, 0.5f, 0, 0, 3.06f },
    { "Soft Digital",    "DIGITAL","Round keys tone through a soft low-pass",                   3, 0, 4, 0.20f, 0.0f,   60, 0.0f, 6,  0,  80,  0.00f,120, 1.5f, 0.8f, 1,  -60,  0, 0.0f, 1, 1500, 0.0f, 0,  300, 0.4f, 0, 0,  0,   0,   0,   0, 0.5f, 130,0.45f, 0.3f, 0, 0, 0.13f },
};

// ---- 0.5.2 (E5): 32 net-new 808s from the commissioning sheet (VANTA research Ch. 8), eight families x four uses.
// Appended after every legacy preset so host program numbers and stored IDs of the 0.5.1 bank are unchanged. Releases are
// the sheet's gate starting points (12 s law). Trims start at 0 and are measured by `xrender --level` like every preset.
// Mechanisms the spec columns cannot carry (0.5.1 body/transient switches, width, macro start positions) are in kExtras052.
//  name                 cat       desc                                                        g wv tb shape senv  tone  drop dropT tail tailT punch punT decay hold  atk  click drv  asym  f  cut    res  fenv fdec  key lk det lay  sub  drft ph col  rel  dyn  vtn  fl glide out
inline const SynthSpec kSynthSpecs052[] = {
    // clean centre: low harmonic residual
    { "Pocket 808",      "808",    "Dry gated accent: a short clean hit that sits in the groove",1, 0, 0, 0.03f, 0.2f,   90, 3.0f, 6,  5,  40,  0.30f, 60, 1.2f, 0.35f,0,  -60,  2, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,   55, 0.40f, 0.3f, 0, 0, 0.0f },
    { "Low Ceiling 808", "808",    "Clean strike, then a soft second-harmonic bloom",            1, 0, 0, 0.22f,-0.9f,  900, 2.0f, 14, 10, 90,  0.05f,110, 4.5f, 0.40f,0,  -60, 12, 1.0f, 1, 1100, 0.0f, 0,  300, 0.3f, 1, 0,  0,   0,   0,   0, 0,  280, 0.35f, 0.3f, 2, 70, 0.0f },
    { "Long Floor 808",  "808",    "Sustained clean bed: holds a steady centre under the track", 1, 0, 0, 0.02f, 0.0f,  300, 0.0f, 20, 0,  120, 0.00f,140,12.0f, 0.90f,0,  -60,  1, 0.0f, 1,  220, 0.0f, 0,  300, 0.0f, 1, 0,  0,   0,   0,   0, 0, 3200, 0.25f, 0.1f, 2, 90, 0.0f },
    { "Switch 808",      "808",    "Velocity decides: soft notes round, hard notes punch",        1, 0, 0, 0.20f, 0.6f,  140, 7.0f, 6,  15, 70,  0.60f, 60, 1.6f, 0.0f, 0,  -30,  6, 0.0f, 1,  450, 0.0f, 0,  300, 0.5f, 1, 0,  0,   0,   0,   0, 0,  130, 0.90f, 1.0f, 0, 0, 0.0f },
    // deep pitch-transient drum
    { "Drop Hammer 808", "808",    "Two-stage kick dive: a fast plunge, then a slow settle",     1, 0, 0, 0.15f, 0.4f,  150, 24.0f,12, 100,160, 0.50f, 90, 1.8f, 0.0f, 0,  -34, 10, 0.2f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  160, 0.40f, 0.4f, 0, 0, 0.0f },
    { "Falling Glass 808","808",   "Bright narrow onset falling into a clean tail",              1, 2, 0, 0.10f, 1.0f,   60, 16.0f,20, 30, 90,  0.25f,100, 3.0f, 0.0f, 0,  -60, 12, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  850, 0.35f, 0.5f, 2, 80, 0.0f },
    { "Slow Bend 808",   "808",    "An audible sliding pitch shoulder before the body settles",  1, 0, 0, 0.12f, 0.2f,  300, 8.0f, 80, 60, 350, 0.20f,120, 3.5f, 0.0f, 0,  -60,  6, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0, 1800, 0.35f, 0.3f, 2, 180, 0.0f },
    { "Stomp 808",       "808",    "Blunt low-mid impact, dark and short",                       1, 0, 0, 0.30f, 0.3f,  120, 12.0f,30, 20, 80,  0.70f, 60, 0.7f, 0.0f, 0,  -28, 14, 0.3f, 1,  700, 0.0f, 0,  300, 0.3f, 1, 0,  0,   0,   0,   0, 0,   70, 0.45f, 0.4f, 0, 0, 0.0f },
    // asymmetric warm body
    { "Silt 808",        "808",    "Even-harmonic attack that recedes as the note falls",        1, 0, 0, 0.04f, 1.0f,   85, 6.0f, 10, 15, 90,  0.15f,100, 3.5f, 0.45f,0,  -60, 3, 1.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  450, 0.40f, 0.4f, 2, 70, 0.0f },
    { "Honey Coil 808",  "808",    "Late even bloom: warmth arrives after the strike",           1, 0, 0, 0.35f,-0.7f, 1200, 3.0f, 30, 10, 120, 0.15f,120, 4.0f, 0.0f, 0,  -60, 14, 1.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0, 1900, 0.35f, 0.3f, 2, 100, 0.0f },
    { "Felt Cone 808",   "808",    "Damped contact thud: a speaker cone hit through felt",       1, 0, 0, 0.20f, 0.3f,  100, 9.0f, 8,  15, 60,  0.55f, 70, 0.45f,0.0f, 0,  -36,  8, 0.6f, 1,  380, 0.0f, 0,  300, 0.2f, 1, 0,  0,   0,   0,   0, 0,   95, 0.40f, 0.3f, 0, 0, 0.0f },
    { "Amber Line 808",  "808",    "Sustained velvet glide with a warm even edge",               1, 0, 0, 0.20f, 0.0f,  400, 0.0f, 50, 15, 150, 0.10f,140, 5.0f, 0.60f,0,  -60,  9, 0.7f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  900, 0.30f, 0.3f, 2, 140, 0.0f },
    // hollow odd partials
    { "Pipe 808",        "808",    "Third-harmonic sustain: hollow and steady",                  1, 3, 0, 0.22f, 0.4f,  150, 2.0f, 18, 10, 90,  0.15f,120, 4.0f, 0.50f,0,  -60, 10, 0.12f,0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  640, 0.35f, 0.3f, 2, 80, 0.0f },
    { "Knock 808",       "808",    "Very short odd-partial onset: a hollow knock",               1, 3, 0, 0.45f, 0.8f,   40, 7.0f, 6,  10, 50,  0.50f, 40, 0.40f,0.0f, 0,  -36,  6, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,   45, 0.45f, 0.5f, 0, 0, 0.0f },
    { "Cavity 808",      "808",    "Slow odd colour transfer from the third to the fifth",       1, 3, 0, 0.45f,-0.3f, 2500, 3.0f, 25, 10, 150, 0.15f,150, 6.0f, 0.0f, 0,  -60,  8, 0.0f, 2,  350, 0.40f,24, 2500,0.6f, 1, 0,  0,   0,   0,   0, 0, 2700, 0.35f, 0.3f, 2, 90, 0.0f },
    { "Reed 808",        "808",    "Upper grit that follows velocity and pressure",              1, 3, 0, 0.30f, 0.2f,  250, 4.0f, 35, 10, 90,  0.25f,100, 2.5f, 0.0f, 0,  -60, 16, 0.0f, 2, 1500, 0.15f,0,  300, 0.5f, 1, 0,  0,   0,   0,   0, 0,  330, 0.50f, 1.0f, 2, 70, 0.0f },
    // driven translation on small speakers
    { "Gravel 808",      "808",    "Short gritty transient, deterministic every hit",            1, 3, 0, 0.55f, 0.6f,  120, 13.0f,7,  20, 70,  0.40f, 80, 1.2f, 0.0f, 0,  -60, 20, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  240, 0.40f, 0.5f, 0, 0, 0.0f },
    { "Red Meter 808",   "808",    "Dense sustained upper drive that reads on phones",           1, 2, 0, 0.60f, 0.2f,  600, 5.0f, 20, 15, 90,  0.20f,110, 3.0f, 0.50f,0,  -60, 30, 0.3f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0, 1100, 0.35f, 0.4f, 2, 80, 0.0f },
    { "Rim 808",         "808",    "Dry clipped edge on the strike, then a clean centre",        1, 2, 0, 0.04f, 1.0f,   45, 10.0f,9,  15, 70,  0.50f, 60, 1.8f, 0.0f, 0,  -22, 18, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  120, 0.40f, 0.5f, 0, 0, 0.0f },
    { "Broadcast 808",   "808",    "Compact steady upper partials over a locked centre",         1, 3, 0, 0.45f, 0.0f,  300, 1.0f, 48, 10, 90,  0.15f,120, 2.5f, 0.60f,0,  -60, 14, 0.0f, 3,  700, 0.2f, 0,  300, 0.5f, 1, 0,  0,   0,   0,   0, 0,  510, 0.35f, 0.3f, 2, 70, 0.0f },
    // tight stops and pitched percussion
    { "Latch 808",       "808",    "Abrupt clean choke on note-off",                             1, 0, 0, 0.00f, 0.0f,  120, 1.5f, 5,  5,  60,  0.10f, 80, 3.0f, 0.80f,0,  -60,  1, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,   30, 0.30f, 0.2f, 0, 0, 0.0f },
    { "Heel 808",        "808",    "Softer body under a noisy heel tap",                         1, 0, 0, 0.10f, 0.0f,  150, 5.0f, 20, 10, 80,  0.30f, 90, 0.8f, 0.0f, 0,  -60,  4, 0.2f, 1, 1200, 0.0f, 0,  300, 0.4f, 1, 0,  0,   0,   0,   0, 0,   85, 0.40f, 0.4f, 0, 0, 0.0f },
    { "Zip 808",         "808",    "Very fast pitch snap with a quick recovery to centre",       1, 2, 0, 0.25f, 0.6f,   80, 12.0f,5,  100,45,  0.40f, 70, 1.0f, 0.0f, 0,  -42,  8, 0.3f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  180, 0.40f, 0.4f, 0, 0, 0.0f },
    { "Skip 808",        "808",    "Springy rearticulation for 16th-note phrases",              1, 3, 0, 0.20f, 0.5f,  100, 9.0f, 12, 30, 50,  0.50f, 50, 0.6f, 0.0f, 0,  -40,  6, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,   60, 0.45f, 0.4f, 0, 0, 0.0f },
    // extended tails
    { "Afterglow 808",   "808",    "Clean body that keeps singing after an early note-off",      1, 0, 0, 0.10f, 0.2f,  300, 6.0f, 18, 10, 90,  0.15f,120, 3.0f, 0.50f,0,  -60,  6, 0.4f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0, 6500, 0.30f, 0.2f, 2, 80, 0.0f },
    { "Ember 808",       "808",    "High grit at the strike that fades down into sub",           1, 2, 0, 0.08f, 0.9f, 2500, 8.0f, 30, 20, 150, 0.20f,150,10.0f, 0.0f, 0,  -60, 18, 0.2f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0, 4800, 0.35f, 0.4f, 2, 90, 0.0f },
    { "Night Rail 808",  "808",    "Slow upper beating above a stable centre, long tail",        2, 2, 0, 0.30f, 0.0f,  300, 2.0f, 75, 10, 200, 0.10f,150, 8.0f, 0.35f,0,  -60,  6, 0.0f, 1, 1400, 0.0f, 0,  300, 0.5f, 1, 7, 0.5f, 0,   0.15f,1, 0, 8500, 0.30f, 0.3f, 2, 100, 0.0f },
    { "Undertow 808",    "808",    "Long decaying low second-harmonic shoulder",                 1, 0, 0, 0.25f, 0.4f, 2000, 5.0f, 40, 15, 200, 0.10f,160,15.0f, 0.50f,0,  -60, 10, 0.9f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,12000, 0.30f, 0.3f, 2, 120, 0.0f },
    // animated / digital hybrid
    { "Spool 808",       "808",    "Shared upper wow, like a slightly stretched tape",           1, 2, 0, 0.30f, 0.2f,  400, 4.0f, 20, 10, 100, 0.20f,110, 4.0f, 0.30f,0,  -60,  8, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0.25f,0, 0,  780, 0.35f, 0.3f, 2, 90, 0.0f },
    { "Fold Line 808",   "808",    "Gently evolving odd spectrum on a steady centre",            1, 3, 0, 0.30f, 0.0f,  400, 6.0f, 30, 10, 90,  0.20f,110, 3.0f, 0.40f,0,  -60, 10, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0,  370, 0.35f, 0.3f, 2, 80, 0.0f },
    { "Twin Rail 808",   "808",    "Wide upper partials around a steady mono centre",           2, 2, 0, 0.35f, 0.0f,  300, 2.0f, 40, 10, 150, 0.15f,140, 6.0f, 0.60f,0,  -60,  6, 0.0f, 1, 2200, 0.0f, 0,  300, 0.5f, 1, 12, 0.5f, 0,  0,   1, 0, 1600, 0.35f, 0.3f, 2, 90, 0.0f },
    { "Pixel Drop 808",  "808",    "Band-limited stepped upper colour over a falling sub",       3, 0, 4, 0.40f, 0.0f,   90, 12.0f,10, 20, 90,  0.20f,100, 2.0f, 0.0f, 2,  -60,  5, 0.0f, 0, 8000, 0.0f, 0,  300, 0.5f, 0, 0,  0,   0,   0,   0, 0.6f, 210, 0.40f, 0.4f, 0, 0, 0.0f },
};

// Mechanisms beyond the spec columns, per new 808 (two differentiating mechanisms per patch; see the E5 inventory).
struct Extra052
{
    const char* name;
    float bodySat = 0, levelBend = 0, transDb = -60, transMs = 4, transTone = 2500, velCut = 0, pressCut = 0;
    int asymMode = 0, driveType = 0;
    float lfoRate = 0, lfoGrowl = 0, lfoCut = 0, width = 0, widthCut = 160, motion = 0, formant = 0;
};
inline const Extra052 kExtras052[] = {
    //  name               bodySat lvlBend transDb tMs tTone  velCut press  asymM drvT lfoHz growl lfoCut width wCut motion formant
    { "Switch 808",          0,     6,    -26,   3, 3500,  24,    0,    0,    0 },
    { "Drop Hammer 808",   0.3f,    0,    -60,   4, 2500,   0,    0,    0,    0 },
    { "Falling Glass 808",   0,     0,    -32,   3, 6000,   0,    0,    0,    0 },
    { "Stomp 808",           0,     0,    -60,   4, 2500,  12,    0,    0,    1 },
    { "Silt 808",            0,     0,    -60,   4, 2500,   0,    0,    1,    0 },
    { "Honey Coil 808",    0.4f,    0,    -60,   4, 2500,   0,    0,    0,    0 },
    { "Felt Cone 808",       0,     0,    -34,   6,  900,   0,    0,    0,    0 },
    { "Amber Line 808",    0.3f,    0,    -60,   4, 2500,   0,    0,    1,    0 },
    { "Pipe 808",          0.5f,    0,    -60,   4, 2500,   0,    0,    0,    0 },
    { "Knock 808",           0,     0,    -30,   2, 2000,   0,    0,    0,    0 },
    { "Reed 808",            0,     0,    -60,   4, 2500,  14,   18,    0,    1 },
    { "Gravel 808",          0,     0,    -16,   8, 3500,   0,    0,    0,    1 },
    { "Red Meter 808",       0,     0,    -60,   4, 2500,   0,    0,    0,    1 },
    { "Rim 808",             0,     0,    -26,   2, 5000,   0,    0,    0,    0 },
    { "Broadcast 808",     0.3f,    0,    -60,   4, 2500,   0,    0,    0,    0 },
    { "Heel 808",            0,     0,    -24,   6, 1800,   0,    0,    0,    0 },
    { "Zip 808",             0,    12,    -60,   4, 2500,   0,    0,    0,    0 },
    { "Skip 808",            0,    16,    -36,   2, 3000,   0,    0,    0,    0 },
    { "Ember 808",           0,     0,    -60,   4, 2500,   0,    0,    0,    1 },
    { "Night Rail 808",      0,     0,    -60,   4, 2500,   0,    0,    0,    0,  0,    0,    0,  0.35f, 240 },
    { "Undertow 808",      0.5f,    0,    -60,   4, 2500,   0,    0,    1,    0 },
    { "Spool 808",           0,     0,    -60,   4, 2500,   0,    0,    0,    0,  0,    0,    0,    0,  160, 0.45f },
    { "Fold Line 808",       0,     0,    -60,   4, 2500,   0,    0,    0,    0, 0.35f, 0.45f, 0,    0,  160 },
    { "Twin Rail 808",       0,     0,    -60,   4, 2500,   0,    0,    0,    0,  0,    0,    0,  0.70f, 220 },
    { "Pixel Drop 808",      0,     0,    -60,   4, 2500,   0,    0,    0,    0,  0,    0,    0,    0,  160,  0,  0.45f },
};

// ---- SCME (X 0.2 MODAL presets, values as shipped in db0549b; the trim is Output, as in 0.2, re-measured)
struct ScmeSpec
{
    const char* name; const char* desc;
    int modes; float pluck, pickup, attackTilt, bodyTilt, transientMs, inharm, t60, t60Min, damping, dampCurve, oddEven, drive, cutoff, releaseMs, velBright;
    int flags; float glideMs; float out;
};
inline const ScmeSpec kScmeSpecs[] = {
    { "Modal Finger",  "Finger-plucked modal string: soft attack, round body",       24, 0.22f, 0.16f, 12,  7, 40, 0.0f,     3.0f, 0.25f, 0.25f, 1.2f, 0, 4,  6000, 160, 0.5f, 0, 0, -8.68f },
    { "Steel Pick",    "Bridge pick, stiff string, driven attack",                   32, 0.08f, 0.08f, 16,  9, 20, 0.00025f, 2.5f, 0.08f, 0.5f,  1.2f, 0, 10, 9000, 120, 0.5f, 0, 0, -7.87f },
    { "Thumb Pop",     "Percussive bright strike, quick decay to a dark body",       28, 0.12f, 0.10f, 18,  4, 10, 0.0f,     1.8f, 0.06f, 0.8f,  1.0f, 0, 14, 11000, 90, 0.8f, 0, 0, -4.26f },
    { "Fretless Line", "Legato glide, long hollow ring",                             24, 0.30f, 0.20f,  9,  6, 80, 0.0f,     6.0f, 0.3f,  0.12f, 1.5f, 4, 3,  5000, 220, 0.5f, 2, 110, -6.05f },
    { "Muted Dub",     "Palm-muted, deep and short",                                 20, 0.22f, 0.18f,  8,  2, 20, 0.0f,     0.9f, 0.05f, 0.5f,  1.0f, 0, 6,  1800,  80, 0.5f, 0, 0, -3.79f },
    { "Iron Strings",  "Polyphonic stretched-string body",                           24, 0.18f, 0.12f, 15,  8, 40, 0.0004f,  4.0f, 0.2f,  0.3f,  1.4f, 0, 2,  12000, 300, 0.5f, 1, 0, -9.66f },
};
} // namespace presetdata

// ---- 0.5.1 preset settings and trims. The tables above are the voicing data (their `out` column is superseded by
// kTrims051). Trims: measured by `xrender --level` on the current engine, written by `tools/apply_levels.py`. Never by hand.
struct Trim051 { const char* name; float out; };
// BEGIN kTrims051
inline const Trim051 kTrims051[] = {
    { "Init", 1.23f },
    { "Foundation", 1.37f },
    { "Bridge Pick", 2.20f },
    { "Thumb Strike", 1.89f },
    { "Low Authority", 0.53f },
    { "Fretless Glide", 1.98f },
    { "Palm Mute", -2.27f },
    { "Grind", 3.91f },
    { "Six Strings", 1.67f },
    { "Round Wound", 1.68f },
    { "Flat Wound", -0.34f },
    { "Jazz Neck", 1.22f },
    { "Jazz Bridge", 1.47f },
    { "Motown Thumb", -1.08f },
    { "Deep Pocket", 0.68f },
    { "Studio Upright", -0.39f },
    { "Hard Fingers", 1.38f },
    { "Punk Pick", 2.53f },
    { "Clean Pick", 1.30f },
    { "Felt Pick", 0.55f },
    { "Steel Key", 2.26f },
    { "Muted Pick", -0.59f },
    { "Pop Line", 2.14f },
    { "Muted Slap", -0.09f },
    { "Funk Thumb", 0.66f },
    { "Mwah", 1.76f },
    { "Singing Slide", 2.03f },
    { "Dark Fretless", 1.63f },
    { "Foam Mute", -2.93f },
    { "Dead Thump", -3.21f },
    { "Staccato Pick", -1.35f },
    { "Fuzz Rail", 5.59f },
    { "Overdrive Finger", 1.54f },
    { "Tube Growl", 2.52f },
    { "Chord Strings", 1.69f },
    { "Octave Harp", 1.70f },
    { "Square Pluck", 1.33f },
    { "Saw Pluck", 7.14f },
    { "Classic Mono Pluck", 2.09f },
    { "Rubber Pluck", -1.58f },
    { "Glass Pluck", 1.54f },
    { "Analog Stab", 1.74f },
    { "Snap Bass", 3.67f },
    { "Sub Pluck", 1.18f },
    { "Mono Lead Bass", 3.18f },
    { "Wire Pluck", 3.24f },
    { "Wooden Synth", -0.63f },
    { "Brass Pluck", 4.89f },
    { "Retro Mono", 0.62f },
    { "Clean 808", 2.07f },
    { "Long 808", 1.06f },
    { "Short Punch 808", 6.02f },
    { "Soft Round 808", 1.78f },
    { "Vintage Boom", 3.13f },
    { "Glide 808", 1.78f },
    { "Phone Growl 808", 1.29f },
    { "Crunch 808", 2.55f },
    { "Clipped 808", 1.48f },
    { "Asym Knock 808", 3.74f },
    { "Double Body 808", 3.44f },
    { "Held 808", 1.62f },
    { "Square Knock 808", 3.38f },
    { "Distant 808", 1.39f },
    { "Sine Sub", 0.11f },
    { "Warm Sub", -0.11f },
    { "Fat Sub", -0.49f },
    { "Deep Pulse Sub", -0.27f },
    { "Rounded Tri Sub", 0.01f },
    { "Legato Sub", 0.09f },
    { "Octave Sub", -1.33f },
    { "Pluck Sub", 1.71f },
    { "Reese Sub", -3.33f },
    { "Warm Saw", -1.32f },
    { "Hollow Pulse", -1.56f },
    { "Ladder Growl", -2.30f },
    { "Filtered Tri", 0.01f },
    { "Detuned Saw", -3.83f },
    { "Elastic Pluck", 1.83f },
    { "Acid Line", -0.19f },
    { "Square Mono", -0.30f },
    { "Brass Mono", -3.18f },
    { "Round Ladder", -0.30f },
    { "Bite Saw", -1.97f },
    { "Stab Bass", 0.93f },
    { "Hollow Digital", -0.57f },
    { "Wood Keys", 0.96f },
    { "Nasal Lead Bass", 0.06f },
    { "Glass Octave", -3.26f },
    { "Keyboard Sub", -0.18f },
    { "Workstation Pick", 1.53f },
    { "Lo-Fi Digital", -0.60f },
    { "Bright Keys Bass", -0.35f },
    { "Digital Slap", 3.06f },
    { "Soft Digital", 0.12f },
    { "Modal Finger", -8.68f },
    { "Steel Pick", -7.87f },
    { "Thumb Pop", -4.26f },
    { "Fretless Line", -6.05f },
    { "Muted Dub", -3.79f },
    { "Iron Strings", -9.66f },
    { "Pocket 808", 2.56f },
    { "Low Ceiling 808", 0.25f },
    { "Long Floor 808", 0.15f },
    { "Switch 808", 5.50f },
    { "Drop Hammer 808", 4.20f },
    { "Falling Glass 808", 1.98f },
    { "Slow Bend 808", 1.89f },
    { "Stomp 808", 7.94f },
    { "Silt 808", 0.88f },
    { "Honey Coil 808", 1.04f },
    { "Felt Cone 808", 8.04f },
    { "Amber Line 808", 0.41f },
    { "Pipe 808", 0.69f },
    { "Knock 808", 8.26f },
    { "Cavity 808", 0.74f },
    { "Reed 808", 1.64f },
    { "Gravel 808", 3.51f },
    { "Red Meter 808", 0.32f },
    { "Rim 808", 4.01f },
    { "Broadcast 808", 0.39f },
    { "Latch 808", 0.50f },
    { "Heel 808", 4.76f },
    { "Zip 808", 4.72f },
    { "Skip 808", 6.90f },
    { "Afterglow 808", 0.82f },
    { "Ember 808", 0.71f },
    { "Night Rail 808", -1.91f },
    { "Undertow 808", 0.08f },
    { "Spool 808", 0.99f },
    { "Fold Line 808", 0.72f },
    { "Twin Rail 808", -2.38f },
    { "Pixel Drop 808", 1.14f }
};
// END kTrims051
inline void applyEngine051 (FactoryPreset& pr)
{
    Patch& p = pr.patch;
    if (p.engine == EngineKind::vanta && p.generator != Generator::string)
    {
        // the owner's round-1 preference (Sub Lock on, strongly) applied to the resonant ANALOG / SUB presets the handoff named
        static const char* lockOn[] = { "Warm Saw", "Ladder Growl", "Acid Line", "Elastic Pluck", "Square Mono", "Round Ladder",
                                        "Stab Bass", "Brass Mono", "Hollow Pulse", "Filtered Tri" };
        for (const char* n : lockOn) if (pr.name == n) p.sy.subLock = true;
    }
    // companion gate (phone band >= -20 dB at 0.10 and 0.35 s, E1): the growl darkened within 350 ms; 1500 ms keeps it
    // (measured -15.1 / -19.5 dB; sub share -0.5 / -0.2 dB). Growl amount unchanged.
    if (pr.name == "Phone Growl 808") p.sy.toneMs = 1500.0f;
    if (p.engine == EngineKind::vanta && p.generator == Generator::string && pr.category == "FINGER")
        p.vt.finger = 0.6f;       // alternating fingers on the fingerstyle presets
    for (const auto& t : kTrims051)
        if (pr.name == t.name)
        {
            if (p.engine == EngineKind::scme) p.outputDb = t.out; else p.vt.levelDb = t.out;
        }
}

// ---- 0.5.2 (E4): release by role. In 0.5.1 every synth preset released in 80..300 ms (T40 40..200 ms), so a held 808, a
// pad-like key and a stab all stopped alike. Release is now the 12 s law (ReleaseLaw.h) measured from the level at
// note-off, so these values are the audible tails: one-shots and stabs short, sustained bass medium, 808 bodies and
// keys long. String and MODAL presets keep their physical release (unchanged).
struct Release052 { const char* name; float ms; };
inline const Release052 kRelease052[] = {
    // 808 (Vintage Boom is a one-shot: its release is unused)
    { "Clean 808", 650 }, { "Long 808", 2400 }, { "Short Punch 808", 120 }, { "Soft Round 808", 900 }, { "Glide 808", 1200 },
    { "Phone Growl 808", 500 }, { "Crunch 808", 380 }, { "Clipped 808", 260 }, { "Asym Knock 808", 160 }, { "Double Body 808", 1800 },
    { "Held 808", 3500 }, { "Square Knock 808", 90 }, { "Distant 808", 5000 },
    // SUB
    { "Sine Sub", 180 }, { "Warm Sub", 260 }, { "Fat Sub", 320 }, { "Deep Pulse Sub", 220 }, { "Rounded Tri Sub", 280 }, { "Legato Sub", 450 },
    { "Octave Sub", 240 }, { "Pluck Sub", 140 }, { "Reese Sub", 600 },
    // ANALOG
    { "Warm Saw", 300 }, { "Hollow Pulse", 260 }, { "Ladder Growl", 220 }, { "Filtered Tri", 340 }, { "Detuned Saw", 650 },
    { "Elastic Pluck", 140 }, { "Acid Line", 150 }, { "Square Mono", 240 }, { "Brass Mono", 480 }, { "Round Ladder", 380 },
    { "Bite Saw", 200 }, { "Stab Bass", 90 },
    // DIGITAL
    { "Hollow Digital", 900 }, { "Wood Keys", 1400 }, { "Nasal Lead Bass", 300 }, { "Glass Octave", 2600 }, { "Keyboard Sub", 700 },
    { "Workstation Pick", 1100 }, { "Lo-Fi Digital", 450 }, { "Bright Keys Bass", 1800 }, { "Digital Slap", 140 }, { "Soft Digital", 2000 },
};
inline void applyEngine052 (FactoryPreset& pr)
{
    if (pr.patch.engine != EngineKind::vanta || pr.patch.generator == Generator::string) return;
    for (const auto& r : kRelease052) if (pr.name == r.name) pr.patch.vt.releaseMs = r.ms;
    for (const auto& x : presetdata::kExtras052)
        if (pr.name == x.name)
        {
            auto& p = pr.patch; auto& y = p.sy;
            y.bodySat = x.bodySat; y.levelBendCents = x.levelBend; y.transDb = x.transDb; y.transMs = x.transMs;
            y.transToneHz = x.transTone; y.velCutSemis = x.velCut; y.asymMode = x.asymMode; y.driveType = x.driveType;
            y.formant = x.formant;
            p.mod.pressCutSemis = x.pressCut;
            if (x.lfoRate > 0) { p.mod.lfoRateHz = x.lfoRate; p.mod.lfoGrowl = x.lfoGrowl; p.mod.lfoCutSemis = x.lfoCut; p.mod.lfoKeySync = false; }
            p.width = x.width; p.widthCutHz = x.widthCut; p.motion = x.motion;
        }
}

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
    auto addSynth = [&out] (const SynthSpec& s)
    {
        Patch p;
        p.generator = (Generator) s.gen;
        auto& y = p.sy; auto& v = p.vt;
        y.wave = (SynthWave) s.wave; y.table = (DigitalTable) s.table; y.shape = s.shape; y.shapeEnv = s.shapeEnv; y.toneMs = s.toneMs;
        y.dropSemis = s.drop; y.dropMs = s.dropMs; y.tailCents = s.tail; y.tailMs = s.tailMs; y.punch = s.punch; y.punchMs = s.punchMs;
        y.decayS = s.decayS; y.sustain = s.hold; y.attackMs = s.attackMs; y.clickDb = s.clickDb; y.asym = s.asym;
        y.filter = (SynthFilter) s.filter; y.cutoffHz = s.cutoff; y.reso = s.reso; y.fenvSemis = s.fenv; y.fdecayMs = s.fdecayMs; y.keyTrack = s.key;
        y.subLock = s.lock != 0; y.detuneCents = s.detune; y.layer = s.layer; y.sub = s.sub; y.drift = s.drift;
        y.phase = s.ph ? PhasePolicy::free : PhasePolicy::reset; y.color = s.color;
        v.driveDb = s.drive; v.releaseMs = s.releaseMs; v.dynamics = s.dynamics; v.velTone = s.velTone; v.levelDb = s.out;
        p.poly = (s.flags & kPoly) != 0; p.polyVoices = p.poly ? 6 : 4;
        p.legato = (s.flags & kLegato) != 0; p.oneShot = (s.flags & kOneShot) != 0;
        p.glideAlways = (s.flags & kGlideAlways) != 0; p.glideMs = s.glideMs;
        if (p.glideAlways) p.legato = true;
        // macro conventions (0 offset at the preset's macro position: WEIGHT 50 %, BITE 30 %, MOTION 0 %)
        // 0.5.2 (E10): each macro keeps its 0.5.1 move and gains a performance layer (Target::syWeight / syBite / syMotion),
        // zero at the preset's macro position (WEIGHT 50 %, BITE 30 %, MOTION 0 %), so the presets sound as voiced there.
        if (p.generator == Generator::resonant)
        {   // WEIGHT: body length + lean <-> dense harmonics; BITE: drive + growl + residual; MOTION: tape wobble + a little drop
            p.macros[0] = {{ { Target::syDecay, -0.4f, 0.4f }, { Target::syWeight, -1.0f, 1.0f } }};
            p.macros[1] = {{ { Target::driveDb, -4.5f, 10.5f }, { Target::syShape, -0.15f, 0.35f }, { Target::syBite, -0.42857143f, 1.0f } }};
            p.macros[2] = {{ { Target::syMotion, 0.0f, 1.0f }, { Target::syDrop, 0.0f, 2.0f } }};
        }
        else
        {   // WEIGHT: filter cutoff + lean <-> dense harmonics; BITE: drive + resonance + residual; MOTION: tape wobble + shape
            p.macros[0] = {{ { Target::syCutoff, -12.0f, 12.0f }, { Target::syWeight, -1.0f, 1.0f } }};
            p.macros[1] = {{ { Target::driveDb, -4.5f, 10.5f }, { Target::syReso, -0.06f, 0.14f }, { Target::syBite, -0.42857143f, 1.0f } }};
            p.macros[2] = {{ { Target::syMotion, 0.0f, 1.0f }, { Target::syShape, 0.0f, p.generator == Generator::digital ? 0.3f : 0.2f } }};
        }
        out.push_back ({ s.name, s.cat, s.desc, p });
    };
    for (const auto& s : kSynthSpecs) addSynth (s);
    for (const auto& s : kScmeSpecs)
    {
        Patch p;
        p.engine = EngineKind::scme;
        p.legato = false; p.glideMs = 0;
        // X 0.2 SCME macro convention: WEIGHT body tilt, BITE attack tilt + drive, MOTION ring + pluck
        p.macros[0] = {{ { Target::scBodyTilt, -5, 5 } }};
        p.macros[1] = {{ { Target::scAttackTilt, -3, 7 }, { Target::scDriveDb, -3, 7 } }};
        p.macros[2] = {{ { Target::scDecayScale, 0, 1.0f }, { Target::scPluck, 0, 0.12f } }};
        auto& c = p.sc;
        c.modes = s.modes; c.pluck = s.pluck; c.pickup = s.pickup; c.attackTiltDb = s.attackTilt; c.bodyTiltDb = s.bodyTilt;
        c.transientMs = s.transientMs; c.inharmonicity = s.inharm; c.t60Base = s.t60; c.t60Min = s.t60Min; c.damping = s.damping;
        c.dampingCurve = s.dampCurve; c.oddEvenDb = s.oddEven; c.driveDb = s.drive; c.cutoffHz = s.cutoff; c.releaseMs = s.releaseMs;
        c.velBright = s.velBright;
        p.outputDb = s.out;   // as in X 0.2: SCME's Modal Level sits before its saturator, so the measured trim is the (post) Output
        p.poly = (s.flags & kPoly) != 0; p.polyVoices = p.poly ? 6 : 4;
        p.legato = (s.flags & kLegato) != 0; p.glideMs = s.glideMs;
        out.push_back ({ s.name, "MODAL", s.desc, p });
    }
    for (const auto& s : kSynthSpecs052) addSynth (s);   // 0.5.2 (E5): appended, legacy order unchanged
    for (auto& pr : out) { applyEngine051 (pr); applyEngine052 (pr); }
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
