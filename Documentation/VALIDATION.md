# VANTA — validation

## X 0.5.2 candidate (2026-12-05) — this container (Linux, GCC; not the reference machine, not FL Studio)

| item | result |
|---|---|
| xtests / xsynth_tests / xlab_tests | 47/47, 32/32, 27/27 (`audio_tests/v0.5.2/*.txt`) |
| xevent_tests (E1 / E7) | 38/38 |
| xfeature_tests (E6 / E4 / E11 / E10 / E5) | 63/63 |
| xuitest state (Xvfb) | 57/57: 116 parameters, release lanes, v6 load, A4 gestures, browser, tube, drawer |
| golden 0.5.1 → 0.5.2 | strings 49 and SCME 6 bit-identical; 45 synth presets changed by design; 32 new (`audio_tests/v0.5.2/golden.csv`) |
| E5 near-neighbour audit | 46 808s, 944 pairs with a new 808, 0 below the legacy spacing, 0 identical |
| E2 dyad intermodulation | together = alone within 0.1 dB, 13 families |
| Not run | FL Studio / Reaper checklist, Windows UI capture, owner listening, reference-machine timing |

## X 0.5.1, one engine (2026-12-05) — this container
Engine Model switch and older-state migration removed (D-044). xtests 47/47, xsynth_tests 32/32, xlab_tests 27/27 (the
ladder-default identity check went with the legacy defaults; the choke check now measures the old voice alone), 0.5.1
golden 100/100 bit-identical, xuitest state: pass (113 parameters, states of versions 2–5 load the startup preset,
incomplete current states fill defaults). The 0.4.0 / 0.3.1 golden packs are no longer checked.

## X 0.5.1 (2026-12-04) — this container (not the reference machine)

| item | result |
|---|---|
| xtests / xsynth_tests / xlab_tests (Release) | 47/47, 32/32, 28/28 (`audio_tests/v0.5.1/*.txt`) |
| ASan/UBSan | 47/47, 32/32, 28/28; 0.5.1 golden 100/100 and legacy 100/100 bit-identical under sanitizers |
| golden: 0.5.1 library | new baseline `audio_tests/v0.5.1/golden.csv` |
| golden: legacy library (old projects) | 0.4.0 100/100 and 0.3.1 49/49 bit-identical |
| xuitest state / soak (Linux) | 34/34 (incl. v4 → v5 migration over a dirty instance, RELEASE binding, tail); soak pass |
| STRING alias, bright A4 +24 dB, BH 44.1 / 48 kHz | 0.4.0 59.6 / 70.2 → 0.5.1 96.1 / 94.0 dB; +36 dB 48.4 → 76.1 dB |
| Ladder Hold, stock E1 fixture, r 0–1 | ≤ 0.34 dB fundamental change (0.4.0: −6.3 dB) |
| Phone Growl 808 phone band (0.10 / 0.35 s) | −15.1 / −19.5 dB (gate ≥ −20) |
| Riff peak after the 0.5.1 trims (rendered) | max −3.00 dBFS |
| Macro audit | 54 / 100 presets lose > 1 dB somewhere (0.5.0: 58); 0 hit the ceiling (0.5.0: 3) |
| Callback p99, 8 voices 48k/64 (container) | Saturate 137–149 µs, H48 106–137 µs, deadline 1333 µs (`cost_container.csv`) |
| Not run | reference-machine benchmark, owner blind round, FL Studio / Reaper checks |

## X 0.5.0 candidate (2026-12-04) — this container only

Machine: cloud Linux container, Intel Xeon @ 2.30 GHz (4 logical), GCC 13.3.0, `-O3 -DNDEBUG -ffp-contract=off`
(`audio_tests/v0.5.0/baseline/identity.txt`). **Not the reference machine.** The companion's baseline check used GCC 14.2.

