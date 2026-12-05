# E5: 32 net-new 808s (X 0.5.2)

Commissioned from the VANTA research sheet (Ch. 8): eight families x four musical uses, procedural synthesis on the
existing 808 / SUSTAIN / DIGITAL sources, no samples, no copied patches. Each was authored, levelled by
`xrender --level` (same riff, same rule as every factory preset), audited for near neighbours and put on a blind reel.
**Owner listening decides**: a feature distance does not validate taste, and none of these is owner-accepted yet.

## Inventory delta by ID
Baseline 0.5.1 inventory: 100 factory presets (IDs 0..99, 14 in category 808: Clean, Long, Short Punch, Soft Round,
Vintage Boom, Glide, Phone Growl, Crunch, Clipped, Asym Knock, Double Body, Held, Square Knock, Distant). 0.5.2 appends
IDs 100..131 after every legacy preset, so host program numbers and legacy IDs are unchanged (test:
`xfeature_tests` "E5 32 new 808s appended"). No renames, no duplicate payloads (waveform check: 0 identical pairs).

| # | ID (factory index) | preset | family | role (description) | two differentiating mechanisms | velocity response (dyn / vel tone) | trim dB | voice policy | release ms | MOTION start | width at 0 / at max |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 100 | Pocket 808 | Clean centre | Dry gated accent: a short clean hit that sits in the groove | near-pure sine body (shape 0.03); 55 ms gate on a 35 % hold | 0.40 / 0.3 | +2.56 | mono, retrigger (choke) | 55 | 0 % | 0.00 / 1.00 (Width knob) |
| 2 | 101 | Low Ceiling 808 | Clean centre | Clean strike, then a soft second-harmonic bloom | inverted strike brightness (H2 blooms as tone settles, 900 ms); LP12 ceiling 1.1 kHz on the residual | 0.35 / 0.3 | +0.25 | mono legato, slides 70 ms | 280 | 0 % | 0.00 / 1.00 (Width knob) |
| 3 | 102 | Long Floor 808 | Clean centre | Sustained clean bed: holds a steady centre under the track | no drop, 90 % hold, 12 s body; LP12 220 Hz keeps every addition below -41 dB | 0.25 / 0.1 | +0.15 | mono legato, slides 90 ms | 3200 | 0 % | 0.00 / 1.00 (Width knob) |
| 4 | 103 | Switch 808 | Clean centre | Velocity decides: soft notes round, hard notes punch | velocity -> cutoff +-24 st on a 450 Hz LP12; dynamics 0.9, level bend 6 cents, 3.5 kHz strike burst | 0.90 / 1.0 | +5.50 | mono, retrigger (choke) | 130 | 0 % | 0.00 / 1.00 (Width knob) |
| 5 | 104 | Drop Hammer 808 | Deep pitch transient | Two-stage kick dive: a fast plunge, then a slow settle | 24 st / 12 ms fast drop + 100 cents / 160 ms slow settle; body saturation 0.3 | 0.40 / 0.4 | +4.20 | mono, retrigger (choke) | 160 | 0 % | 0.00 / 1.00 (Width knob) |
| 6 | 105 | Falling Glass 808 | Deep pitch transient | Bright narrow onset falling into a clean tail | saw-parity residual fully bright at the strike, settles in 60 ms; 6 kHz transient | 0.35 / 0.5 | +1.98 | mono legato, slides 80 ms | 850 | 0 % | 0.00 / 1.00 (Width knob) |
| 7 | 106 | Slow Bend 808 | Deep pitch transient | An audible sliding pitch shoulder before the body settles | 8 st over 80 ms + 60 cents over 350 ms (audible shoulder); 180 ms glide | 0.35 / 0.3 | +1.89 | mono legato, slides 180 ms | 1800 | 0 % | 0.00 / 1.00 (Width knob) |
| 8 | 107 | Stomp 808 | Deep pitch transient | Blunt low-mid impact, dark and short | LP12 700 Hz low-mid impact, 70 % punch share; true saturation, velocity -> cutoff | 0.45 / 0.4 | +7.94 | mono, retrigger (choke) | 70 | 0 % | 0.00 / 1.00 (Width knob) |
| 9 | 108 | Silt 808 | Asymmetric warm body | Even-harmonic attack that recedes as the note falls | even residual at the strike (85 ms settle) receding to body H2 -22 dB; dynamic asymmetry | 0.40 / 0.4 | +0.88 | mono legato, slides 70 ms | 450 | 0 % | 0.00 / 1.00 (Width knob) |
| 10 | 109 | Honey Coil 808 | Asymmetric warm body | Late even bloom: warmth arrives after the strike | inverted strike brightness: even bloom over 1.2 s; body saturation 0.4 | 0.35 / 0.3 | +1.04 | mono legato, slides 100 ms | 1900 | 0 % | 0.00 / 1.00 (Width knob) |
| 11 | 110 | Felt Cone 808 | Asymmetric warm body | Damped contact thud: a speaker cone hit through felt | LP12 380 Hz damped body, 450 ms decay; 900 Hz contact burst | 0.40 / 0.3 | +8.04 | mono, retrigger (choke) | 95 | 0 % | 0.00 / 1.00 (Width knob) |
| 12 | 111 | Amber Line 808 | Asymmetric warm body | Sustained velvet glide with a warm even edge | no fast drop, 60 % hold, 140 ms glide; dynamic asymmetry + body saturation | 0.30 / 0.3 | +0.41 | mono legato, slides 140 ms | 900 | 0 % | 0.00 / 1.00 (Width knob) |
| 13 | 112 | Pipe 808 | Hollow odd partials | Third-harmonic sustain: hollow and steady | odd (square-parity) residual: H3 -15 -> -18 dB, H2 -33 dB; body saturation 0.5 | 0.35 / 0.3 | +0.69 | mono legato, slides 80 ms | 640 | 0 % | 0.00 / 1.00 (Width knob) |
| 14 | 113 | Knock 808 | Hollow odd partials | Very short odd-partial onset: a hollow knock | odd residual, 400 ms body, 40 ms punch; 2 kHz 2 ms burst | 0.45 / 0.5 | +8.26 | mono, retrigger (choke) | 45 | 0 % | 0.00 / 1.00 (Width knob) |
| 15 | 114 | Cavity 808 | Hollow odd partials | Slow odd colour transfer from the third to the fifth | ladder 350 Hz, reso 0.4, +24 st filter envelope over 2.5 s (odd colour moves H3 -> H5); Sub Lock | 0.35 / 0.3 | +0.74 | mono legato, slides 90 ms | 2700 | 0 % | 0.00 / 1.00 (Width knob) |
| 16 | 115 | Reed 808 | Hollow odd partials | Upper grit that follows velocity and pressure | ladder 1.5 kHz reso 0.15 with velocity +14 st and pressure +18 st; true saturation | 0.50 / 1.0 | +1.64 | mono legato, slides 70 ms | 330 | 0 % | 0.00 / 1.00 (Width knob) |
| 17 | 116 | Gravel 808 | Driven translation | Short gritty transient, deterministic every hit | odd residual under 20 dB drive with true saturation; 8 ms 3.5 kHz burst (-16 dB) | 0.40 / 0.5 | +3.51 | mono, retrigger (choke) | 240 | 0 % | 0.00 / 1.00 (Width knob) |
| 18 | 117 | Red Meter 808 | Driven translation | Dense sustained upper drive that reads on phones | 30 dB drive, saw-parity residual, 50 % hold; true saturation | 0.35 / 0.4 | +0.32 | mono legato, slides 80 ms | 1100 | 0 % | 0.00 / 1.00 (Width knob) |
| 19 | 118 | Rim 808 | Driven translation | Dry clipped edge on the strike, then a clean centre | residual only at the strike (45 ms), body nearly pure; -22 dB click + 5 kHz burst | 0.40 / 0.5 | +4.01 | mono, retrigger (choke) | 120 | 0 % | 0.00 / 1.00 (Width knob) |
| 20 | 119 | Broadcast 808 | Driven translation | Compact steady upper partials over a locked centre | band-pass 700 Hz on the residual with Sub Lock (compact H3..H7 over a locked centre); body saturation | 0.35 / 0.3 | +0.39 | mono legato, slides 70 ms | 510 | 0 % | 0.00 / 1.00 (Width knob) |
| 21 | 120 | Latch 808 | Tight stops | Abrupt clean choke on note-off | pure held body (80 % hold); 30 ms gate release | 0.30 / 0.2 | +0.50 | mono, retrigger (choke) | 30 | 0 % | 0.00 / 1.00 (Width knob) |
| 22 | 121 | Heel 808 | Tight stops | Softer body under a noisy heel tap | LP12 1.2 kHz soft body; 6 ms 1.8 kHz noisy tap (-24 dB) | 0.40 / 0.4 | +4.76 | mono, retrigger (choke) | 85 | 0 % | 0.00 / 1.00 (Width knob) |
| 23 | 122 | Zip 808 | Tight stops | Very fast pitch snap with a quick recovery to centre | 12 st in 5 ms + 100 cents over 45 ms recovery; level bend 12 cents (see deviation note) | 0.40 / 0.4 | +4.72 | mono, retrigger (choke) | 180 | 0 % | 0.00 / 1.00 (Width knob) |
| 24 | 123 | Skip 808 | Tight stops | Springy rearticulation for 16th-note phrases | odd residual, 9 st / 12 ms; level bend 16 cents (springy re-strike), 60 ms release | 0.45 / 0.4 | +6.90 | mono, retrigger (choke) | 60 | 0 % | 0.00 / 1.00 (Width knob) |
| 25 | 124 | Afterglow 808 | Extended tails | Clean body that keeps singing after an early note-off | 6 st drop, body falls to a 50 % hold; 6.5 s release (rings on after an early note-off) | 0.30 / 0.2 | +0.82 | mono legato, slides 80 ms | 6500 | 0 % | 0.00 / 1.00 (Width knob) |
| 26 | 125 | Ember 808 | Extended tails | High grit at the strike that fades down into sub | bright strike residual settling over 2.5 s into a pure 10 s body; true saturation | 0.35 / 0.4 | +0.71 | mono legato, slides 90 ms | 4800 | 0 % | 0.00 / 1.00 (Width knob) |
| 27 | 126 | Night Rail 808 | Extended tails | Slow upper beating above a stable centre, long tail | SUSTAIN source: residual layer detuned 7 cents (slow upper beating), drift 0.15; width 0.35 above 240 Hz | 0.30 / 0.3 | -1.91 | mono legato, slides 100 ms | 8500 | 0 % | 0.35 / 1.00 (Width knob) |
| 28 | 127 | Undertow 808 | Extended tails | Long decaying low second-harmonic shoulder | 15 s body, H2 shoulder from asymmetric drive + body saturation 0.5; 12 s release | 0.30 / 0.3 | +0.08 | mono legato, slides 120 ms | 12000 | 0 % | 0.00 / 1.00 (Width knob) |
| 29 | 128 | Spool 808 | Animated / digital hybrid | Shared upper wow, like a slightly stretched tape | MOTION starts at 45 % (shared upper tape wow, H1 steady); drift 0.25 | 0.35 / 0.3 | +0.99 | mono legato, slides 90 ms | 780 | 45 % | 0.00 / 1.00 (Width knob) |
| 30 | 129 | Fold Line 808 | Animated / digital hybrid | Gently evolving odd spectrum on a steady centre | odd residual swept by a free LFO (0.35 Hz) on growl 0.45 | 0.35 / 0.3 | +0.72 | mono legato, slides 80 ms | 370 | 0 % | 0.00 / 1.00 (Width knob) |
| 31 | 130 | Twin Rail 808 | Animated / digital hybrid | Wide upper partials around a steady mono centre | SUSTAIN source: residual layer detuned 12 cents; width 0.70 above 220 Hz (mono centre exact) | 0.35 / 0.3 | -2.38 | mono legato, slides 90 ms | 1600 | 0 % | 0.70 / 1.00 (Width knob) |
| 32 | 131 | Pixel Drop 808 | Animated / digital hybrid | Band-limited stepped upper colour over a falling sub | DIGITAL keys frames (stepped upper colour, 3 ms crossfades), 12 st drop; formants 0.45 | 0.40 / 0.4 | +1.14 | mono, retrigger (choke) | 210 | 0 % | 0.00 / 1.00 (Width knob) |

