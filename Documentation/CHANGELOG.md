# Changelog

Earlier history (VA engine, PROJECT X editor, installer) is in git log and `docs/`.

## 2026-12-05 — X 0.5.2 candidate (owner brief: 11 engine + 6 UI items; not owner-accepted yet)
Opens 0.5.1 projects (state v6 and v7, append-only IDs, D-045). 116 parameters, 132 factory presets.
- **E1 clicks:** Reese Sub event score 15–51 dB → ≤ 0 dB in every scenario. Lock-route weights are now smoothed, the
  re-strike ramp starts from the output level, and choked voices keep their own patch.
- **E7 repeated 808s:** play-aware velocity is off by default. Note-off ownership is per key. 64-hit drift 0.000 dB.
- **E6 / E4 Release:** 0..12000 ms on T = 5·expm1(u·ln 2401). T is measured from the note-off level to −60 dB, then a
  5 ms terminal fade. New host parameter `vt_rel12`; a 0.5.1 project keeps its `vt_release` lane until the user opts in.
  Factory releases follow role: 808 up to 5 s, keys up to 2.6 s, stabs 90 ms. Strings and MODAL are unchanged.
- **E11 Width:** Width and Width Cutoff (80–1200 Hz). The mid is untouched and the sum to mono is exact. Width 0 is
  the 0.5.1 output.
- **E10 macros:** Weight (body density), Bite (residual, never H1) and Motion (tape wow on the partials above H1) are
  much stronger. Factory sounds are unchanged at their stored macro positions.
- **E5:** 32 new 808s (IDs 100..131) from the commissioning sheet. Near-neighbour audit (`xrender --neighbours`) and a
  blind reel with an answer key.
- **E2 / E3:** low-end report (`xrender --lowend`): no intermodulation, and dense families located. Silt / Pipe /
  Long Floor are voiced as wood / hollow / clean bodies at matched H1.
- **Editor:** the RELEASE knob binds the right lane. A4 Hz gestures: menu, double-click 440, typed value. Preset
  library: All / Factory / User, user first, safe delete. Width knobs. The V-FLUX tube replaces the dome. String /
  Excite / Pickup / Voice / Drive and the wave / spectrum views are in a collapsed ADVANCED drawer. Warm palette.
- **3D skin re-rendered (Blender / Cycles, layout 052):** warm ivory unit with a raised centre plate, a real glass tube
  on saddles with steel end fittings and clamps, tactile knurled knobs with matte caps on all seven knobs, an ADVANCED key,
  two slim cables routed along the left cheek, and a warm desk that runs past the frame. The liquid is drawn natively
  inside the bore; the glass and clamps lie over it from a solved-alpha overlay (`vflux_glass.png`).
- CI runs `xevent_tests` and `xfeature_tests`. The golden baseline moves to `audio_tests/v0.5.2/golden.csv`: string
  and SCME presets are bit-identical to 0.5.1; all 45 synth presets change by design.

## 2026-12-05 — X 0.5.1: one engine (owner instruction, D-044)
X is in development and not used in projects yet, so older engines are no longer available. Removed the Engine Model
switch (`x_model`, 113 parameters now) and the migration of older states: a project or preset state from before this
build loads the startup preset instead (state version 6). Ladder Classic, Lock Fundamental and Drive Pre stay as sound
choices. The factory library sounds exactly as in the first 0.5.1 build (golden 100/100 bit-identical).

## 2026-12-04 — X 0.5.1: the 0.5.0 design completed and switched on (owner instruction; no blind round)
The owner asked for every item of the 0.5.0 design, live in the plugin. (This first build also kept an Engine Model 0.4
mode for old projects; removed the next day, see above.) New instances and the factory library use the 0.5.1 engine.
- **Low end:** ladder **Hold** (parallel low restore at 8 f0: E1 fundamental within +0.34 dB over resonance 0–100 %;
  0.4.0 lost up to 6.3 dB) and Sub Lock **Low Band** (fundamental, sub and harmonics to 150 Hz bypass the filter).