| item | result |
|---|---|
| xtests / xsynth_tests (Release) | 47/47, 32/32 |
| xlab_tests (Release) | 15/15 (ladder K=0 reduction, Newton vs bisection 9.9e-11, unity DC, zero-input decay, defaults bit-identical, H48 quadrature, fundamental exact at 36 dB, pre/post null, feasible-gain vs brute force, share cap, envelope asymmetry, expanded lock, host tail on 100 presets) |
| golden 0.3.1 (49) / 0.4.0 (100) | bit-identical / bit-identical |
| companion E1 band table (Crunch / Phone Growl, 3 windows) | reproduced to 0.001 dB (`baseline/e1bands.csv`) |
| handoff ladder fixture (saw E1 400 Hz, key 0, Lock off) | reproduced: −13.40 / −16.09 / −18.04 / −19.32 dBFS; fixture = SUSTAIN saw shape 0.5 |
| companion scalar ladder table | reproduced within 0.001 dB |
| handoff historical 150–1000 Hz E1 shares | **not reproduced**: the fixture is not in the repository; five explicit fixtures in `baseline/history.csv` bracket but do not match Clean 808 / Phone Growl / Crunch |

Ladder, drive, listening and preset-audit records: `audio_tests/v0.5.0/{ladder,drive,listening,presets}/`.
Plugin build, state, soak and sanitizer records: section below (filled from actual runs only).

## X 0.4.0 (2026-12-04)

Linux container (Ubuntu 24.04, GCC 13.3, Xeon @ 2.10 GHz shared 4 vCPU), JUCE at the pinned submodule, Windows via
GitHub Actions (`windows-latest`, MSVC). Every number below comes from a run in this session; files in
`audio_tests/v0.4.0/` (candidate) and `audio_tests/baseline_0.3.1/` (recorded on the untouched 0.3.1 engine, fc0b8ac,
before any 0.4.0 change).

| Check | Result |
|---|---|
| `xtests` (0.3.x string suite, unchanged expectations) | **47 / 47 PASS** — Release, ASan+UBSan, and Windows MSVC (CI) |
| `xsynth_tests` (new: 808 / SUSTAIN / DIGITAL / SCME / transitions) | **32 / 32 PASS** — Release and ASan+UBSan (Linux); added to the Windows CI job |
| Golden regression: 49 legacy presets (riff + held E1 + A2, float hashes) | **49 / 49 bit-identical** to 0.3.1 (Release and ASan builds); `tools/golden_compare.py`, also in CI |
| `xuitest state` | **28 / 28 PASS**: 85 parameters round-trip, v3 -> v4 migration (over 808 / SCME / SUSTAIN instances, bit-identical), engine/source presets round-trip, presets keep Tune/Octave/power, all 100 presets load and play in bounds, power, octave, v2 rejection |
| `xuitest soak` (editor pages rebuilt on source changes, presets across all sources, audio thread running) | **PASS** (60 cycles x 6 pages, 26 014 concurrent audio blocks, Xvfb) |
| Plugin build Linux (VST3 + Standalone, Release, LTO) | builds; no warnings from X sources |
| Windows x64 MSVC, CI run 47314566620 (commit b41a65b, 85 parameters, 100 presets) | **PASS**: build, static-CRT check, `xtests` 47 / 47, Steinberg validator **47 / 47 standard + 537 / 537 extensive**, X Setup tests |
| Windows MSVC + Linux runner, CI run 47315101362 (commit e90b1fd) | **PASS**: MSVC `xtests` 47 / 47, `xsynth_tests` 29 / 29 (the 3 later checks run in later CI runs), validator **47 / 47 + 537 / 537**; Linux runner ASan/UBSan `xtests` 47 / 47, `xsynth_tests` 29 / 29, **golden 49 / 49 bit-identical on GitHub's machine** |
| Steinberg validator on Linux | **not run** here: building the downloaded VST3 SDK locally was not permitted in this session; CI (Windows) result above |
| `xuitest soak` under ThreadSanitizer (0.4.0 build) | **PASS, 0 ThreadSanitizer warnings** (12 cycles x 6 pages, 37 914 concurrent audio blocks) |
| DAW hosts (FL Studio, Reaper, ...) | **not tested** — none available |
| Human listening | **not done** — `audio_tests/v0.4.0/listening/` (12 riffs, 6 blind level-matched pairs + key); full pack from CI or `xrender --listen <dir>` |

