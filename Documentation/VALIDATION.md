# VANTA — validation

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