- **Drive:** projection to H48 (taper 0.40→0.45 fs) **after the filter** (fundamental exact); **Saturate** type: true
  saturation of the residual at 2x with ADAA, aligned with the clean low part on the 16-sample bus; **Dynamic**
  asymmetry (even harmonics rise with level).
- **808:** body saturation law (harmonics follow the compressed literal waveform, fundamental exact), level-coupled
  pitch d (A² − S²) that settles to pitch on a held note, 2–8 ms transient burst (noise + descending sine).
- **Glide curves:** Linear / Ease (exact endpoint, no overshoot) / Constant Rate (glide time per octave).
- **Expression:** velocity → cutoff and → filter-envelope amount; per-voice LFO (sine/triangle, delay, fade, key sync)
  to pitch / cutoff / growl / drive; channel pressure → cutoff / vibrato; mod wheel MOTION or Vibrato (never both).
- **DIGITAL:** fixed-frequency formants (520 Hz +4 dB, 1250 Hz +3 dB) on the residual.
- **STRING:** drive antialiasing at 4x with polyphase IIR halfbands inside the 16-sample budget: **96.1 dB at 44.1 kHz**
  (0.4.0: 59.6), 76.1 dB at +36 dB (48.4); CPU +13 %. Alternating-finger variation on FINGER presets; release noise.
- **Smooth choke** (raised-cosine 4 ms). Fix: a voice reused before prepare() no longer inherits the last detune.
- **Presets:** all 100 on the 0.5.1 engine, the ten resonant ANALOG presets with Sub Lock on (round-1 preference),
  Phone Growl 808 tone time 1500 ms (phone band −15.1 / −19.5 dB, gate ≥ −20); re-levelled, riff peak ≤ −3.00 dBFS.
  No preset now reaches the safety ceiling across its macro range (0.5.0 audit: 3).
- **114 parameters** (29 appended), state version 5. Detail pages show the new controls; crowded pages gain a
  second sheet (MORE key). About plate updated.

## 2026-12-04 — X 0.5.0 **candidate** (shipping sound identical to 0.4.0; awaiting owner ratings, reference-machine benchmark and DAW checks)
- **Low end, ladder:** three scalar ladder candidates (A input makeup, B HP in the loop, C parallel low restore) with a
  bisection root oracle, measured in the scalar experiment, a level sweep, small-signal response, the stock-voice E1
  fixture and the A4 alias fixture (`audio_tests/v0.5.0/ladder/`). A fails at the stock voice level (+4.2 dB, ceiling
  engages), B fails (−12 dB at f0), **C at 4 f0 / 8 f0 passes (≤ 0.34 dB over resonance 0–100 %)**. C 8 f0 advanced to
  the blind round; not promoted.
- **Synth drive candidates:** projection to H48 (taper 0.40→0.45 fs), pre/post placement, a feasible-gain sub-share cap
  (scalar quadratic oracle), envelope-dependent asymmetry, expanded Sub Lock (low harmonics to 150 Hz). All internal
  (`Patch::syInternal`), defaults = 0.4.0, measured in `audio_tests/v0.5.0/drive/`.
- **Listening round 2** page: 10 pre-registered blind decisions with octave-up twins, matched trims, private-seed sides,
  identical control and plain-text export; key kept apart (`audio_tests/v0.5.0/listening/`).
- **Faceplate RELEASE follows the engine** (VANTA `vt_release`, SCME `sc_release`), rebound on the message thread only
  between gestures.
- **Host tail** derived from the patch (`Engine::tailSeconds`: −100 dB synth/SCME, −140 dB string-layer retirement
  +20 dB margin, one-shot bodies, latency, choke and drain), reported as a non-decreasing atomic snapshot; verified on
  all 100 presets gated and one-shot (was a fixed 10 s, which one-shot strings and long 808s exceeded).
- **Preset macro audit** (`xlab --macro-audit`): 58 of 100 presets lose > 1 dB of E1 fundamental somewhere in their macro
  range; Ladder Growl, Elastic Pluck and Acid Line hit the safety ceiling at WEIGHT 1 / BITE 1. Exposed for revoicing;
  nothing revoiced without ratings.