### Analytical / numerical results (`audio_tests/v0.4.0/xsynth_tests.txt`)

| R§ | Check | Measured |
|---|---|---|
| 5.2 | 808 pitch trajectory vs independent phase integral (12 st / 8 ms + 40 ct / 90 ms, A1) | worst 0.037 cent per period (vs a reference without the output DC blocker: 2.87 cent) |
| 5.3 | Energy reservoir envelope vs closed form | worst 0.008 dB, 0.02-0.9 s |
| 5.4 | 808 residual harmonics vs `0.6 k^-beta(t)/n_ref` | worst 0.016 dB; growl k4 -20.3 dB (50 ms) -> -27.5 dB (1.2 s) re fundamental |
| 5.5 | Reset policy repeats / free retrigger | step = single strike, repeat level within 0.35 dB; free: step 1.56x held (pitch change) |
| 6 | Held 20 s E1 sub | 0.00000 dB change 2 s -> 19 s; release to < -180 dBFS |
| 6.1 | Saw table harmonics k = 2..24 vs 1/k | worst 0.009 dB |
| 6.1 | Bright saw notes 84 / 96 / 103, harmonic-to-rest (Blackman-Harris) | 91.8 / 94.2 / 94.5 dB |
| 8.2 | Drive 0-36 dB on an E1 808: fundamental change / alias | 0.0000 dB / 96.9 dB |
| 8.2 | Projection table vs 4096-point quadrature | max 4e-5 |
| — | Tuning: A4 = 432 Hz; static f0 notes 23-72 x 44.1/48/96 kHz | 432.0000 Hz; worst 0.0001 cent |
| — | Block sizes 1/17/64/256/1024 (808, SUSTAIN, DIGITAL, SCME) | bit-identical |
| — | Allocation during storms on all sources + switches | 0 |
| — | Finite / bounded / silent: all families x filters x drive 0/36 x 44.1/192 kHz | max 1.000 (ceiling), silent after release |
| — | Latency: synth pad, SCME decimator | 16 samples each (SCME was 15.5 in 0.2) |
| 5.5 | Note-off + note-on on the same sample (808, SUSTAIN): > 1 kHz content at the restrike vs a fresh onset | -29.9 vs -30.2 dB / -32.3 vs -34.0 dB re note peak; repeat level within 0.33 dB |
| — | Poly DIGITAL overlap incl. a repeated held key | bounded, silent after release |

### Alias (`audio_tests/v0.4.0/alias.md`) — bright A4, +24 dB drive, steady tone after 0.5 s

The historical metric (Hann window) reproduces the ledger for the string (57.7 dB at 48 kHz, 56.2 dB at 384 kHz) but
is floor-limited near 57 dB for every source **including the 384 kHz references**, so it cannot rank aliasing. With a
4-term Blackman-Harris window: STRING 59.6 / 71.5 dB (44.1 / 48 kHz) vs 92.0 dB at 384 kHz — the 0.3.x split drive
does alias at +24 dB (unchanged in 0.4.0); 808 96.5 / 93.5 (ref 98.0), SUSTAIN saw 93.8 / 93.2 (94.7), saw + ladder
reso 70 % 92.8 / 93.1 (93.1), 12 % pulse 93.1 / 92.9 (94.1), DIGITAL glass 94.8 / 93.0 (96.0), SCME 90.8 / 92.1 (92.5).

### Character comparison, level and CPU

`character.txt` (projection vs split drive; Part II §5 of the architecture document), `level.txt` (100 trims,
riff peak <= -3.0 dBFS for all), `golden.csv` (per-preset early peak, 50-300 ms RMS, sub fraction, crest), `callback.csv`
(p50/p95/p99/max per callback; Part II §8). Interleaved 0.3.1 vs 0.4.0 builds, string 8 voices 48 kHz / 64: medians
248 vs 253 us (no measurable change).

