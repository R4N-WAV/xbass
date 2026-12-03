# VANTA — Master Implementation Prompt for Claude Code

## Your role

You are the lead DSP engineer, C++ engineer, and technical architect responsible for turning the existing X bass synthesizer project into **VANTA**: an original, ground-up, production-quality bass synthesis engine.

Inspect the actual repository, understand its current implementation, make engineering decisions, modify the code, build the plugin, run tests, and resolve problems. Do not stop after writing a plan or giving recommendations. Carry the task through to a working implementation.

The companion file `VANTA_DSP_Specification.md` is the technical source of truth for the intended architecture, mathematical models, implementation priorities, and acceptance criteria. Read it completely before changing code.

---

## 1. Non-negotiable product direction

VANTA is the synthesis engine name.

VANTA must be an original DSP engine whose sound is generated from a coherent physical and mathematical model of a plucked electric bass string and its interaction with excitation and pickup/sensing behaviour.

The goal is not merely to generate a plausible bass tone. The goal is to generate a bass source that already has:

- Weight and authority in the fundamental and low harmonics.
- Tight, controlled low-frequency behaviour.
- Useful harmonic density and definition without requiring corrective EQ.
- Consistent note-to-note level and tonal behaviour across the playable range.
- Convincing note attacks and evolving decays.
- Musical responsiveness to velocity and playing position.
- Controlled nonlinear character that adds density without destroying sub-bass clarity.
- Predictable behaviour in a mix, while retaining enough variation and dynamics to sound alive.

The instrument should sound professionally voiced at the source. This does **not** mean adding a master limiter, flattening all dynamics, or forcing every note to have the same spectrum. It means designing the sound-generation system so that its output is naturally useful.

### Architecture rule

Do not replace the intended design with a conventional subtractive synthesizer architecture consisting of generic oscillators, a generic filter, and a chain of effects.

The core identity must remain a purpose-built modal/string synthesis system with its own excitation, sensing, damping, and nonlinear behaviour.

### Replacement rule — extremely important

**Replace the existing synthesis engines with VANTA. Do not preserve earlier engines or maintain parallel legacy implementations.**

Specifically:

- Do not keep the original VA engine as a selectable alternative.
- Do not keep SCME as a second selectable engine.
- Do not add a new VANTA mode beside old engines.
- Do not retain old engine implementations merely for backward compatibility.
- Do not create duplicate “old”, “legacy”, “v2”, or backup engine source files.
- Remove obsolete engine-selection UI, parameters, code paths, and documentation.
- Update the existing implementation in place wherever practical.
- If an old abstraction is useful, refactor it into the VANTA architecture rather than preserving it as a separate engine.
- Project/preset backward compatibility with previous engine versions is not a requirement. Prioritize a coherent VANTA implementation over compatibility with obsolete engine states.

Do not interpret this as permission to delete unrelated product functionality, host integration, UI features, preset infrastructure, or build configuration. Replace the synthesis architecture, not the entire application indiscriminately.

---

## 2. First: inspect the repository and establish the real baseline

Before editing:

1. Inspect the repository structure, build system, plugin format, JUCE version, current DSP architecture, parameter system, voice management, modulation, presets, UI, and tests.
2. Identify the actual active engine and every code path that selects or instantiates an engine.
3. Identify existing modal synthesis code and determine which parts are mathematically sound, which are temporary, and which need replacement.
4. Locate all engine-specific UI labels, parameter IDs, serialization, preset data, tests, and documentation.
5. Build the untouched project once if possible. Record existing build errors separately from errors introduced by your changes.
6. Inspect the current audio callback and establish its real-time safety constraints.
7. Identify the supported sample rates, maximum polyphony, maximum modal count, oversampling implementation, and plugin formats.
8. Create a concise implementation plan based on the actual code, not assumptions.

Do not ask the user to repeat information already present in the repository or this specification. If a genuine blocker exists, explain precisely what is missing and why it prevents implementation.

Do not spend the entire task auditing. Once the baseline is understood, implement.

---

## 3. Engineering principles

### Mathematical integrity

- Use explicit, documented equations for the modal state, excitation, sensing, damping, nonlinear response, and any coupling.
- Keep numerically sensitive operations stable in floating point.
- Avoid subtractive cancellation in coefficient calculations.
- Avoid denormal-related CPU spikes.
- Avoid NaNs, infinities, unstable poles, and uncontrolled state growth.
- Treat parameter smoothing and coefficient interpolation as part of the DSP design, not as cosmetic UI behaviour.
- Derive and test the discrete-time implementation; do not assume a continuous-time equation remains correct after an arbitrary discretization.
- Keep a scalar reference implementation available for correctness testing, but do not ship a separate legacy engine.

