# Decision Log

Format: problem → options → choice → consequences → **what would falsify it**. Status: *Accepted* (acted on), *Proposed* (needs evidence or user sign-off), *Pending user*.

### D-001 Framework: JUCE 9.0.6 + CMake — *Proposed, Pending user (licence)*
- **Problem:** a dependable VST3 instrument with an editor, parameters, MIDI and DSP utilities.
- **Options:** JUCE 9; the raw VST3 SDK + VSTGUI; iPlug2; DPF.
- **Choice:** JUCE 9.0.6, pinned by tag, with the CMake API.
- **Why:** mature VST3 wrapper (sample-offset MIDI, APVTS state), `dsp::Oversampling`, wide host testing, and the dossier recommends it.
- **Consequence:** **licence.** JUCE 9 modules are AGPLv3 *or* the commercial JUCE 9 EULA (verified in LICENSE.md at tag 9.0.6). A closed-source commercial X needs a JUCE licence. Under AGPLv3, X's source would have to be released. **The user must choose before any distribution.** Development can go ahead either way.
- **Falsified if:** the JUCE VST3 wrapper shows a reproducible FL Studio lifetime bug we can't work around, or the licence is unacceptable. In that case we fall back to the VST3 SDK + a minimal custom editor.

### D-002 VST3 SDK v3.8.1 (MIT) for validation tools — *Proposed*
- The validator builds on Linux (Ubuntu 24.04 + GCC 13.3 is supported upstream), so it can run in CI on every commit. JUCE vendors its own VST3 headers. The SDK is used for the **validator and the Test Host**, pinned to `v3.8.1_build_84`.

### D-003 Dependencies as pinned git submodules — *Proposed*
- **Options:** CMake FetchContent (needs the internet at configure time); submodules; a vendored copy.
- **Choice:** submodules pinned to exact tags. A clean clone plus `git submodule update` builds offline after that. This meets the master prompt rule that the build must not need runtime internet.

### D-004 Blender runs as the `bpy` 5.3.0 module in the design container — *Accepted*
- **Problem:** blender.org downloads are blocked by the container's network policy.
- **Choice:** the PyPI `bpy` wheel (the same Blender 5.3.0 core, headless, Cycles CPU). Scenes are built *entirely by script* (`design/concepts/*.py`), so they're reproducible and diffable. The `.blend` files are saved alongside and open in desktop Blender ≥ 5.3.
- **Consequence:** no interactive sculpting in this session. Organic forms come from procedural displacement or analytic surfaces (e.g. Bessel membrane modes in Concept C).

### D-005 Text and live elements are composited natively, not rendered in Blender — *Accepted (concept stage)*
- The concept renders use Blender for physical form and light only. Text, value arcs, traces and icons come from `compose.py` (Inter / JetBrains Mono, both SIL OFL). This matches the final runtime split (native JUCE text over Blender bitmap layers). It also lets legibility be judged honestly at 1:1 plugin size (1600×1000 = 100 % scale).

### D-006 Mono-first voice with a clean mono sub path — *Superseded by D-021 (VANTA split-band drive)*
- See ARCHITECTURE §1. **Falsified if** matched-loudness A/B renders show full-band drive is preferred for most families, or if the split path causes audible phase problems at the recombination point.

### D-007 Software-rendered editor is the default; OpenGL is opt-in later — *Proposed*
- **Why:** the user's earlier IH1 crash in FL Studio is unresolved and could involve graphics-context lifetime. A Blender-bitmap + JUCE software path has the smallest stability surface. An animated hero at 30–60 Hz over a ~1200×700 region is affordable on the CPU if it's built as layered images plus vector strokes.
- **Falsified if:** the profiled software hero costs > 10 % of one core at 60 Hz on the reference CPU. In that case the GPU backend gets built earlier, still behind the fallback.

### D-008 Macros map internally, never by writing other host parameters — *Proposed*
- Follows the VST3 parameter-interaction guidance (dossier §20.2). Mappings are per preset, visible in the UI, and resettable.