### Problems found during 0.4.0 work (and fixed)
- Synth phase convention: output used the advanced phase (1-sample time offset, ~2 cent during fast drops) -> y[n] = sin phi[n].
- Synth retirement evaluated per rendered chunk -> different end sample at block size 1 -> moved to the control grid.
- SCME 2x decimator pairing: 15.5-sample latency (0.2) -> 16.
- `prepare()` did not restart the contact-noise seed counter (0.3.1 bug): bounces after `prepareToPlay` differed.
- SCME presets: trim in Modal Level is pre-saturator (non-linear) -> trims in Output as in 0.2.
- CMake: `xcallback` missing from the sanitizer link list (CI Linux job failed on commit b014c42).

---

## X 0.3.0 record (unchanged below)

Date 2026-12-03. Linux container (Ubuntu 24.04, GCC 13.3, Xeon 2.3 GHz), JUCE 9.0.6, VST3 SDK 3.8.1. Every result below
was produced by a run in this session; nothing is carried over from the removed engines.

## Summary

| Check | Result |
|---|---|
| Engine tests `xtests` (Release) | **44 / 44 PASS** |
| Engine tests `xtests` (ASan + UBSan, RelWithDebInfo) | **44 / 44 PASS**, no sanitizer reports |
| AVX2/FMA build of `xtests` | **44 / 44 PASS**; render pack bit-identical to the baseline build (32/32 files) |
| Plugin build (Linux, VST3 + Standalone, Release, LTO) | builds; **0 warnings from X sources** with JUCE's recommended warning set (pre-existing: one JUCE-internal warning, CMake bundle-ID notice) |
| Steinberg validator (standard / extensive) | **47 / 47** and **537 / 537 PASS** (X.vst3 0.3.0, Linux x86-64) |
| `xuitest state` (state round trip, presets, pre-VANTA states) | **11 / 11 PASS** (30 parameters restored, macro maps, bit-identical audio after restore, user preset, garbage state, no VA/SCME parameters exist, version-2 state rejected cleanly) |
| `xuitest soak` (editor open/close/page cycling while audio renders + automation) | **PASS** (20 and 30 cycles × 6 pages, 5 000–8 000 audio blocks concurrently, Xvfb) |
| `xuitest soak` under ThreadSanitizer | **PASS, 0 ThreadSanitizer warnings** (10 cycles, 15 658 audio blocks) |
| Windows x64 / MSVC (GitHub Actions run 47126776146) | **PASS**: build, static-CRT check, `xtests` **44 / 44**, validator **47 / 47 + 537 / 537**, X Setup install tests. MSVC engine CPU: Normal 0.86 % (1 voice) / 5.52 % (8 voices) of one core |
| DAW hosts (FL Studio, Reaper, Cubase, …) | **not tested** — not available in this container |
| Listening review | **not done** — I cannot hear audio; files and measurements are in `audio_tests/` |

Build commands used:

```
cmake -S . -B build/tools  -G Ninja -DCMAKE_BUILD_TYPE=Release -DX_BUILD_PLUGIN=OFF && cmake --build build/tools
cmake -S . -B build/asan   -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DX_BUILD_PLUGIN=OFF -DX_SANITIZE=ON
cmake -S . -B build/avx2   -G Ninja -DCMAKE_BUILD_TYPE=Release -DX_BUILD_PLUGIN=OFF -DX_AVX2=ON
cmake -S . -B build/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DX_BUILD_TOOLS=OFF -DX_BUILD_INSTALLER=OFF -DX_BUILD_UI_TEST=ON
cmake --build build/plugin --target X_VST3 X_Standalone xuitest
cmake -S . -B build/tsan   -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DX_BUILD_TOOLS=OFF -DX_BUILD_INSTALLER=OFF -DX_BUILD_UI_TEST=ON -DX_TSAN=ON
```

## Engine tests (`tests/vanta_tests.cpp`) — measured values

Section numbers refer to `Documentation/spec/VANTA_DSP_Specification.md`. Each check's criterion and reason are in
the test source.

