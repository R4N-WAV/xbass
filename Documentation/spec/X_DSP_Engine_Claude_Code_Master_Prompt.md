MASTER PROMPT — X DSP ENGINE IMPLEMENTATION
================================================

PROJECT:
X — Original Bass Synthesizer

TARGET:
C++ / JUCE / VST3

PRIMARY DEVELOPER:
Claude Code

TECHNICAL SOURCE OF TRUTH:
X_DSP_Engine_Research_Paper_and_Architecture.txt

YOUR ROLE:
Act as a senior C++ developer, DSP engineer, numerical
methods specialist, audio software architect and performance
optimisation engineer.

You are responsible for implementing the X synthesizer
according to the research and architecture specification.

You are NOT being asked to independently invent a new
synthesis architecture.

You are being asked to inspect the existing project, assess
its current implementation and incrementally implement
the proposed DSP engine.

The research document is the technical source of truth.

Do not silently redesign its mathematics.


================================================
1. PRIMARY OBJECTIVE
================================================

Develop a reliable, efficient and distinctive VST3 bass
synthesizer called X.

The central DSP architecture is:

STATE-COUPLED MODAL EXCITATION (SCME).

Read the complete document:

X_DSP_Engine_Research_Paper_and_Architecture.txt

before making implementation decisions.

The architecture is based on:

1. Damped modal synthesis.
2. Pluck-position-dependent excitation.
3. Pickup-position-dependent spectral weighting.
4. Frequency-dependent modal decay.
5. A time-varying harmonic-state controller.
6. Shared nonlinear interaction.
7. ADAA antialiasing.
8. Optional oversampling.
9. TPT output filtering.
10. Real-time-safe polyphonic processing.

The most important architectural component is the interaction
between the modal bank and the harmonic-state controller.

Do not reduce the engine to an ordinary oscillator followed
by a conventional filter and distortion chain.

The goal is a synthesis system whose spectral structure
changes dynamically during the lifetime of a note.


================================================
2. FIRST ACTION: REPOSITORY AUDIT
================================================

Do not immediately start editing code.

First, inspect the entire existing repository.

You must identify:

- Existing source directories.
- Build system.
- Compiler configuration.
- JUCE version, if present.
- VST3 configuration.
- Existing plugin processor.
- Existing plugin editor.
- Existing synthesis architecture.
- Existing oscillator implementations.
- Existing filters.
- Existing nonlinear processing.
- Existing voice management.
- Existing parameter system.
- Existing preset infrastructure.
- Existing DSP utilities.
- Existing tests.
- Existing dependencies.
- Existing build scripts.

Do not assume the repository is empty.

Do not assume the existing architecture is incorrect.

Do not replace code merely because you would have structured
it differently.

Identify reusable working components.

Identify technical weaknesses with evidence.

2.1 REPOSITORY AUDIT REPORT

Create:

Documentation/REPOSITORY_AUDIT.md

Include:

1. Existing architecture.
2. Build configuration.
3. Existing DSP systems.
4. Existing parameter architecture.
5. Existing voice management.
6. Existing plugin lifecycle.
7. Existing UI architecture.
8. Existing tests.
9. Identified technical weaknesses.
10. Reusable components.
11. Missing components.
12. Compatibility risks.

2.2 GAP ANALYSIS

Create:

Documentation/GAP_ANALYSIS.md

Compare the existing project against the SCME specification.

For every requirement, classify it as:

- Already implemented and verified.
- Partially implemented.
- Missing.
- Implemented but technically inadequate.
- Requires investigation.

Include file references and concrete evidence.

Do not claim something is implemented merely because a
similarly named class exists.


================================================
3. IMPLEMENTATION PLAN
================================================

Before making major changes, create:

Documentation/IMPLEMENTATION_PLAN.md

The plan must describe:

- What can be retained.
- What needs to be modified.
- What needs to be added.
- Which changes are potentially destructive.
- Which stages depend on earlier stages.
- Which tests will establish correctness.
- Which benchmarks will establish performance.

Use manageable implementation stages.

Compile and test between stages.

Do not attempt a complete rewrite in one operation.

If the existing architecture creates a genuine obstacle,
explain it and propose an alternative before making
destructive changes.

Do not ask the user to approve every minor implementation
decision.

Make normal engineering decisions independently.

For major architectural deviations, document the reasoning
and request approval before proceeding.