### D-009 Output safety stage — *Proposed, to be measured*
- No silent hard clip. Candidate: a transparent soft-knee ceiling at −0.3 dBFS that is *only* active above 0 dBFS, plus a visible "SAFE" indicator when it engages. Presets are levelled so it never engages in normal use. Final behaviour is decided after Phase 3 level measurements.

### D-010 Concept renders at 1600 × 1000 — *Accepted*
- A 16:10 window that fits a 1920×1080 display with DAW chrome. All three concepts use the same orthographic camera and pixel grid (`lib/xui.py`), so comparisons are like-for-like.

### D-011 Visual direction: C2 "Field / Dark" — *Accepted by user (direction); final sign-off on the C2 render pending*
- **User decision (2026-11-30):** "I liked C the best, but not the faders. Steal the knobs from concept A and combine it into C. Colour palette should be dark mode. I liked the colour of the centre organic field / resonant matter."
- **Result:** C's layout, soft forms, resonant-membrane hero and visible macro mapping. A's knob (ridged skirt, lathe-turned cap, lit pointer dot, value arc) replaces the faders. The palette is re-derived from the ink membrane: ink-glaze body `#0C0F1E`, cards `#141932`, wells `#080A15`, text `#E7E9F6`, muted `#8F95B2`, ultramarine `#3F51FF`, periwinkle `#9AA6FF` for accent text (ultramarine alone is too dark for small text on ink).
- **Consequence:** C's light-theme risk (needing a second theme) goes away, because dark is the only theme. Source scene: `design/concepts/concept_c2_field_dark.py` / `C2_field_dark/C2_field_dark.blend`.
- **Not yet started:** UI implementation. Per the master prompt, the sound engine (Phase 3) comes before UI polish.

### D-012 C2 revision 2 — flat UI, depth only where it means something — *Approved direction; rev2 awaiting user check*
- **User feedback on rev1:** approved, but "way too 3D… feels like a studio scene. This is a plugin: valuable information must not sit in random places looking like the rest of the text. Presets: titles only. Title: just X."
- **Changes:**
  1. **Surfaces:** UI surfaces are matte and thin (8 px cards), with no clear-coat, one even light, and no vignette or scene lighting. Only the knobs and the ink membrane keep real depth. There is a single final render; the neutral/dramatic split is gone.
  2. **Information hierarchy:** a readout strip holds PRESET (name + category), NOTE (note + Hz), VOICE and QUALITY (segmented toggles). Every value sits in a value box. WAVE, SPECTRUM and the macro mapping each get a titled panel. All section labels use one style. The floating "fundamental / harmonics" callouts are removed.
  3. **Less text:** preset rows show the name only, with a small star only when favourited. The brand is just "X".
- These become rules for the native UI implementation (Phase 6).

### D-013 C2 revision 3 — depth restored, lighting changed, brand mark — *supersedes the "flat" part of D-012*
- **User correction:** "Not flat — you misunderstood. I just didn't like the previous lighting. Make the X more visible, more on-brand and more prominent across the plugin."
- **Changes:**
  - **Depth:** rev1 depth is back (raised cards, 3D knobs, deep pool lip).
  - **Lighting:** the raking studio key, falloff vignette and warm/cool scene lights are replaced by one even overhead softbox plus a faint top edge strip, so bevels read without a "photo studio" look. Flat surfaces have no clear-coat, so they don't mirror the light.
  - **Information hierarchy** from D-012 is kept (readout strip, value boxes, titled panels, names-only presets).
  - **Brand:** the X is now a rendered 3D mark: an extruded Inter Display Black glyph in iridescent metal (the same thin-film as the membrane) with an ultramarine halo. It sits at the top of the browser at 84 px cap height. The X axes repeat as four lit diagonal notches on the pool lip.