| | check | measured |
|---|---|---|
| PASS | 3.1 stiff-string law, fundamental pinned to f0 | max err 0.00e+00 Hz, f1 == f0: yes |
| PASS | 3.2 float coefficients realise T60 and frequency | T60 err <= 1 kHz: 0.003103 % (naive r cos/r sin: 0.3962 %); all: 0.1120 % (naive 0.442 %); freq err 0.00010 cent |
| PASS | 3.2 decayFromRate series == -expm1 | max relative err 2.22e-16 for x in [1e-9, 0.05) |
| PASS | 3.3 measured T60 through the float kernel | worst /T60 err/ 0.0275 % (27 cases x 3 rates) |
| PASS | 3.2 float32 state vs long-double reference over 10 s | max /diff/ 2.75e-06, peak 1.007, relative -111.3 dB |
| PASS | 13.4 vectorised kernel == scalar reference | state bit-identical: yes; output max /diff/ 1.19e-07 rel -134.9 dB (summation order only) |
| PASS | garbage parameters stay finite | NaN/inf/neg/0/tiny/huge into loss, decay, strike, pickup laws |
| PASS | 3.1 measured fundamental, notes 23-72 x 3 rates | worst -0.0015 cent (note 40 @ 44100 Hz) |
| PASS | 7.5 voice decay follows sigma(f) for modes 1, 6, 12 | worst decay-rate error 0.01 %; mode 1 41 Hz: T60 4.473 s measured 4.473 s; mode 6 248 Hz: T60 3.705 s measured 3.705 s; mode 12 498 Hz: T60 2.410 s measured 2.411 s;  |
| PASS | 7.2 loss model: T60(0) = sustain, T60(1 kHz) = target, monotonic, <= 8 s | T60 0/100/1000/3000 Hz = 4.000 / 3.561 / 0.300 / 0.036 s |
| PASS | 4.2 pluck-position nulls are exact and predictable | p=0.2: mode 5 -600 dB, mode 10 -600 dB; p=0.25: mode 4 -334 dB re fundamental |
| PASS | 4.2 default pluck position has no near-null in modes 1-12 | p = 0.230: weakest /sin(k pi p)/ in modes 1-12 = 0.218 (-13.2 dB) |
| PASS | 5.2 pickup-position nulls | q=0.25: mode 4 -310 dB, mode 8 -304 dB |
| PASS | 5.3 finite aperture attenuates high spatial modes | 8 % vs 2 % aperture at mode 60: -77.2 dB; matches Gaussian law within 7.1e-15 dB |
| PASS | 2.1 rendered partials = |C_k| x |z_k(0)| x decay (modes 1-8) | worst deviation 0.038 dB |
| PASS | 4.2/5.4 position changes timbre, not level | RMS spread 1.00 dB over 25 pluck x pickup pairs; centroid 69..401 Hz |
| PASS | 5.4 no pickup/pluck position loses the fundamental | weakest fundamental -20.2 dB re total RMS |
| PASS | 5.1/5.4 displacement vs velocity vs magnetic sensing | centroid 235 / 485 / 548 Hz, energy > 7 kHz -60.0 / -30.6 / -43.1 dB, RMS -25.18 / -25.20 / -25.20 dB (spread 0.02 dB) |
| PASS | 6.4 repeated note: old tail continues unchanged (no re-brightening) | residual of old tail after 2nd strike -113.0 dB; centroid ratio 1.0000 |
| PASS | 6.3 bounded layers, fresh strike has its own settle state, retirement click-free | max layers 3 (cap 3), new layer settle 1 / old layer settled: yes, max step 0.0135 vs single strike 0.0106 |
| PASS | 3.4/7.4 pitch bend: no phase reset, no click, continuous decay | max step bending 0.0014 vs held 0.0014; max envelope step 1.23 dB vs held 1.09 dB |
| PASS | 7.4 two-octave legato glide: continuous decay, no re-strike | max envelope step (60 ms RMS, 10 ms hop) 1.68 dB vs 1.83 dB held, strikes 1 |
| PASS | 8.4 tension: harder strike raises pitch, settles as energy decays, depth 0 == off | onset +10.94 cent (model 11.18), after 2 s +0.01 cent; depth 0 bit-identical to disabled: yes |
| PASS | 8.4 tension bounded under repeated hard strikes | max offset 23.13 cent (bound 35.64) |
| PASS | 9 velocity: level and brightness rise monotonically | upper-partial share v=1 vs v=0.2: +5.1 dB; velocity:RMS dB/upper share dB 10:-48.4/-19.5 20:-41.1/-18.5 30:-36.7/-17.6 40:-33.7/-16.7 50:-31.3/-16.0 60:-29.3/-15.3 70:-27.7/-14.7 80:-26.2/-14.2 90:-25.0/-13.7 100:-23.9/-13.4  |
| PASS | 9 soft notes keep a coherent fundamental | fundamental at v=0.2 -16.8 dB re v=1 (amplitude law -16.8 dB) |
| PASS | 9 no timbral/level jump between adjacent velocities | max level change per velocity step 0.178 dB |
| PASS | 10.3 ADAA antiderivative exact, no ill-conditioned branch | max /closed form - numeric mean/ 2.7e-10; a == b gives N(a): yes |
| PASS | 10.2 LR4 crossover recombines flat (phase-coherent) | max /sum/ deviation 0.0001 dB, 20 Hz-15 kHz |
| PASS | 10.5 sub preserved while drive adds upper density | E1 fundamental -0.42 dB at 36 dB drive; energy above 1.5 kHz +36.0 dB (-72.5 -> -36.5 dB re total) |
| PASS | 10.5 no large level jump from 0 to 36 dB drive | RMS change -0.07 dB |
| PASS | 10.4 aliasing ranks Eco < Normal < High | harmonic-to-alias: Eco 37.1 dB, Normal 45.1 dB, High 57.7 dB, 384 kHz reference 56.2 dB |
| PASS | deterministic + block-size invariant (blocks 1/17/64/256/1024) | 3 presets x 3 qualities, bit-identical |
| PASS | 14 latency identical in every quality (reported 16) | first output sample Eco 16 / Normal 16 / High 7 (pre-ring); Eco-High lag 0.23 samples |
| PASS | silence when idle, exact zero after release, no subnormal output | idle silent yes, zero 3.2 s after release yes, subnormal samples none |
| PASS | 13.5 no allocation in noteOn/noteOff/setPatch/render | 0 allocations during 400 blocks with note storms |
| PASS | finite & bounded: 8 presets x macros 0/1 x 4 rates x 3 qualities | max /x/ 0.682 |
| PASS | 12 presets peak below the safety ceiling at full velocity | highest peak -7.1 dBFS (Palm Mute note 23) |
| PASS | sustain pedal holds, pedal up mutes | -31.3 dB while held, -257.3 dB 0.6 s after pedal up |
| PASS | voice steal click-free | max step around steals 0.0180 vs fresh note 0.0136 |
| PASS | mono fret change mutes the previous note quickly | old fundamental -75.4 dB 120 ms after the new note |
| PASS | one-shot: note-off does not mute | -35.1 dB at 1 s vs -24.0 dB at 0.2 s |
| PASS | 11 contact noise seeded, bounded, removable | repeatable: yes; -60 dB == off: yes; max contribution at -12 dB -9.7 dB re note peak |
| PASS | 12 note-to-note level smooth over B0-E4 | max adjacent 0.08 dB, range 1.7 dB; 23:-26.1 29:-26.2 35:-26.3 41:-26.4 47:-26.7 53:-27.0 59:-27.4  |