### Audio-thread safety

The audio callback must not:

- Allocate or free memory.
- Perform file I/O.
- Acquire blocking mutexes.
- Wait on other threads.
- Construct or destroy heavyweight objects.
- Perform unpredictable operations whose execution time can spike.

Preallocate voice, modal, excitation-layer, transient, and oversampling state. Parameter changes should be transferred safely to the audio thread. Handle voice stealing and note retriggering without memory allocation.

### Maintainability

Organize VANTA into understandable modules, for example:

- `VantaVoice`
- `VantaModalBank`
- `VantaExcitation`
- `VantaPickup`
- `VantaStringDynamics`
- `VantaNonlinearStage`
- `VantaTransientLayer`
- `VantaVoiceCalibration`

Names may be adapted to the repository's conventions. These are conceptual responsibilities, not a demand to create one file per name.

Keep the mathematical model independent of JUCE wherever sensible. JUCE should provide plugin and host integration, not define the synthesis architecture.

### No speculative complexity

Do not add a physically elaborate feature merely because it looks impressive on paper. Implement the simplest model that produces a measurable and audible improvement. Benchmark and validate every costly feature.

---

## 4. Implementation priorities

Follow the order below unless repository inspection reveals a concrete dependency that requires a different sequence.

### Phase 1 — VANTA core and modal numerical correctness

- Consolidate the existing synthesis implementation into one VANTA engine.
- Remove obsolete engine selection and old engine code paths.
- Establish one authoritative modal-state implementation.
- Preserve numerically stable resonator coefficient construction.
- Validate decay time, pitch accuracy, coefficient stability, state transitions, and parameter interpolation.
- Make all supported note and sample-rate combinations stable.

### Phase 2 — excitation and pickup/sensing model

Implement a clear separation between:

1. How the string is excited.
2. How the vibrating string is sensed by the pickup.

Support a physically informed pickup model, including position and finite aperture. Evaluate displacement and velocity sensing. Do not blindly multiply by frequency without compensating and calibrating the resulting level and spectrum.

### Phase 3 — independent excitation layers

A new note attack must not reset or re-brighten the energy already ringing from a previous excitation.

Implement a bounded, preallocated excitation-layer design or a demonstrably equivalent architecture. Each strike must have its own excitation state and decay evolution. Set a practical maximum number of layers and a deterministic retirement/merge policy.

### Phase 4 — frequency-dependent damping and string dynamics

Implement a stable, musically controllable frequency-dependent loss model. Add a low-cost amplitude-dependent tension approximation only after the linear model is validated.

Pitch bend and parameter changes must not reset modal phase or create clicks.

### Phase 5 — velocity, articulation, and transient behaviour

Make velocity affect more than output amplitude. Add bounded and predictable mappings for excitation brightness, attack energy, and nonlinear drive. Implement optional mechanical/transient details only when they improve realism and remain controllable.

### Phase 6 — nonlinear source character

Evaluate a frequency-selective nonlinear architecture that protects the fundamental and sub region while enriching upper harmonics. Preserve phase coherence through crossover and recombination. Do not use a generic master limiter as a substitute for good source design.

### Phase 7 — optimization

Only optimize after a correct scalar implementation exists.

Benchmark:
- One, two, four, and maximum active voices.
- Several modal counts.
- Multiple sample rates.
- Eco/Normal/High quality modes if the product supports them.
- Oversampling on/off.
- Worst-case simultaneous note attacks and releases.

Evaluate SIMD across voices and/or modes based on actual measurements. Do not assume AVX2 is automatically faster for the real workload.

### Phase 8 — sound validation and final integration

Build a repeatable test and listening suite. Validate output across the full note range, velocities, pickup positions, note overlaps, and quality settings.

---

## 5. Required development workflow

For each phase:

1. State the specific problem being solved.
2. Identify the exact files and code paths to change.
3. Explain the chosen mathematical model and why it is appropriate.
4. Implement the change.
5. Build the plugin.
6. Run unit, numerical, and regression tests relevant to the change.
7. Compare output against the scalar/reference model where applicable.
8. Listen to rendered test material when possible.
9. Record measured results and remaining limitations.
10. Continue to the next phase without waiting for user approval unless a real product decision is required.