### D-014 C2 revision 4 — heavy, hard design language
- **User feedback on rev3:** "This is a bass plugin. The feel and design language is way too soft and neat."
- **Kept:** layout, ink/ultramarine palette, 3D depth, even lighting, knobs, membrane hero, information hierarchy, X brand.
- **Changed:**
  - **Shapes:** 45° chamfered corners (34 px on cards, 20–22 px on panels) replace the soft radii; they echo the X diagonals. Bevels are tight machined edges, not pillows. Native overlay rects are hard-cornered (2 px), and the selected preset gets a solid left bar.
  - **Materials:** forged dark metal body with cast grain, anodised plates, a machined lip, and hex bolts on card corners and the pool lip.
  - **Knobs:** taller, with coarse 40-ridge knurl.
  - **Membrane:** amplitudes roughly doubled, a 7θ mode added, and a harder stripe reflection, so it reads as being hit hard.
  - **Brand:** the X is carved through the chassis as four glowing grooves on the diagonals, from the corners of the centre bay into the pool lip. The logo is larger (92 px cap) with a chiselled bevel.
  - **Type:** macro names in Inter Display Black, larger values, bolder section labels.

### D-015 Constant 16-sample latency in every quality mode — *Accepted, tested*
- **Problem:** High quality runs voices at 2× and decimates with a 65-tap linear-phase halfband FIR (16 host samples of delay). Changing the reported latency when the user switches quality is fragile in some hosts (R-08).
- **Choice:** always report 16 samples. In Eco and Standard the output goes through a matching 16-sample delay. Test 11 proves both paths are time-aligned (cross-correlation lag 0).
- **Cost:** 0.33 ms at 48 kHz.
- **Falsified if:** a user needs true zero latency for live playing. In that case, add a "Live" mode reporting 0 with ADAA only.

### D-016 Visual identity: PROJECT X (supersedes the C2 rev1–rev4 styling) — *user-directed; final sign-off pending*
- **User:** layout approved; the C2 styling was rejected ("looks horrible").
- **Direction:**
  - whites and ink from a tour-poster reference: paper `#E6E6E4`, ink `#565656`, heavy slab type, trefoil marks
  - feel and palette from a 1960s IBM tape drive: putty enamel, brushed steel, smoked glass, colour-coded square keys, a mechanical counter
  - theme: "a secret government project from the 60s"
- **Fonts:** Alfa Slab One and IBM Plex Mono, both SIL OFL and bundle-able; licences are in `design/fonts/`. They were fetched from the upstream google/fonts and IBM/plex repositories.
- **Scene:** `design/concepts/concept_d_project_x.py` → `D_project_x/`.

### D-017 Factory presets exposed as VST3 programs (interim) — *Accepted*
- Until the PROJECT X browser exists, `getNumPrograms()` exposes the factory set so FL Studio's own preset menu can load them.
- Loading happens on the message thread. A call from any other thread is deferred to it, guarded by an alive token.
- Parameter writes use no gesture, so they aren't recorded as automation.
- Revisit when the custom browser lands (VST3 guidance on program-change parameters, dossier 20.2).

### D-018 PROJECT X editor implementation — *Implemented, headless-tested*
- **Bitmaps:** the Blender chassis is rendered twice at 2×: every key and chip up, then every key and chip down. The editor crops pressed states from the "down" render, so pressed keys are real renders.
- **Native:** all text, pointers, counters, lists and the live views.
- **Rendering:** software only (D-007), with one 30 Hz timer and fixed 16:10 uniform scaling.
- **Rejected alternatives:**
  - OpenGL hero: the IH1 risk; not needed at measured cost.
  - Per-knob filmstrips: rotating highlights look wrong under fixed lighting, and a native pointer over a static body is cheaper and crisper.
- **Falsified if:** the software membrane costs too much CPU on the user's machine at 30 fps, or FL Studio's DPI scaling blurs the chassis. Mitigation is ready: a reduced-motion flag exists, and the chassis is cached at physical pixel size.

### D-019 Static C/C++ runtime on Windows (/MT) — *Accepted after a user report*
- **Problem:** the user reported X did not appear in FL Studio.
  - The Windows `X.vst3` imported `MSVCP140.dll`, `VCRUNTIME140.dll` and `VCRUNTIME140_1.dll` (checked with `llvm-readobj`).
  - It was built with MSVC 19.52 (VS 2026). Microsoft requires the runtime to be at least as new as the toolset.
  - A PC or host process with an older runtime then fails to load X, or crashes in it during the scan, and the host silently drops it. CI's validator passed only because the runner has the newest runtime.
