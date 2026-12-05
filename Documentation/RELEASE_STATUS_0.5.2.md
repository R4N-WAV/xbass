# X 0.5.2 candidate — release status

Branch `claude/keen-rubin-l45g7q`. Baseline: X 0.5.1 at commit `c9c9305` (one engine, state v6, 100 factory presets,
113 parameters). Plugin identity, the 0.5.1 host parameter IDs, VANTA as the default engine, SCME access and the
16-sample latency are unchanged. Nothing below is owner-accepted yet, and FL Studio live checks are pending: this
container has no Windows, no FL Studio and no speakers.

Column meaning: **Implemented** = code is on the branch. **Measured** = an automated check or report in this repository
ran against it (file named). **Owner-accepted** = the owner listened or used it and signed off (none yet).

## Ledger (17 rows)

| ID | Requirement | Implemented | Measured (evidence) | Owner-accepted |
|---|---|---|---|---|
| E1 | Reese clicks | yes (`3fda55d`): smoothed lock-route weights, velocity folded into the re-strike ramp, choked voices keep their own patch | yes. `xevents` event score, Reese Sub, 0.5.1 → 0.5.2: legato-overlap 40.9 → −0.2 dB, octaves 39.8 → −0.1, staccato 15.1 → −0.2, pedal 31.9 → −0.2, preset change 50.6 → −1.8. SUB/ANALOG flagged events 15 / 34 → 0 / 0 (worst 10.6 dB, gate 12). Identical at 32 / 511 frames; 44.1 / 96 kHz pass (`audio_tests/v0.5.2/xevent_tests.txt`) | pending (Reese in FL) |
| E2 | Mud | measurement and attribution: yes. Voicing change on the dense families: **no** (deliberately left to the owner) | yes (`audio_tests/v0.5.2/lowend/LOWEND.md`, `lowend.csv`). Dyad A1 + E2: energy off the harmonic grids is the same played together and rendered apart (Δ ≤ 0.1 dB on all 13 families), so the engine adds no intermodulation. Detuned layers never double the fundamental. Mono legato presets do not overlap. The remaining candidate is a dense sustained H2..H6 cluster: body 120–350 Hz share Ladder Growl 0.33, Reese Sub 0.18, Warm Saw 0.17, Detuned Saw 0.15, against 0.00–0.04 on the clean / 808 families. Kick-context renders are in `lowend/kick_context/`; Sine Sub and Long Floor 808 are the intentionally sparse clean subs | pending (decide whether the dense families should lose density) |
| E3 | Distinguishable lows | yes: three contrasting centre-only bodies voiced to the research coordinates | yes (`lowend/LOWEND.md`, E3 table). At matched body H1 (−18 dBFS) on C1 / E1 / A1: Long Floor 808 H2 / H3 −45 / −49 dB (clean, < −36). Silt 808 H2 −18.5 → −21.9 dB from attack to body (wood). Pipe 808 H2 −33, H3 −14.7 → −17.7 dB (hollow). Full-band and 250 Hz low-passed files in `lowend/e3_matched/` | pending (woofer / low-passed audition) |
| E4 | Release by role + binding | yes (`1418df0`, `455e758`): role table `kRelease052`; the RELEASE knob binds the 12 s lane, or the recorded lane in a 0.5.1 project | yes. T40 ranges 0.5.1 → 0.5.2: 808 50–1165 → 55–3265 ms, SUB 50–95 → 90–365, ANALOG 45–80 → 55–385, DIGITAL 60–100 → 90–1610. Strings and MODAL unchanged (`audio_tests/v0.5.2/release_audit_0.5.{1,2}.csv`). Binding: xuitest 4 checks | pending |
| E5 | 32 net-new 808s, near-neighbour audit, blind reel | yes (`9d4b3aa`): IDs 100..131, appended | yes (`Documentation/E5_808_BANK.md`, `audio_tests/v0.5.2/e5/`). 0 pairs inside the legacy bank's spacing; 0 identical payloads; headroom, macro extremes and settled tuning in xfeature_tests. Reel and 8 nearest pairs with sealed keys | pending (blind reel, favourites) |
| E6 | Release max 12000 ms, law, fine adjust, typed values, truthful tails | yes (`1418df0`, `455e758`) | yes. Law anchors 0 / 5.89 / 30 / 240 / 1710 / 5507 / 12000 ms, worst relative error 1e-4, exact inverse. Tails end at T: 0 → 1.5 ms, 100 → 97.3, 1000 → 997.2, 12000 → 11997.2 ms. 12 s bounce −30.9 dB at 6 s, < −100 dBFS after 12 s, host tail 12.07 s. Shift-drag fine and typed "1.5 s" covered in xuitest | pending (FL bounce) |
| E7 | Repeated-808 level | yes (`3fda55d`): play-aware velocity off by default; note-off ownership per key | yes. 64-hit gates on Clean / Long / Crunch / Short Punch 808 at 80 / 125 / 250 ms, gate 40 / 110 %: group drift 0.000 dB, worst deficit 0.068 dB. Older same-pitch note-off no longer releases the new note (0.5.1: −9 to −16 dB) | pending (FL pattern) |
| E8 | A4 Hz gestures | yes (`455e758`) | yes (xuitest). Menu 415 / 432 / 440 / 441 / 442 / 443 / 444 with a tick on the current value. Single click opens after the double-click interval; double-click gives exactly 440.0 Hz. Right-click entry accepts "442,5" and rejects out-of-range or non-finite input. A4 442.5 renders A3 at 221.25 Hz; the value persists | pending (FL gestures) |
| E9 | User presets first, User filter, safe delete | yes (`455e758`) | yes (xuitest, isolated temp library). Order U:alpha, U:Foundation, U:Zed, then factory. Filters, selection by identity, delete to trash, loaded preset kept as "Foundation *", factory not deletable, outside files and symlinks refused, two editors refresh | pending |
| E10 | Stronger Weight / Bite / Motion | yes (`2dc8960`) | yes (xfeature_tests, 7 families). Weight 0 → 1: (H2+H3)/H1 +2.1 (Reese) / +4.3..+14.0 (saw, ladder, digital, 808) / +101 dB (pure sine), with H1 between −0.55 and −0.17 dB. Bite: 300–1800 Hz / H1 +6.5..+105 dB, with H1 at −2.39..−2.50 dB (headroom makeup). Motion H3 16.7 cents p-p with H1 ≤ 0.22 cents. Extremes below the knee except Stab Bass / Bright Keys Bass (KNOWN_RISKS R-29). No 0.5.1 fixture was run for the old maps (not measured) | pending (identify macros at matched level) |
| E11 | Width + Width Cutoff, exact mono fold | yes (`1418df0`, `455e758`) | yes. Fold −133.6..−151.6 dB (float exact), H1 side ≤ −31.4 dB at 80 Hz cutoff, L-only H1 within 0.16 dB, Width 0 gives L == R (0.5.1 output) | pending (stereo / mono monitors) |
| U1 | Warm ivory look, orange-red selection, amber readouts | yes: palette (#DDD3C9 / #D7CBBF / #0A0603), selection orange-red only, amber readouts. The unit is **re-rendered in 3D** (Blender / Cycles, `design/concepts_031/x_unit.py`, `XUNIT_LAYOUT=052`): warm ivory enamel, a raised ivory centre plate with the V-FLUX glass tube on saddles, steel end fittings and two clamps, engraved legends, readout windows and the ADVANCED key | rendered faceplate tone measured against Theme.h (below); screenshots `Documentation/ui_0.5.2/before_main.jpg`, `after_main.jpg`, `after_adv.jpg` | pending |
| U2 | V-FLUX liquid in a stationary tube; then remove wave / spectrum | tube yes; wave / spectrum moved into the Advanced drawer, not deleted (research Ch. 10: keep them until the owner approves the tube) | xuitest: frozen before any note, moves while sounding, exactly zero speed after the tail. Motion needs a capture on Windows (a still cannot approve it) | pending |
| U3 | Tactile knobs | yes: all seven knobs (Weight / Bite / Motion, Release / Output, Width / Width Cutoff) are rendered with a knurled skirt, a finely knurled grip and a raised matte cap; the native layer draws only the ivory index, on the cap's depth plane | screenshot `after_main.jpg`; index alignment uses the rendered `cap_top` plane (`SkinGeometry.h`) | pending |
| U4 | Restrained cables | yes (render): two slim cables (mains, line out) instead of three heavy ones, run together down the left cheek and back along the desk instead of over its front edge; the control socket carries a dust cap | screenshot `after_main.jpg` | pending |
| U5 | Desk extends offscreen | yes (render): warm low-contrast work top modelled 30 units past each side of the unit and 6 units in front / behind it, so it leaves the frame at any window width (the recolour script of the first 0.5.2 build is removed) | screenshots | pending |
| U6 | Advanced drawer (String / Excite / Pickup / Voice / Drive) | yes (`455e758`): collapsed by default, same IDs and host access | xuitest: starts collapsed, opens, section pages open | pending |

## Before / after summary (measured in this container)
See the Measured column above. Golden comparison 0.5.1 → 0.5.2 (`audio_tests/v0.5.2/golden.csv`): the 49 string and 6
SCME presets are bit-identical. All 45 synth presets change, as intended (role releases, E1 fixes, re-measured trims
within 0.03 dB). Riff short-term maximum moves −0.03..+0.005 dB. 32 presets are new.

## 3D skin (U1 / U3 / U4 / U5)
The faceplate, the V-FLUX tube, the knobs, the cables and the desk are one Cycles render of the scene
`design/concepts_031/x_unit.py` (layout `052`, variant P, room view, camera normal to the faceplate). Passes at 200 %
(3200 x 2000): `on`, `down` (pressed keys and chips, for crops), `off` (power switch), and the pair `glass` / `glassw`
(the tube core emitting black / white). `tools/build_skin.py` turns them into `Resources/UI/skin_*.jpg`,
`vflux_glass.png` (everything in front of the liquid, with its alpha solved from the pair) and `Source/UI/SkinGeometry.h`
(panel px to window per depth plane, now with the `plate` and the tube-axis `tube` planes). The native layer draws only
what moves or changes: the liquid in the bore, knob indices, needle, readouts, the pressed ADVANCED key (a crop of the
`down` pass) with its lamp, and the open drawer (still drawn natively; it is closed by default).
Regenerate (Blender 4.2+ / bpy, shapely, pillow, numpy):

```
for k in on down off; do XUNIT_VIEW=room XUNIT_SKIN=$k XUNIT_PCT=200 python x_unit.py P <dir>/skin_$k.png 128; done
for k in glass glassw; do XUNIT_VIEW=room XUNIT_SKIN=$k XUNIT_PCT=200 python x_unit.py P <dir>/skin_$k.png 512; done
python3 -I tools/build_skin.py <dir>
```

## Listening examples (open in any audio player; keys are separate files, open them after listening)
- Before / after: `audio_tests/v0.5.2/before_after/0.5.1/*_riff.wav` vs `.../0.5.2/*_riff.wav`. The same riff
  (`events.txt`) on 12 presets, including Reese Sub (E1), Clean 808 and the role releases (E4). The 0.5.1 files come
  from commit `c9c9305` rebuilt here; that build reproduces the stored 0.5.1 golden 100/100 bit-identically. Native
  trims, 16-bit TPDF.
- `audio_tests/v0.5.2/e5/reel_new808.wav` (key `reel_KEY.txt`); `pairXX_ABAB.wav` (key `pairs_KEY.txt`).
- `audio_tests/v0.5.2/lowend/e3_matched/*_full.wav` and `*_lp250.wav`; `lowend/kick_context/*_with_kick.wav`.
- Regenerate everything: `xrender --neighbours <dir> reel` and `xrender --lowend <dir>`.

## Builds
- Windows x64 VST3 (the module FL Studio loads): the CI artifact `X-VST3-0.5.2-windows-x64` of the branch head (Actions,
  workflow "build"). Its Steinberg validator step runs in the same job.
- This container (Linux, not for FL Studio): `build/plugin/X_artefacts/Release/VST3/X.vst3`, `moduleinfo.json`
  Version 0.5.2. SHA-256 of `X.so` in `audio_tests/v0.5.2/linux_vst3_sha256.txt`. Toolchain in `identity.txt`.

## Restore the previous version
The 0.5.2 candidate keeps the plugin identity, so FL Studio loads whichever `X.vst3` is installed. To go back:
1. Close FL Studio.
2. Replace `C:\Program Files\Common Files\VST3\X.vst3` with the 0.5.1 build: the CI artifact
   `X-VST3-0.5.1-windows-x64` of commit `c9c9305`, or build that commit yourself.
3. Reopen FL Studio. Projects saved with 0.5.2 keep 0.5.1's IDs, but a 0.5.2 state (v7) does not load in 0.5.1: the
   instance falls back to its startup preset. Keep a copy of the project saved before 0.5.2.

## Which module did FL Studio load?
Check the faceplate legend (`X 0.5.2 / R4N`) or ABOUT ("VERSION 0.5.2 candidate ..."). In FL Studio, the Plugin Manager
shows the path of the loaded `X.vst3`. Container builds are Linux-only. The Windows module comes from CI.

## Still requires the owner
Blind reel and nearest pairs (E5). Woofer and low-passed audition (E3). The decision on dense families (E2). Macro
identification at matched level (E10). Stereo and mono width (E11). Tube motion capture and approval before the
wave / spectrum views are removed (U2). The look of the re-rendered unit at the owner's screen scale (U1 / U3 / U4 / U5). The FL Studio checklist:
Reese clean, rapid 808s, 12 s tails on bounce, tuning gestures, preset delete. Reference-machine timing.