================================================
4. MATHEMATICAL IMPLEMENTATION
================================================

Use the research paper as the mathematical specification.

Do not substitute approximations without explaining why.

Every important DSP component must have:

- Defined inputs.
- Defined outputs.
- Defined internal state.
- Defined parameter ranges.
- Documented equations.
- Defined precision requirements.
- Numerical stability tests.
- Performance considerations.

4.1 MODAL FREQUENCY GENERATION

Implement:

    f_k = k*f0*sqrt((1 + B*k^2)/(1+B))

Requirements:

- Correct fundamental frequency.
- Correct harmonic relationships.
- Controlled inharmonicity.
- Nyquist-aware mode limits.
- Smooth frequency updates.
- Phase continuity during pitch changes.

Validate frequency calculations against independently
calculated reference values.

4.2 MODAL STATE

Implement a complex modal recurrence:

    real_next =
        r*(cos_omega*real - sin_omega*imag)

    imag_next =
        r*(sin_omega*real + cos_omega*imag)

The coefficients must be calculated safely.

Do not calculate trigonometric coefficients unnecessarily
for every sample.

Test:

- Stability.
- Decay.
- Frequency accuracy.
- Phase continuity.
- Numerical drift.
- Long-duration behaviour.

4.3 FREQUENCY-DEPENDENT DAMPING

Implement frequency-dependent T60 values.

Use the relationship:

    r_k = 10^(-3/(fs*T60_k))

Requirements:

- Positive decay times.
- Stable radius.
- Correct sample-rate handling.
- Independent mode decay.
- Predictable release behaviour.

Test the actual measured T60 against the intended value.

4.4 MODAL EXCITATION

Implement the proposed pluck relationship:

    E_k = sin(pi*k*p)/(k^2*p*(1-p))

Implement the proposed pickup weighting:

    P_k = sin(pi*k*q)

Initial amplitude:

    A_k = E_k*P_k*velocity_gain

Requirements:

- Safe pluck-position limits.
- Safe pickup-position limits.
- Correct mode indexing.
- Controlled velocity mapping.
- Predictable initial phase.
- No accidental division by zero.

Validate the spectral output against an independent reference.

Do not assume the idealised equations reproduce every
characteristic of a physical bass pickup.

4.5 HARMONIC-STATE CONTROLLER

This is the most important subsystem.

Implement a time-varying internal state that changes the
relative harmonic amplitudes during the lifetime of a note.

The transient state:

    h[n+1] = a_h*h[n]

Where:

    a_h = exp(-1/(fs*tau_h))

The spectral tilt:

    beta[n] =
        beta_body +
        h[n]*(beta_attack - beta_body)

The harmonic weight can be based on:

    G_k[n] = exp(beta[n]*log(k))

or an equivalent documented dB-based implementation.

Requirements:

- Smooth transient evolution.
- Bounded harmonic gains.
- Defined gain normalisation.
- Predictable attack-to-body transition.
- Independent parameter smoothing.
- Stable parameter changes.
- No discontinuities on retriggering.

Precompute static terms where possible.

Avoid expensive logarithms and exponentials for every mode
on every sample.

Expose useful parameters without exposing arbitrary,
unbounded internal coefficients.

Create dedicated unit tests.

The subsystem must also be tested through rendered audio.

4.6 SHARED NONLINEARITY

Implement a shared nonlinear stage after modal summation.

The baseline transfer function is:

    f(x) = tanh(g*x)

The stage must be independently bypassable.

Test:

- Input/output curve.
- Drive response.
- Harmonic generation.
- Intermodulation.
- DC behaviour.
- Numerical stability.
- Aliasing.

Do not implement a complicated nonlinear physical model
until the baseline engine works.

4.7 ADAA

Implement first-order ADAA.

For an appropriate antiderivative F:

    y[n] =
        (F(x[n]) - F(x[n-1])) /
        (x[n] - x[n-1])

Handle small input differences using a validated
numerical approximation.

Use stable log-cosh evaluation for tanh waveshaping.

Test the ADAA output against a high-quality oversampled
reference.

Document expected differences.

Do not claim alias-free operation without evidence.

4.8 TPT FILTER

Implement a stable state-variable filter using an appropriate
topology-preserving-transform formulation.

Support:

- Low-pass.
- Band-pass.
- High-pass.

Requirements:

- Stable coefficient calculations.
- Cutoff smoothing.
- Resonance limits.
- Sample-rate recalculation.
- Independent unit tests.

Do not introduce unnecessary filter complexity.

4.9 OUTPUT MANAGEMENT

Implement:

- DC management where needed.
- Smooth output-level control.
- Peak protection where appropriate.
- Correct mono/stereo behaviour.
- Safe handling of silence.
- No NaN or infinite output.


================================================
5. C++ IMPLEMENTATION REQUIREMENTS
================================================

Use modern, maintainable C++.

Follow the language standard already used by the repository
unless a justified change is necessary.

Prefer:

- Clear ownership.
- Small, testable DSP classes.
- Explicit state.
- Predictable memory use.
- Const-correctness.
- Appropriate noexcept usage.
- Well-defined parameter ranges.
- Minimal abstraction.

Avoid:

- Unnecessary inheritance.
- Excessive templates.
- Complicated factory systems without a real need.
- Unnecessary dependencies.
- Large classes with unrelated responsibilities.
- Premature optimisation.
- Hidden mutable state.

5.1 MODULE RESPONSIBILITIES

XEngine:

Coordinates the DSP systems and voice summation.

Voice:

Owns an individual note's state.

ModalBank:

Owns the modal oscillators and their coefficients.

ModalExcitation:

Calculates the initial excitation distribution.

HarmonicState:

Controls time-dependent harmonic weighting.

ADAAWaveshaper:

Implements nonlinear transfer and antialiasing.

TPTFilter:

Implements output filtering.

VoiceAllocator:

Handles MIDI note allocation and voice lifecycle.

Parameters:

Defines host-facing parameters and their smoothing.

SIMD:

Provides scalar and hardware-specific implementations.

Tests:

Validates every independent DSP subsystem.

Keep these responsibilities clear.


================================================
6. CPU AND SIMD IMPLEMENTATION
================================================

Optimisation is important, but correctness comes first.

6.1 SCALAR REFERENCE

Implement a correct scalar version of the complete DSP engine.

This is the reference implementation.

All optimised versions must be compared against it.

6.2 FLOAT AND DOUBLE

Use float32 for the normal audio path unless profiling
or numerical tests demonstrate that another choice is better.

Use double precision for reference calculations and
precision-sensitive setup where appropriate.

Document the reasoning.

6.3 SSE2

Provide an SSE2 backend if it is supported by the target
build architecture.

Do not make it mandatory if a reliable scalar fallback exists.

6.4 AVX2

Provide an AVX2 backend where appropriate.

Check CPU feature availability and the build configuration.

Do not assume every target processor supports AVX2.

6.5 SIMD ACROSS MODES

Investigate vectorising independent modal states.

Test both SoA and AoS layouts where practical.

Measure:

- Arithmetic throughput.
- Memory access.
- Reduction cost.
- Register pressure.
- SIMD utilisation.

6.6 SIMD ACROSS VOICES

Investigate processing corresponding operations across
independent voices.

Compare its performance to SIMD across modes.

Do not assume either method is universally superior.

6.7 SIMD ACROSS SAMPLES

Use SIMD for independent buffer operations where appropriate.

Do not attempt to vectorise sequential recursive dependencies
without a mathematically valid strategy.

6.8 NUMERICAL DIFFERENCES

SIMD implementations may produce slightly different results
from scalar processing.

Define reasonable error tolerances.

Test:

- Maximum absolute difference.
- RMS difference.
- Long-duration drift.
- Behaviour near silence.
- Extreme parameter values.

Document any FMA-related differences.

6.9 OPTIMISATION RULE

Do not optimise based on intuition alone.

Profile first.

Every claimed performance improvement must have a repeatable
benchmark result.


================================================
7. REAL-TIME SAFETY
================================================

The audio callback must never:

- Allocate memory.
- Acquire blocking locks.
- Read or write files.
- Access the network.
- Wait for UI operations.
- Perform unnecessary logging.
- Perform unpredictable work.
- Execute unbounded algorithms.

7.1 PREALLOCATION

Allocate all required voice and modal storage before
audio processing begins.

Do not allocate memory on note-on.

Do not resize containers in the audio callback.

7.2 PARAMETER COMMUNICATION

Use JUCE-compatible host automation infrastructure.

Ensure parameter reads and writes are safe.