- **Choice:** `CMAKE_MSVC_RUNTIME_LIBRARY = MultiThreaded` for every target. CI fails if `X.vst3` or `X Setup.exe` lists either runtime DLL.
- **Also added:** X Setup load-tests the installed `X.vst3` (`LoadLibraryEx` + `GetPluginFactory`, as a host scan does) and reports the Windows error instead of claiming success.

### D-020 VANTA replaces the VA and SCME engines — *Accepted (user specification, 2026-12-03)*
- **Problem:** two engines (Classic VA + SCME) behind a selector; the specification requires one coherent engine.
- **Choice:** remove both voice types, the selector and every engine-specific parameter; implement VANTA in place
  (`Source/Engine/Vanta*`, the same `xe::Engine` facade). State version 3; states < 3 are not reinterpreted and load
  preset 1 (backward compatibility explicitly not required).
- **Kept (not engine-specific):** voice management logic, sustain pedal, macro system, editor chassis, installer, CI.
- **Falsified if:** a user needs old projects to recall their sound — then an offline converter, never a legacy engine.

### D-021 Split-band drive: LR4 at 130 Hz, algebraic sigmoid with exact ADAA — *Accepted, measured*
- Candidates 70/90/110/130/160 Hz (`xrender --crossover`): worst fundamental change at 36 dB drive (E0–A2)
  5.31 / 4.10 / 2.38 / 1.13 / 1.05 dB at the same density gain. 130 Hz chosen. `x/sqrt(1+(gx)^2)` chosen over tanh for
  its closed-form, branch-free ADAA. **Falsified if** listening prefers driving the fundamental of A2 and above.

### D-022 Excitation and sensing are separate; loudness calibrated per strike — *Accepted, measured*
- Excitation (pluck/strike, contact width, release time) and sensing (velocity x position x aperture x LC) are separate
  functions with separate tests. A per-strike, pickup-aware loudness calibration (output gain of the layer) keeps
  position/sensing changes to timbre (<= 1 dB level change). States stay physical so tension is not affected.

### D-023 Three excitation layers per voice, merge-on-overflow — *Accepted, measured*
- Each strike owns its state and settle clock; overflow merges the two most-settled layers (exact when settled,
  otherwise biased darker, never brighter). Old-tail residual after a new strike: -113 dB.

### D-024 SIMD across modes, x86-64 baseline build — *Accepted, measured*
- Across-modes 0.43-0.55 ns/mode-sample vs scalar 1.15-1.74 and across-voices 0.46-0.60 (SSE2). AVX2 build: kernel
  faster, whole engine ~15 % slower; output bit-identical. Release stays baseline; no dispatch. (`PERFORMANCE.md`)

### D-025 Default pluck 0.23, pickup 0.155 — *Accepted*
- Chosen to keep modes 1-12 (pluck) and 1-10 (pickup) away from nodes (weakest -13 dB). The former ~0.17/0.16 defaults
  put mode 6 near a node of both (-24 dB): the spec's "accidental permanent null".

### D-026 Contact release modelled as a 2nd-order low-pass on modal amplitudes — *Accepted, measured*
- A Hann force pulse (1/x^3 roll-off, notches) removed nearly all content above 3 kHz from finger strikes; the
  second-order law keeps -12 dB/oct above 0.73/T. Velocity varies T (x3 each way), giving +5 dB upper-partial share
  from v 0.2 to 1.0. **Falsified if** listening finds finger strikes too bright or too dull at default settings.


### D-027 SCME restored as a selectable engine — *Accepted (0.4.0 specification supersedes D-020's removal)*
- The 0.4.0 specification restores SCME (the last explicit user requirement: retain both; listening result 2026-12-03:
  SCME preferred in most pairs). Restored from db0549b, DSP unchanged, new selector ID `x_engine` (the 0.2 `g_engine`
  stays retired). No third engine. **Falsified if** a later explicit user decision asks for one engine again.

### D-028 VANTA sources: one synth voice type (808 / SUSTAIN / DIGITAL) beside the string voice — *Accepted, measured*
- A generator is a patch property; voice pools are preallocated; an unused pool runs no loop. Legacy states -> STRING.
  The string voice is untouched (49 presets bit-identical).