- Tools/tests: `xlab` (experiment harness), `xlab_tests` (15 oracle / limiting-case checks, in CI). Version 0.5.0 in
  `CMakeLists.txt`; VST3 identity (XAud / XBss / com.r4n.x) and state version 4 unchanged (no parameter added).

## 2026-12-04 — X 0.4.0: a synth-bass instrument (VANTA sources) + SCME restored
- **VANTA sources** under one voice / pitch / envelope / drive system: **808** (two-speed pitch drop, punch + body
  energy decay, held or one-shot, growl that darkens as it decays, click), **SUSTAIN** (exact sine fundamental +
  band-limited harmonic families Sine/Tri/Saw/Square/Pulse with spectral flow, detuned residual layer, sub octave,
  drift; held notes never decay), **DIGITAL** (five original spectral families with attack frames: Hollow, Wood, Nasal,
  Glass, Keys; key-tracked bandwidth), **STRING** (0.3.x, sound unchanged).
- **Harmonic-projection drive** for synth sources: harmonics of a saturated fundamental, fundamental untouched, no
  aliasing. Filters: TPT LP12 / BP, 4-pole ladder with bounded saturating feedback, Sub Lock.
- **SCME** restored as a selectable engine (`x_engine`), its six MODAL presets and 23 parameters (0.2 IDs); now
  exactly 16 samples latency (was 15.5).
- **100 presets**: 49 string (unchanged), 14 × 808, 9 × SUB, 12 × ANALOG, 10 × DIGITAL, 6 × MODAL. Chips: ALL, 808,
  SUB, ANALOG, DIGITAL, FINGER, PICK, SYNTH, MODAL.
- **85 parameters**, state version 4; 0.3.x projects open on VANTA / String with their exact 0.3.x sound.
- Section pages follow the selected engine/source (titles name the page, e.g. "808 / PITCH"); artwork unchanged.
- Fix: bounces after `prepareToPlay` are now identical (contact-noise seed restarts at prepare).
- Tools: `xrender --golden / --character / --alias / --listen`, `xcallback`, `tools/golden_compare.py`; tests
  `xsynth_tests` (29). No DAW test and no listening review yet.

## 2026-12-04 — X 0.3.1: the 3D unit
- **Interface:** the plugin is a rendered physical unit (Blender/Cycles, `design/concepts_031/x_unit.py`) in a dark room
  on a 1960s teal work table, lit by one softbox: two-tone worn enamel with handling wear and real scratches, satin
  steel bezels, the X badge, the X Pantograph typeface, engraved legends. Rendered straight-on (shift lens) so the
  faceplate maps to the window by one scale + offset per depth plane (`Source/UI/SkinGeometry.h`, written by
  `tools/build_skin.py`); every live element is native and sits exactly on the rendered part.
- **Live layer:** amber readouts behind smoked glass (preset, category, sounding note + Hz, A4 tune: drag, double-click
  = 440), amber preset list and search, nine category chips (pressed = crop of the "down" render), rotating knob
  pointers drawn on the cap's own depth plane, a VU needle with VU ballistics, phosphor WAVE / SPECTRUM CRTs, section
  keys with lamps, MONO/POLY bat toggle, the macro card (shows RELEASE / OUTPUT while you turn them).
- **V-FLUX:** the bronze liquid in the domed glass, driven by the analysis tap (note, band envelopes, transients,
  MOTION), shaded as bronze under the room's softbox; the dome's own reflections are a rendered overlay.
- **Power switch** on the top cover: click to switch X off (silence, notes ignored, every lamp and display dark).
  Saved with the project, not a host parameter, never changed by presets.
- **VANTA ENGINE pop-up:** click the badge plate (`Source/UI/VantaAbout.h`, kept in step with the engine).
- **Section pages:** smoked-glass display in a steel frame, sized to its page.
- From the earlier 0.3.1 work (same release): A4 tune 400–480 Hz (project setting), octave switch (default −1),
  repeated-note level fix, play-aware dynamics, click-to-type search, softer knobs (Shift = fine), RELEASE on the
  faceplate, quality always High, INIT + 48 presets (new instances start on Foundation).