## Key numerical results

- **Pitch:** fundamental within 0.002 cent for notes 23–72 at 44.1/48/96 kHz (tension off; tension raises pitch by design).
- **Decay:** realised T60 from the float coefficients ≤ 0.0031 % error below 1 kHz (naive `r cos ω / r sin ω` storage:
  0.40 %); measured through the kernel ≤ 0.028 %; voice decay of modes 1/6/12 matches σ(f) within 0.01 %.
- **Stability/drift:** float state vs long-double reference over 10 s: −111 dB; every radius < 1 for NaN/inf/garbage.
- **Layers:** old tail after a second strike unchanged to −113 dB; never more than 3 layers; retirement click-free.
- **Excitation/sensing:** rendered partials = |C_k|·|z_k|·decay within 0.04 dB; pluck/pickup nulls exact; level
  spread ≤ 1.0 dB over 25 pluck × pickup positions (centroid 69–401 Hz); sensing models within 0.02 dB in level.
- **Velocity:** monotonic level and brightness; +5.0 dB upper-partial share v 0.2 → 1.0; ≤ 0.18 dB per velocity step.
- **Drive:** LR4 recombination flat to 0.0001 dB; E1 fundamental −0.65 dB at 36 dB drive while > 1.5 kHz content
  +37 dB; RMS −0.5 dB; alias ratio Eco 37.1 / Normal 45.1 / High 57.7 dB (384 kHz reference 56.2 dB).