### D-029 Synth character = harmonic projection, not split drive — *Accepted, measured*
- `xrender --character`: projection keeps the fundamental at 0.000 dB and adds h2-16 at -23.5 .. -6.9 dB on an E1 sine;
  split drive adds -104 .. -61 dB there and aliases a saw (72 vs 93 dB). **Falsified if** listening prefers the
  intermodulation of full-signal saturation for some presets (then add it as an option, not a replacement).

### D-030 SUSTAIN / DIGITAL residual from mip-mapped tables, fundamental generated exactly — *Accepted, measured*
- Tables (k <= 512, N 4096, two-level crossfade) match the additive oracle within 0.009 dB and stay 92-95 dB alias-free;
  additive for all partials rejected for cost. 808 residual stays additive (k <= 24, beta(t) per block).

### D-031 Ladder filter at the host rate — *Accepted, measured*
- With +24 dB drive and 70 % resonance the alias ratio equals the 384 kHz render's (93.1 dB). No oversampling.

### D-032 Trim cap: riff peak <= -3 dBFS — *Accepted*
- Loudness trims (-16 dBFS short-term) are capped by peak for bright/resonant presets; no 0.3.1 trim changes.

### D-033 State v4: write defaults for absent parameters before replaceState — *Accepted, verified*
- JUCE keeps absent parameters at their current values; without this a 0.3.x project opened over an 808 instance kept
  the 808 source.

### D-034 String path unchanged in 0.4.0; candidates recorded — *Accepted*
- Measured candidates not adopted without listening: note-aware split rho 1.8 (worst fundamental change 1.06 vs 1.39 dB),
  and the string drive's aliasing at +24 dB (Blackman-Harris 59.6 / 71.5 dB at 44.1 / 48 kHz vs 92.0 dB at 384 kHz).


### D-035 Ladder makeup candidates evaluated; C (parallel low restore) advanced, nothing promoted — *Candidate, measured*
- Companion section 2. A input makeup is exact in the linear limit but raises the nonlinear operating level: stock-voice
  E1 fundamental +1.9…+4.2 dB, safety ceiling engaged at r ≥ 0.9, A4 alias 54.7 dB (ceiling). B keeps DC but still
  subtracts f0 (−11…−12.6 dB). C at 4 f0 / 8 f0 holds the fundamental within −0.27 / +0.34 dB at r 0–1, alias 94.1 / 93.5
  dB, ring-down and zero-input decay identical to legacy. Legacy path unchanged and bit-identical. **Falsified if** the
  owner's blind round prefers the 0.4.0 ladder or Sub Lock on every route.

### D-036 0.5.0 candidates live in `Patch::syInternal`, not in host parameters — *Accepted*
- Promotion needs numerical evidence AND blind preference; until then no host ID, no state v5, no preset change. A promoted
  candidate gets an appended ID with an explicit legacy value for saved v4 states.

### D-037 Sub-share cap at −6 dB is inert; drive "thinning" is ladder loss + level matching — *Measured*
- Driven 808 sub share stays ≥ −1.0 dB up to 36 dB (E1, E2). The cap is implemented and tested (−0.4 dB target binds),
  but at the companion's −6 dB it never acts. Projection to H48 changes the E1 phone share by ≤ 0.35 dB.

### D-038 Host tail from the patch, non-decreasing per session — *Accepted, verified*
- Replaces the fixed 10 s (R-19). String layers retire at −140 dB energy, so the string bound uses 160/60 T60.

### D-039 Faceplate RELEASE bound per engine — *Accepted, verified in xuitest*
- Resolves R-18. Rebinding happens on the message thread when no gesture is open on the knob.

### D-040 0.5.1 ships the 0.5.0 design on the owner's instruction, without a blind round — *Accepted (owner)*
- The design reserved promotion for a blind preference; the owner decided directly. Recorded so later listening can
  revise any default. Old projects are protected by Engine Model 0.4 and legacy values (D-041).

### D-041 State v5: absent IDs of a v3/v4 state get LEGACY values, not new defaults — *Superseded by D-044*
- `xp::absentValue`: Engine Model 0.4, ladder Classic, lock Fundamental, drive Pre; other new IDs default to off. Tested
  on a dirty instance (v4 projects of Ladder Growl, Phone Growl 808, Foundation, Hollow Digital render bit-identically).