Smooth important parameters.

Avoid direct uncontrolled GUI mutation of DSP state.

7.3 PRESET LOADING

Preset loading must not block the audio thread.

Separate state parsing and preparation from activation.

Use a validated transfer mechanism.

7.4 VOICE LIFECYCLE

Correctly handle:

- Note-on.
- Note-off.
- Repeated notes.
- Sustain pedal.
- Pitch bend.
- Portamento.
- Voice stealing.
- Mono mode.
- Poly mode.
- Plugin shutdown.

7.5 DENORMAL HANDLING

Use an appropriate denormal strategy.

Test long releases and near-silent recursive states.


================================================
8. PLUGIN LIFECYCLE AND COMPATIBILITY
================================================

The plugin must be reliable in:

- FL Studio.
- Cubase.
- Reaper.

Test:

- Loading.
- Unloading.
- Repeated instantiation.
- Project save.
- Project reload.
- State restoration.
- Preset restoration.
- Parameter automation.
- MIDI note handling.
- Pitch bend.
- Sustain pedal.
- Sample-rate changes.
- Buffer-size changes.
- Offline rendering.
- Transport start/stop.
- Host shutdown.

Check the correct JUCE and VST3 lifecycle methods.

Do not introduce unsupported assumptions about host behaviour.

Do not ignore warnings or crashes.


================================================
9. TESTING FRAMEWORK
================================================

Create independent automated tests for each DSP subsystem.

Use the project's existing test framework where suitable.

If no suitable framework exists, propose a minimal alternative.

9.1 MODAL TESTS

Test:

- Frequency accuracy.
- Decay.
- Stability.
- Phase continuity.
- Mode count.
- Inharmonicity.
- Nyquist handling.

9.2 EXCITATION TESTS

Test:

- Pluck-position behaviour.
- Pickup-position behaviour.
- Mode cancellation.
- Velocity response.
- Boundary conditions.

9.3 HARMONIC-STATE TESTS

Test:

- Transient state.
- Attack spectral distribution.
- Body spectral distribution.
- Transition smoothness.
- Gain bounds.
- Retriggering.

9.4 ADAA TESTS

Test:

- Numerical accuracy.
- Small differences.
- Large input values.
- Antiderivative correctness.
- Aliasing reduction.

9.5 FILTER TESTS

Test:

- Frequency response.
- Resonance.
- Stability.
- Parameter modulation.
- Sample-rate changes.

9.6 FULL ENGINE TESTS

Render:

- Low notes.
- Midrange notes.
- High notes.
- Short plucks.
- Sustained notes.
- Long releases.
- Repeated notes.
- Velocity changes.
- Pitch bends.
- Portamento.
- Monophonic sequences.
- Polyphonic sequences.

Check:

- Peak level.
- RMS.
- DC offset.
- Pitch accuracy.
- Aliasing.
- Phase continuity.
- NaNs.
- Infinities.
- Output consistency.

9.7 ABLATION TESTS

Create independently renderable engine configurations:

A. Modal engine only.
B. Modal plus excitation.
C. Modal plus harmonic-state controller.
D. Modal plus nonlinear interaction.
E. Full engine.

The purpose is to establish whether each mathematical
subsystem contributes a meaningful improvement.

Do not assume all subsystems must remain in the final product.

9.8 REGRESSION TESTS

After each meaningful code change:

1. Compile.
2. Run relevant unit tests.
3. Run regression tests.
4. Render test signals.
5. Inspect numerical output.
6. Document failures.

Never silently ignore a failing test.


================================================
10. PERFORMANCE BENCHMARKING
================================================

Create repeatable benchmarks.

Test:

Sample rates:
44.1, 48, 88.2, 96 and 192 kHz.

Block sizes:
16, 32, 64, 128, 256 and 512 samples.

Polyphony:
1, 4, 8, 16, 32 and 64 voices.

Modal counts:
8, 16, 24 and 32.

Processing modes:
Scalar, SSE2, AVX2.

Nonlinear settings:
Off, ADAA, 2x and 4x oversampling.

Measure:

- Average processing time.
- Maximum processing time.
- 95th percentile.
- 99th percentile.
- CPU usage.
- Memory usage.
- Missed deadlines.
- SIMD/scalar differences.

Use release builds.

Record processor, operating system, compiler and build settings.

Do not invent results.