- **X Setup 0.3.1:** the installer is the same unit (`design/installer/installer_unit.py`): smoked-glass setup
  sequence, printed card in a steel holder, bakelite keys; no trefoils anywhere.

## 2026-12-03 — vendor R4N, versioned downloads
- Vendor (VST3 vendor, installer company, Apps & Features publisher) is **R4N**. The 4-character manufacturer/plugin
  codes are unchanged so hosts keep recognising X as the same plugin.
- The installer is built as `X Setup <version>.exe`; CI downloads are `X-Setup-<version>-windows-x64.zip`,
  `X-VST3-<version>-windows-x64.zip` and `X-render-pack-<version>.zip`. The version comes from `project(X VERSION …)`.

## 2026-12-03 — VANTA replaces both previous engines
- **One engine.** The VA/subtractive "Classic" voice and the SCME modal voice are removed, with the `g_engine`
  selector, all `sc_*` and VA parameters, the dual voice pools, the whole-voice 2x path, their tests, render packs,
  specs and plans. No compatibility mode: state version 3; older states load preset 1.
- **VANTA engine** (`Source/Engine/Vanta*`): stiff-string modes with loss rate sigma0 + sigma2 f^2 and cancellation-free
  coefficients; excitation (pluck/strike, contact width, contact release) separate from magnetic sensing (exact
  velocity, position, Gaussian aperture, pickup LC resonance); 3 independent excitation layers per voice with
  per-layer settle and exact merging; amplitude-dependent tension; LR4 split-band drive at 130 Hz with exact ADAA and
  selective 2x in High; strike loudness calibration; constant 16-sample latency. See `VANTA_DSP_ARCHITECTURE.md`.
- **Plugin:** 30 parameters (18 `vt_*`), STRING / EXCITE / PICKUP / VOICE / DRIVE pages, quality Eco/Normal/High,
  8 new factory presets levelled by measurement.
- **Tests/tools:** `tests/vanta_tests.cpp` (44 checks), `xrender` (render pack + report, `--level`, `--crossover`,
  `--sensing`), `xbench`; xuitest state tests for VANTA. Results: `VALIDATION.md`, `PERFORMANCE.md`.

## 2026-12-02 — SCME Stage 0 and Stage 1
- **Stage 0:** added `REPOSITORY_AUDIT.md`, `GAP_ANALYSIS.md`, `IMPLEMENTATION_PLAN.md`. Copied the SCME research paper and master prompt into `Documentation/spec/` as the technical source of truth.
- **Stage 1:** added `xe::ModalBank` (`Source/Engine/ModalBank.{h,cpp}`): stiff-string frequency law, index-based T60 law with floor, damped complex recurrence, Nyquist fade/limit, additive excitation, per-mode weight ramps, silence flush. Not wired into the plugin; the shipped sound is unchanged.
- Recurrence evaluated as `z + a·z` (plan P11) after the plain float form failed two tests (measured cause in `VALIDATION.md`).
- Added `xscme_tests` (19 checks), registered with CTest and run by both CI jobs.
- Added `DSP_ARCHITECTURE.md`, `VALIDATION.md`, `PERFORMANCE.md` (benchmarks NOT TESTED), this changelog; README points here.

## 2026-12-02 — X 0.2.0: SCME engine (Option A) + X Setup that replaces old versions
- SCME Stages 2–6: excitation, harmonic-state controller, shared ADAA nonlinearity, TPT filter, envelope; `ScmeVoice`.
- Engine: two voice pools behind one voice manager; CC64 sustain pedal (both engines); SCME poly portamento.
- Plugin: `g_engine` + 23 `sc_*` parameters; state version 2 with v1 → Classic migration; new instances start on SCME;
  six level-matched SCME presets (MODAL chip); engine-aware detail pages and macro targets.
- Classic engine bit-identical to 0.1.0 (32 golden renders).
- X Setup 0.2.0: backups outside every VST3 folder; old in-folder `_X_backups` moved out; X in the other standard
  VST3 folder retired; warnings shown if anything can't be removed. `install_vst3.ps1` follows the same rules.
- `xrender --compare`: level-matched old-vs-new pairs and the R§13.7 ablation set (`audio_tests/scme_compare/COMPARE.md`).