### D-042 STRING antialiasing: 4x polyphase IIR halfbands, not second-order ADAA — *Accepted, measured*
- Localised: the 33-tap 2x pair let saturation products above 22 kHz fold back. ADAA2 at 2x: 60.3 dB (no gain; my
  implementation was also numerically worse, so it is not shipped). IIR 2x: 78.7 dB. IIR 4x: 96.1 dB at 44.1 kHz,
  impulse centre still 16 samples, high band +0.32 sample at the crossover, non-linear phase near 20 kHz, CPU +13 %.

### D-043 Saturate drive replaces nothing; Harmonic stays the default type — *Accepted*
- Saturate (residual saturation at 2x) moves the fundamental by −0.25 dB at 18 dB (intermodulation), Harmonic by 0.000 dB:
  low end first, so Harmonic remains the default and Saturate is a choice.

### D-044 One engine; no older-engine mode and no state migration while X is in development — *Accepted (owner, 2026-12-05)*
- Owner: X is not in use yet, so it does not need to open projects made with older engines. Removed: the `x_model`
  (Engine Model 0.4 | 0.5) parameter and `Patch::model`, the 0.4.0 linear choke, the 0.4.0 STRING 2x FIR default, the
  model-0 mip detune path, `absentValue` legacy values, `makeFactoryPresets (true)` and `xrender --golden-legacy` (CI
  no longer checks the 0.3.1 / 0.4.0 golden packs; they stay in `audio_tests/` as history).
- State version 6. A state with any other version (0.1–0.5.1 projects and presets) is not migrated: the instance loads
  its startup preset. A current state missing IDs fills them with their defaults (deterministic).
- Parameter IDs carry no compatibility promise until a release (113 parameters). The Ladder Classic / Lock Fundamental /
  Drive Pre choices remain as sound options, not as an old-engine mode; `SynthParams` and `SynthInternal` defaults are
  the current engine (Hold, Low Band, Post, H48). Factory library audio unchanged: 0.5.1 golden 100/100 bit-identical.

### D-045 0.5.2 opens 0.5.1 projects: append-only IDs, a legacy Release lane — *Accepted (owner brief, 0.5.2)*
- Supersedes D-044's "no compatibility promise" for IDs: the owner has FL projects saved with 0.5.1. Host parameter IDs are
  append-only again (113 → 116: `vt_rel12`, `x_width`, `x_width_fc`). State v7. Versions 6 (0.5.1) and 7 load. Older
  states still fall back to the startup preset (D-044).
- `vt_release` (10..3000 ms, 0.5.1 lane) is kept. A v6 project keeps it driving the sound and the knob until the
  user moves the 12 s Release or chooses "Use the 12 s Release". New instances and presets use `vt_rel12`.

### D-046 New factory presets are appended after every legacy preset — *Accepted*
- The 32 E5 808s take IDs 100..131. Host program numbers and the legacy order are unchanged. The browser groups them
  by category. Startup and tests address presets by name.

### D-047 E2: measure and attribute first; no automatic de-densifying — *Proposed (owner decides)*
- The dyad shows no intermodulation (per-voice drive), detuned layers never double the fundamental, and mono presets
  do not overlap. What remains is a dense H2..H6 cluster on Ladder Growl / Reese / Warm Saw / Detuned Saw, which is also
  their character. A cut would trade identity for clarity without a listening test, so it waits for the owner.

### D-048 The 0.5.2 UI changes are rendered in 3D, not painted flat — *Accepted (owner instruction)*
- The owner asked for the new parts to be rendered through Blender. The scene (`x_unit.py`) gains a `052` layout; the
  0.3.1 dome unit stays reproducible with `XUNIT_LAYOUT=031`. Native code draws only live content.
- Parts that sit above the liquid (tube glass, clamps) come from a black / white background pair, so their alpha is
  solved, not keyed on brightness. Opaque parts take their colour from the main render, so the overlay has no seam.
- The tube axis has its own depth plane (`tube`), the plate its own (`plate`): the liquid and readouts land on the
  rendered geometry within a fraction of a pixel instead of the 2–3 % parallax of the panel plane.