Every new 808 keeps the factory macro convention (WEIGHT 50 %, BITE 30 %, MOTION 0 % unless listed) with the E10
performance layers. Width at max is the user's Width knob (0..1); the mono sum stays exact at any width (E11).

## Deviations from the sheet (recorded, not hidden)
- **Zip** asks for "fast upward pitch recovery from below". The 808 pitch drop is 0..36 st downward and its host range
  cannot change without breaking automation in saved projects. Zip instead snaps 12 st in 5 ms with a 100-cent, 45 ms
  recovery and a level-coupled bend. A true from-below start needs a new appended parameter; owner decision.
- Night Rail and Twin Rail use the SUSTAIN source (the resonant 808 source has no detuned layer); both keep the 808
  pitch drop and category. Pixel Drop uses the DIGITAL source.
- Pitch-onset ranges and gate releases follow the sheet; the release values are exactly the sheet's starting points.

## Checks (actual runs)
- `xfeature_tests`: appended order and unique names; default macros at C1..C5 velocity 127 finite and below the
  safety knee (worst -1.7 dBFS, Pixel Drop); H1 within 12 cents after the designed settle (worst +5.7 cents, Stomp);
  eight extreme macro combinations finite and within full scale. **At WEIGHT 1 + BITE 1, velocity 127, Knock, Zip and
  Pixel Drop reach the output safety knee** (soft ceiling, not a clip; same class as the legacy Stab Bass / Bright Keys
  Bass note in KNOWN_RISKS).