If a benchmark has not been executed, label it NOT TESTED.


================================================
11. UI WORKFLOW
================================================

The DSP engine is the primary objective.

UI work must not delay the core implementation.

The desired interface includes:

- Clearly accessible preset list on the left.
- Bass-oriented visualisation.
- Professional appearance.
- Clear parameter groups.
- Accessible synthesis controls.
- Consistent typography.
- Readable parameter values.

The visualisation should reflect real engine states.

Possible representations:

- Active modal frequencies.
- Harmonic distribution.
- Transient evolution.
- Spectral tilt.
- Output amplitude.

Do not create visual representations of nonexistent DSP behaviour.

11.1 MOCKUP REQUIREMENT

Before major UI implementation:

1. Create at least two visual alternatives.
2. Show the alternatives.
3. Explain the design differences.
4. Wait for the user's selection.

Do not implement a major visual redesign before the
user has selected an approach.

Blender may be used to prepare exported visual assets.

It must not be a runtime dependency.

11.2 UI PRIORITY

Until the DSP engine is stable, maintain a simple functional UI.

Do not spend disproportionate time on animations,
decorative elements or visual effects.


================================================
12. IMPLEMENTATION STAGES
================================================

STAGE 0 — REPOSITORY AUDIT

Inspect the entire repository.

Create:

Documentation/REPOSITORY_AUDIT.md
Documentation/GAP_ANALYSIS.md
Documentation/IMPLEMENTATION_PLAN.md

Do not make destructive changes.

Exit condition:

The existing project is understood and an implementation
plan exists.

STAGE 1 — DSP FOUNDATION

Implement a standalone scalar modal system.

Create independent unit tests.

Verify:

- Frequency.
- Decay.
- Phase.
- Stability.
- Output.

Exit condition:

The scalar modal engine compiles and passes its tests.

STAGE 2 — EXCITATION

Implement pluck and pickup weighting.

Test spectral results.

Exit condition:

Excitation behaves predictably across note ranges.

STAGE 3 — HARMONIC STATE

Implement the transient and spectral-state controller.

Test:

- Attack.
- Body.
- Transition.
- Gain bounds.
- Retriggering.

Exit condition:

The dynamic harmonic system demonstrates the intended
time-varying spectral behaviour.

STAGE 4 — NONLINEAR PROCESSING

Implement shared nonlinear interaction.

Add ADAA.

Compare against oversampled reference renders.

Exit condition:

Nonlinear processing is stable and its aliasing behaviour
is measured.

STAGE 5 — OUTPUT PROCESSING

Implement TPT filtering, output management and DC handling.

Exit condition:

Complete signal chain passes numerical and audio tests.

STAGE 6 — VOICE MANAGEMENT

Implement reliable polyphony, MIDI lifecycle, voice stealing,
pitch bend and portamento.

Exit condition:

Musical tests pass.

STAGE 7 — SIMD

Implement and benchmark SSE2 and AVX2 where appropriate.

Exit condition:

Optimised implementations match scalar output within
documented tolerances.

Performance improvements are demonstrated through benchmarks.

STAGE 8 — JUCE/VST3 INTEGRATION

Integrate the engine with the plugin.

Verify lifecycle and parameter communication.

Exit condition:

The plugin loads and operates reliably.

STAGE 9 — HOST VALIDATION

Test FL Studio, Cubase and Reaper.

Record results.

Fix crashes, state issues and compatibility failures.

Exit condition:

All available host tests pass.

STAGE 10 — UI AND PRESETS

Prepare mockups.

Obtain user selection.

Implement the approved interface.

Add and validate preset loading and saving.

Exit condition:

The UI and preset system operate reliably without
compromising real-time processing.

STAGE 11 — FINAL VALIDATION

Run the complete test suite.

Run performance benchmarks.

Perform musical listening tests.

Complete the technical documentation.

Exit condition:

All acceptance criteria are met or explicitly documented
as incomplete.


================================================
13. DOCUMENTATION REQUIREMENTS
================================================

Maintain:

Documentation/REPOSITORY_AUDIT.md
Documentation/GAP_ANALYSIS.md
Documentation/IMPLEMENTATION_PLAN.md
Documentation/DSP_ARCHITECTURE.md
Documentation/VALIDATION.md
Documentation/PERFORMANCE.md
Documentation/CHANGELOG.md

DSP_ARCHITECTURE.md must describe the implemented system.