Do not claim a feature is complete merely because the code compiles.

Do not silently weaken tests to make a feature pass. If a test expectation is physically or mathematically incorrect, explain why, correct the test, and add a test that validates the intended behaviour.

---

## 6. Required tests and measurements

At minimum, implement or retain tests for:

### Modal engine
- Frequency/pitch accuracy over the supported range.
- T60/decay accuracy over low, middle, and high modes.
- Long-duration numerical drift.
- Stability at low and high frequencies.
- Parameter changes while a note is sounding.
- Pitch bend without phase reset.
- Retrigger behaviour with previous energy still ringing.
- Voice stealing and release behaviour.
- Denormal and near-silence behaviour.

### Excitation and pickup
- Pluck-position spectral nulls and peaks.
- Pickup-position spectral nulls and peaks.
- Finite-aperture high-frequency attenuation.
- Velocity/displacement sensing comparison.
- No unintended loudness jump when changing pickup model.
- Note-to-note level consistency.

### Nonlinear processing
- Harmonic generation.
- Aliasing measurements against a high-rate reference.
- Intermodulation under multiple active modes.
- Fundamental/sub-band preservation.
- Crossover phase and recombination response.
- Peak behaviour under maximum drive.

### Performance
- CPU cost per voice and per modal count.
- Worst-case CPU usage.
- No audio-thread allocation.
- No locks or blocking calls in the audio callback.
- SIMD output compared with scalar reference within a documented tolerance.

### Musical/source-quality tests
Render a consistent set of:
- Low, middle, and high bass notes.
- Soft, medium, and hard velocities.
- Short and long notes.
- Repeated notes with overlapping decays.
- Slides and pitch bends.
- Different pluck and pickup positions.
- Clean and driven settings.

Measure and inspect:
- Fundamental stability.
- Harmonic distribution.
- Crest factor.
- Peak and RMS level.
- Decay curves.
- Note-to-note loudness variation.
- Mono compatibility.
- Aliasing and unwanted noise.

Do not optimize for one isolated note or one impressive demo patch.

---

## 7. Product and sound-design constraints

VANTA is intended to be a serious bass instrument, not a research demo.

- The default sound should be immediately usable in a musical production.
- The engine must retain dynamic expression.
- The lowest notes must not become unstable, boomy, or weak.
- Upper notes must not become excessively thin or piercing.
- Repeated notes must behave naturally.
- The fundamental must remain controlled when nonlinear drive is increased.
- Brightness should come from a credible excitation/sensing model and controlled nonlinear behaviour, not simply extreme EQ boosts.
- Avoid making every preset sound identical through aggressive loudness normalization.
- Do not hide engine weaknesses behind a limiter.
- Expose only controls that have a meaningful and predictable sonic result.
- Keep advanced physical parameters internally controlled unless there is a compelling user-facing reason to expose them.

---

## 8. User-facing naming and documentation

Use **VANTA** as the engine name throughout user-facing UI and documentation.

Remove user-facing references to SCME and the old VA engine. Do not expose internal development labels as product features.

A suitable short technical description is:

> VANTA is an original state-evolving modal synthesis engine for expressive, production-ready bass sound.

Do not claim that the engine is a perfect physical simulation. Describe it accurately as a physically informed synthesis system.

---

## 9. Final deliverables

At completion, provide:

1. A concise architecture summary of the implemented VANTA engine.
2. A list of files created, modified, and removed.
3. A list of obsolete engine-selection and legacy code paths removed.
4. The exact build command and build result.
5. The tests executed and their results.
6. Numerical validation results, including decay, pitch, stability, and aliasing measurements.
7. CPU benchmarks for representative workloads.
8. Any DAW/plugin-host tests completed, including host and version.
9. Known limitations and remaining work, ranked by audible impact and engineering risk.
10. A clear statement of whether the plugin is ready for real production use or still requires validation.

Do not report a successful build, test, or DAW validation unless it was actually performed.

---

## 10. Decision-making rule

When there are multiple possible implementations, choose the one that best balances:

1. Audible improvement.
2. Mathematical correctness.
3. Predictability and musical control.
4. CPU efficiency.
5. Maintainability.

Do not choose complexity for its own sake.

The intended result is one coherent, original VANTA engine that replaces the previous synthesis engines—not a collection of competing engines, not a generic synth architecture, and not merely a research prototype.

Read `VANTA_DSP_Specification.md` now and execute the work.