- **Note consistency:** B0–E4 RMS range 1.7 dB, adjacent notes ≤ 0.07 dB (`audio_tests/RENDER_REPORT.md` §2 has the
  full note × velocity × rate matrix; 44.1/48/96 kHz agree within 0.01 dB).
- **Real time:** zero allocations in 400 blocks of note/pedal/bend/patch storms; no subnormal output; bit-identical for
  host blocks 1/17/64/256/1024; latency 16 samples in every quality.

## Problems found during implementation (and fixed)

| Found by | Problem | Fix |
|---|---|---|
| level vs position test | separate excitation/pickup normalisation left a 14.8 dB level spread across positions and 13.7 dB across sensing models | per-strike pickup-aware loudness calibration (D-022) |
| tension test | calibration applied to the states made tension depend on pickup settings | calibration moved to a per-layer output gain; states stay physical |
| latency test | 2× decimator aligned to the odd sample: High path 15.5 samples instead of 16 | centre tap on the even sample (exactly 16, measured) |
| silence test | engine DC blocker decayed into subnormals after notes ended | flush below 1e−20 |
| block-size test | drive-stage tail after the last layer ended ran for a host-block-dependent length | fixed 64-sample tail counter |
| default-pluck test | defaults ~0.17/0.16 put mode 6 near a node of both (−24 dB) | defaults 0.23 / 0.155 (D-025) |
| velocity test | velocity barely changed brightness (+0.9 dB) | velocity-dependent contact release time (D-026) |
| sensing test / spectra | default string far too dark (> 2.5 kHz at −115 dB): f² settle loss and steep default damping; Hann release spectrum | settle ∝ f, default T60(1 kHz) ≈ 1 s, 2nd-order release law |
| `xuitest soak` | harness automated a removed parameter (`f_cutoff`) → null pointer in the test | harness automates `vt_pickup` |
| ASan | test allocation counter lacked array/nothrow overloads | full overload set |
| Windows CI | `xtests.exe` stack overflow (0xC00000FD): MSVC gives each 125 kB `Engine` in `main`'s sibling scopes its own stack slot | engines in tests/tools are heap-allocated (the plugin was never affected) |

Test-metric corrections (not weakened criteria): pitch search window was clipped at ±8.6 cents; 10 ms RMS windows on
55 Hz notes measured waveform ripple, replaced by 60 ms windows compared against a held-note reference; spectral
centroid replaced by "energy above the 5th harmonic" for velocity brightness (the centroid of a bass note is dominated
by its fundamental); High-quality latency checked by alignment because linear-phase halfbands pre-ring.

## Not validated

1. **Listening.** No human has heard VANTA. The render pack (`audio_tests/renders/`, `audio_tests/spectrograms_riffs.png`)
   is ready for review; voicing constants (settle, contact, tension, presets) are measurement-calibrated, not
   ear-calibrated.
2. **DAW hosts** — FL Studio, Reaper, Cubase, Ableton, Bitwig: automation, latency compensation, state recall, CPU.
3. Windows was validated in CI only (no interactive Windows host session).
4. **Real instrument reference:** no comparison against a recorded bass; physical constants are not measured.
5. Mode coupling and the 2f term of tension modulation are not modelled (documented simplification).