- Alias / clip under fast bends at the highest tested key (C5): finite and within bounds in the same run.
- Levels: `xrender --level` trims (riff). On the reel's shorter phrase the level-match gains are -0.65 .. +0.08 dB relative to the shipped trims.

## Near-neighbour audit
`xrender --neighbours audio_tests/v0.5.2/e5 reel` -> `audio_tests/v0.5.2/e5/NEIGHBOURS.md`, `features.csv`.
46 808s (14 legacy + 32 new) x E1/A1/E2 x velocity 70/120 x held/staccato. Features: pitch at 10/30/100 ms, H2..H6
re H1 at onset and body, attack crest, upper-noise share, 40-120 / 120-350 / 350-1500 Hz shares, gated T20/T40,
transient duration, upper modulation depth; robust-scaled, capped, groups weighted equally, median over conditions, and
a second ranking without the tail. Reference: the legacy bank's own nearest-neighbour distances (25th percentile).
First draft: 6 pairs inside the legacy spacing (Long Floor/Afterglow 0.06, Pocket/Switch, Zip/Distant, Pocket/Latch,
Silt/Asym Knock, Honey Coil/Cavity). Revoiced along their intended differences; now 0 flagged, 0 identical payloads.

## Listening
- `audio_tests/v0.5.2/e5/reel_new808.wav`: all 32 on one phrase, seeded random order, level-matched to -16 dBFS
  short-term; answer key `reel_KEY.txt` (open after listening).
- `audio_tests/v0.5.2/e5/pairXX_ABAB.wav`: the 8 nearest pairs, A B A B on the same phrase, labels randomized; key
  `pairs_KEY.txt`. Pass: the listener names a musical distinction beyond gain, name and length; otherwise revoice.
- Native (unmatched) levels: load the presets in the plugin (trims as shipped).