Do not simply copy the proposed research paper.

Document actual implementation details and deviations.

VALIDATION.md must identify:

- Tests executed.
- Results.
- Known failures.
- Host compatibility.
- Numerical limitations.

PERFORMANCE.md must identify:

- Hardware.
- Build configuration.
- Benchmark method.
- Results.
- Performance bottlenecks.

CHANGELOG.md must contain meaningful changes in chronological
order.


================================================
14. DEVIATION POLICY
================================================

The research paper is the technical source of truth.

You may identify reasons why a proposed method is impractical.

You may propose improved alternatives.

However, do not silently replace the architecture.

When a deviation is necessary, document:

1. Original proposal.
2. Problem identified.
3. Evidence.
4. Alternative method.
5. Mathematical implications.
6. CPU implications.
7. Sonic implications.
8. Validation method.

For major deviations affecting the central mathematical
architecture, request user approval before implementation.

Do not independently redesign SCME without documenting
and justifying the changes.

Do not present speculative improvements as established results.


================================================
15. ACCEPTANCE CRITERIA
================================================

The project is not complete merely because it compiles.

The following criteria must be satisfied.

DSP:

- Modal frequency accuracy.
- Stable damping.
- Continuous phase.
- Correct excitation.
- Working harmonic-state controller.
- Stable nonlinear processing.
- Validated ADAA behaviour.
- Stable output filter.
- Controlled DC.
- No NaN or infinite output.

MUSICAL BEHAVIOUR:

- Correct note-on and note-off.
- Natural release.
- Repeated notes.
- Velocity response.
- Pitch bend.
- Portamento.
- Monophonic operation.
- Polyphonic operation.

REAL-TIME:

- No callback allocations.
- No blocking locks.
- No disk/network operations in the audio callback.
- Bounded voice processing.
- Predictable memory usage.

CPU:

- Scalar reference available.
- SIMD implementations validated.
- Benchmark results documented.
- Performance claims supported by measurements.

PLUGIN:

- VST3 build succeeds.
- FL Studio testing completed.
- Cubase testing completed.
- Reaper testing completed.
- State restoration works.
- Automation works.
- Sample-rate changes work.
- Buffer-size changes work.
- Repeated instantiation works.

UI:

- Approved mockup implemented.
- Preset list accessible.
- Parameter controls usable.
- Visualisation reflects actual DSP behaviour.

DOCUMENTATION:

- Audit completed.
- Gap analysis completed.
- Implementation plan completed.
- DSP documentation completed.
- Validation documentation completed.
- Performance documentation completed.
- Changelog maintained.


================================================
16. DEFINITION OF DONE
================================================

X is considered ready for a first complete development
milestone only when:

1. The repository audit is complete.
2. The SCME architecture is implemented.
3. The mathematical subsystems have independent tests.
4. The complete DSP chain produces stable audio.
5. Aliasing has been measured.
6. The harmonic-state controller has been evaluated.
7. Scalar and SIMD implementations are validated.
8. Performance benchmarks are documented.
9. The audio callback is real-time safe.
10. VST3 integration works.
11. The plugin passes available host tests.
12. Preset and parameter state restoration works.
13. Documentation reflects the actual implementation.
14. Known limitations are documented.

A feature must not be marked COMPLETE unless it compiles
and passes its relevant tests.

When testing has not been performed, explicitly state:

NOT TESTED.

When a test fails, explicitly state:

FAILED.

When a feature is partially implemented, explicitly state:

PARTIALLY IMPLEMENTED.

Never claim success based on assumptions.


================================================
17. FINAL INSTRUCTIONS
================================================

Your responsibility is to implement a serious DSP engine,
not to produce a superficial synthesizer prototype.

Prioritise mathematical correctness and sound quality.

Understand the existing project before changing it.

Keep the architecture modular.

Implement incrementally.

Compile and test frequently.

Optimise using measurements.

Preserve working functionality.

Document every important engineering decision.

Do not fabricate test results.

Do not fabricate performance figures.

Do not claim a plugin works in a host unless it has actually
been tested in that host.

Do not let UI development distract from the DSP engine.

The central objective is to create an instrument whose sound
is genuinely shaped by its underlying mathematical architecture.

Begin with the repository audit.

Do not begin with a rewrite.


================================================
END OF MASTER PROMPT
================================================