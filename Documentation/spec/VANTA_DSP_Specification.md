# VANTA — DSP Research, Architecture and Implementation Specification

**Purpose:** Technical source of truth for implementing VANTA in the existing X bass synthesizer repository.

**Engine name:** VANTA

**Product objective:** An original, physically informed modal bass synthesis engine whose raw output has weight, tightness, harmonic definition, consistent note behaviour, expressive attacks, and useful source voicing before corrective mixing.

---

# 1. Product definition

VANTA is a state-evolving modal synthesis engine designed around the behaviour of a plucked electric bass string and its excitation and sensing system.

It is not intended to be a conventional subtractive synthesizer with generic oscillators, a filter, and effects. The central sound-generation architecture is a bank of resonant modes, driven by controllable excitation events and observed through a pickup/sensing model.

The word “physically informed” is deliberate. VANTA should use physical principles where they produce useful behaviour, but it does not need to solve a complete finite-element model of a real bass string in real time.

## Desired raw sound

VANTA should produce:
- A stable and authoritative fundamental.
- Strong but controlled low harmonics.
- Useful midrange definition and harmonic density.
- A top end that remains musical rather than brittle.
- Tight low-frequency decay and controlled upper partial decay.
- Consistent perceived level across the note range without flattening musical dynamics.
- Realistic variation from pluck position, pickup position, velocity, and articulation.
- Natural repeated-note behaviour with old string energy continuing to ring.
- Controlled saturation/drive that enriches upper harmonics without unnecessarily damaging the sub.

“Mix-ready” means well-designed source generation and voicing. It does not mean a master limiter, a flattened envelope, or a fixed EQ curve that makes every note identical.

---

# 2. Architectural principles

## 2.1 Separate excitation from sensing

A pluck determines the initial modal energy. A pickup determines how the vibrating string is observed. These are different physical processes and must not be collapsed into one arbitrary per-mode gain curve.

Conceptually:

\[
x(t)=\sum_{k=1}^{N} q_k(t)
\]

where \(q_k(t)\) is the contribution of mode \(k\) to the string's displacement at the relevant observation point, before pickup spatial integration.

The sensed output is a weighted sum:

\[
y(t)=\sum_{k=1}^{N} P_k\,S_k(t)
\]

where:
- \(P_k\) represents spatial pickup response for mode \(k\).
- \(S_k(t)\) is the selected sensed modal quantity, such as displacement or velocity.

The implementation must make excitation weights and pickup/sensing weights independently testable.

## 2.2 One engine, not parallel engines

VANTA replaces the existing synthesis engine architecture.

- Remove the old VA engine as an active engine.
- Remove SCME as a selectable engine.
- Do not keep old engines for backward compatibility.
- Do not create a parallel “new engine” beside old engine paths.
- Replace the existing engine implementation in place where practical.
- Remove obsolete engine selectors, old engine-only parameters, and stale documentation.
- Previous preset/project compatibility is not a requirement. Do not allow compatibility constraints to prevent a clean VANTA architecture.

## 2.3 Physical model with practical approximations

Prioritize models that create audible improvement at reasonable CPU cost. Every additional state variable must have a clear purpose and validation method.

---

# 3. Modal state and numerical implementation

## 3.1 Modal frequencies

For an ideal flexible string:

\[
f_k = k f_0
\]

A stiff string may be approximated with inharmonicity:

\[
f_k = k f_0\sqrt{1+B k^2}
\]

where:
- \(f_0\) is the fundamental.
- \(k\) is the mode index.
- \(B\) is a stiffness/inharmonicity parameter.

Use a calibrated and bounded value of \(B\). Do not assume every bass string needs the same inharmonicity. The fundamental and mode frequencies must remain stable across note changes and pitch bend.

The modal angular frequency is:

\[
\omega_k=2\pi f_k
\]

## 3.2 Stable resonator update

A modal resonator may be represented as a damped complex state:

\[
z_k[n+1]=r_k e^{j\omega_k/F_s}z_k[n]
\]

A naïve float implementation that independently stores \(r\cos(\theta)\) and \(r\sin(\theta)\) can introduce radius error. For long decays, tiny per-sample coefficient errors accumulate into measurable T60 drift.

Use a numerically stable coefficient formulation. A useful form is:

\[
z[n+1]=z[n]+a z[n]
\]

with:

\[
a=r e^{j\theta}-1
\]

Compute the real and imaginary parts of \(a\) with cancellation-resistant expressions. For small \(x\), use `expm1`-style formulations where appropriate and:

\[
1-\cos(\theta)=2\sin^2(\theta/2)
\]

Do not calculate a small difference by subtracting two nearly equal floating-point values if a stable equivalent exists.

Use double precision for coefficient construction where useful, then store runtime coefficients in the precision selected by profiling. Test float runtime behaviour against a double or long-double reference.

## 3.3 Decay calibration

For a mode with T60 in seconds, the amplitude radius is:

\[
r_k=10^{-\frac{3}{F_s T_{60,k}}}
\]

This follows because amplitude must reach 0.001 after T60.

Validate the measured decay rather than assuming the equation guarantees correct runtime behaviour. Test long decay times, low frequencies, high frequencies, and multiple sample rates.

## 3.4 Phase and state continuity

- A note-on may initialize a new excitation layer.
- It must not reset the phase/state of older still-ringing excitation layers.
- Pitch bend and continuous parameter changes must not reset modal phase.
- Frequency coefficient changes must be smoothed or updated in a stable way.
- No abrupt discontinuity should occur when a mode is retuned.

---

# 4. Excitation model

## 4.1 Why the earlier excitation needs improvement

An idealized displacement-pluck model with an approximate \(1/k^2\) modal envelope is naturally dark. A fixed pluck position also creates spectral nulls. If the pluck point is close to a modal node, selected harmonics can be strongly suppressed.

Do not solve this structural limitation solely by applying large positive body tilt values to presets. That can make presets sound bright while leaving the underlying model physically and musically inflexible.

## 4.2 Pluck position

For a simplified point pluck at normalized position \(p\) along the string, a modal excitation term may include:

\[
E_k(p)\propto \frac{\sin(k\pi p)}{k^2}
\]

The exact exponent and scale depend on whether the model represents displacement, slope, force, or another excitation quantity. Treat this as a useful starting model, not a universal law.

Requirements:
- Pluck position must be independent of pickup position.
- Pluck-position nulls should be predictable and testable.
- Avoid accidental permanent nulls caused by a hard-coded default.
- Provide a useful default pluck position for bass.
- Normalize excitation carefully so that changing pluck position primarily changes timbre, not arbitrary output level.

## 4.3 Excitation types

Evaluate at least:
- Displacement-like pluck.
- Force/velocity-informed excitation.
- A practical hybrid excitation model.

Do not add a “realistic” label to a model unless its behaviour is tested and described honestly.

Excitation should support:
- Position-dependent modal weights.
- Velocity-dependent amplitude and brightness.
- A short attack transient.
- Per-strike state independent from previous strikes.

---

# 5. Pickup and sensing model

This is one of the highest-priority improvements because it directly affects harmonic balance and bass identity.

## 5.1 Velocity sensing

A simplified magnetic pickup model is more closely related to string velocity than pure displacement. For a sinusoidal modal displacement:

\[
q_k(t)=A_k(t)\sin(\omega_k t+\phi_k)
\]

the velocity is:

\[
\dot q_k(t)=\omega_k A_k(t)\cos(\omega_k t+\phi_k)
\]

A first-order velocity-sensing approximation therefore weights modal output by \(\omega_k\), changing the spectral balance.

Important: Do not simply multiply every mode by \(\omega_k\) and accept the resulting output. Calibrate the scale and level, and compare against displacement sensing and a practical hybrid model. The purpose is a credible pickup response, not an uncontrolled high-frequency boost.

## 5.2 Pickup position

For normalized pickup position \(q\), a simplified spatial modal factor is:

\[
P_{k,\text{position}}=\sin(k\pi q)
\]

This creates position-dependent reinforcement and cancellation.

## 5.3 Finite pickup aperture

A pickup senses over a finite spatial region, not at a mathematical point. A simplified uniform aperture of normalized width \(w\) gives:

\[
P_{k,\text{aperture}}=
\operatorname{sinc}\left(\frac{k\pi w}{2}\right)
\]

where:

\[
\operatorname{sinc}(x)=
\begin{cases}
\frac{\sin(x)}{x}, & x\ne 0\\
1, & x=0
\end{cases}
\]

A combined simplified pickup factor is:

\[
P_k=\sin(k\pi q)\operatorname{sinc}\left(\frac{k\pi w}{2}\right)
\]

This is a useful starting approximation. Validate the precise normalization and coordinate convention in code.

A Gaussian aperture approximation may also be evaluated:

\[
P_{k,\text{aperture}}=
\exp\left[-\frac{1}{2}(k\pi\sigma)^2\right]
\]

Choose one implementation based on measured response and controllability. Do not expose both to the user unless both offer meaningfully different sounds.

## 5.4 Pickup model acceptance tests

- Changing pickup position must change spectral balance in a predictable way.
- Finite aperture must attenuate sufficiently high spatial modes.
- Velocity sensing must produce a measurable, controlled spectral difference.
- Switching sensing modes must not cause an arbitrary loudness jump.
- Pickup position and pluck position must remain independent.
- No single pickup position should accidentally make the instrument unusable.

## 5.5 Research basis

Useful references to consult and verify during implementation:

- Guadagnin et al. (2017), *Analytical Modeling and Experimental Characterization of a Magnetic Pickup for Electric Guitar*, AES. Relevant to magnetic pickup behaviour and velocity-related sensing.
- Paiva et al. (2012), *Acoustics and Modeling of Pickups*. Relevant to pickup position, width, resonances, and nonlinearities.
- Literature on spatial aperture and pickup-position comb filtering.

Do not copy equations from a paper without checking assumptions, units, coordinate definitions, and applicability to a bass pickup.

---

# 6. Independent excitation layers

## 6.1 Problem

If all modal energy for a note is stored in one shared per-note state and a new strike resets or reinitializes a global harmonic/brightness state, old ringing energy can be re-brightened by the new strike.

That is not a correct representation of two independent plucks occurring at different times.

## 6.2 Required behaviour

Each strike must own its own state, at minimum:
- Modal amplitudes/states or an equivalent independent representation.
- Initial phase or excitation state.
- Its own decay/brightness evolution.
- Its own transient state if the transient is tied to that strike.

The voice output is the sum of active excitation layers:

\[
y(t)=\sum_{j=1}^{J} y_j(t)
\]

where \(J\) is bounded.

A per-layer brightness envelope may be represented as:

\[
h_j(t)=e^{-t/\tau_j}
\]

and a per-layer modal tilt can be represented as:

\[
G_{j,k}(t)=10^{\frac{\beta_j(t)\log_2(k)}{20}}
\]

Use a bounded, musically useful formulation. Avoid allowing a new strike to alter the spectral evolution of previous layers.

## 6.3 CPU and memory policy

Start with a practical bounded layer count, such as two or three layers per voice, then profile. Do not allocate on note-on.

When capacity is reached:
- Use a deterministic retirement policy.
- Prefer retiring the quietest/oldest layer when perceptually safe.
- Avoid abruptly cutting a loud layer.
- Consider a short fade or merging into a residual representation if required.
- Document the chosen policy.

The maximum layer count must be configurable at compile time or through a fixed preallocated design, not dynamically allocated during audio processing.

## 6.4 Acceptance tests

Render repeated notes with overlapping decays. Confirm:
- Old energy continues to decay without re-brightening.
- New strikes have independent attacks.
- No clicks appear when layers are retired.
- Layer saturation does not cause unbounded CPU or memory use.

---

# 7. Frequency-dependent damping

## 7.1 Motivation

A single T60 shared across all modes is usually too simple. Real strings lose energy differently across frequency. Higher modes often decay faster, and the relationship depends on string construction, winding, fret, instrument, and other factors.

## 7.2 Recommended model

A useful parameterization is a frequency-dependent loss rate:

\[
\sigma(f)=\sigma_0+\sigma_2 f^2
\]

Then:

\[
T_{60}(f)=\frac{\ln(1000)}{\sigma(f)}
\]

and the per-sample amplitude radius is:

\[
r(f)=e^{-\sigma(f)/F_s}
\]

An alternative artistically convenient parameterization is:

\[
T_{60}(f)=
\operatorname{clamp}
\left(
\frac{T_0}{1+\eta(f/f_r)^2},
T_{\min},
T_{\max}
\right)
\]

These are alternative parameterizations, not equations to stack blindly. Prefer the loss-rate formulation when implementing a physically interpretable decay model.

Keep maximum decay bounded, with a target maximum no greater than approximately 8 seconds unless a product requirement justifies more.

## 7.3 Important distinction

If a parameter is named \(\tau\), define whether it represents a time constant or a decay rate. Do not use the ambiguous expression `tau(f) = a + b*f^2` without defining units and whether increasing frequency increases or decreases decay time.

## 4. Pitch bend

When frequency changes, update the damping coefficients smoothly. Do not reset the modal state. Test glides across a wide interval and verify that decay remains continuous.

## 7.5 Acceptance tests

- T60 follows the intended curve over frequency.
- High modes decay faster or slower according to the selected model, predictably.
- Low-frequency sustain remains stable.
- No coefficient becomes unstable.
- Pitch bend does not produce clicks or sudden decay changes.

## 7.6 Research basis

Consult:
- Bensa et al. (2003), *Simulation of piano string vibration...*, for frequency-dependent losses and dispersion concepts.
- Research on stiff-string loss models.
- Recent bass-string modelling work that accounts for frequency- and fret-dependent damping.

A piano-string model is not automatically a bass-string model. Use it for principles, then calibrate the bass implementation.

---

# 8. Amplitude-dependent string tension and nonlinear modal behaviour

## 8.1 Why it matters

A real plucked string can change effective tension as it moves. This can produce amplitude-dependent pitch behaviour and interactions between modes. A fully nonlinear coupled-string model may be too expensive or difficult to control for the first implementation.

Start with a low-cost approximation and validate it.

## 8.2 Small-slope geometric approximation

For a string displacement represented by:

\[
y(x,t)=\sum_k q_k(t)\sin\left(\frac{k\pi x}{L}\right)
\]

a small-slope approximation to additional string length is:

\[
\Delta L\approx\frac{1}{2}\int_0^L
\left(\frac{\partial y}{\partial x}\right)^2 dx
\]

Using orthogonality:

\[
\Delta L\approx
\frac{\pi^2}{4L}
\sum_k k^2q_k^2
\]

For an ideal elastic string with effective axial stiffness \(EA\):

\[
\Delta T\approx EA\frac{\Delta L}{L}
\]

and, for small changes:

\[
\frac{\Delta f}{f}\approx\frac{\Delta T}{2T}
\]

Therefore an approximate shared tension state can be derived from modal energy/displacement.

This is an idealized small-displacement model. Wound bass strings have more complex effective stiffness and bending behaviour. Calibrate the model and bound its influence.

## 8.3 Implementation recommendation

First implementation:
- One scalar tension/nonlinearity state per excitation layer or string voice.
- Update at a controlled rate or derive from stable modal energy.
- Smooth the resulting frequency modulation.
- Keep the effect subtle and bounded.
- Do not reset modal phase.
- Include a parameter that can fully disable the effect for reference comparisons.

Do not begin with a full nonlinear coupling matrix unless measurements show that the simpler model is insufficient.

## 8.4 Acceptance tests

- Higher excitation amplitude creates a predictable change in pitch/tension behaviour.
- The effect reduces smoothly as the note decays.
- No unstable feedback or runaway frequency modulation.
- No audible zippering from control-rate updates.
- The feature is distinguishable from ordinary pitch modulation and does not simply sound like vibrato.

## 8.5 Research basis

Tolonen, Välimäki, and Karjalainen (2000), *Modeling of Tension Modulation Nonlinearity in Plucked Strings*, is a relevant starting point for tension modulation and modal interaction.

---

# 9. Velocity and articulation mapping

Velocity must not be only a final amplitude multiplier.

Use normalized velocity:

\[
v_n=\operatorname{clamp}(v/127,0,1)
\]

Possible amplitude mapping:

\[
A(v)=v_n^\gamma
\]

Possible brightness mapping:

\[
\beta(v)=\beta_{\min}
+(\beta_{\max}-\beta_{\min})v_n^\alpha
\]

The exact curves must be tuned and tested. Do not assume one exponent fits all articulations.

Velocity may influence:
- Excitation amplitude.
- Excitation brightness.
- Attack transient strength.
- Pluck excitation shape.
- Nonlinear drive amount.
- Amplitude-dependent tension.
- A limited amount of damping or articulation behaviour, if musically justified.

Each mapping must be independently bounded. Harder playing should not unpredictably change pitch or sustain.

Acceptance tests:
- Soft notes remain audible and retain a coherent fundamental.
- Hard notes gain useful definition and density.
- Velocity response is monotonic where intended.
- No sudden timbral jumps at velocity boundaries.
- Velocity does not cause uncontrolled peak levels.

---

# 10. Nonlinear source character and sub preservation

## 10.1 Current limitation

A single shared tanh stage before a static TPT SVF may produce harmonics, but it does not necessarily provide the desired bass-specific behaviour. The sub region can lose clarity or become excessively distorted as drive increases.

The objective is controlled harmonic enrichment, not generic distortion.

## 10.2 Split-band architecture to evaluate

Evaluate a complementary crossover separating low-frequency energy from the upper harmonic region.

Candidate crossover points to test:
- 70 Hz
- 90 Hz
- 110 Hz
- 130 Hz
- 160 Hz

Use a phase-coherent complementary crossover, such as a properly implemented Linkwitz–Riley design. Do not assume any arbitrary fourth-order crossover recombines flat.

Conceptually:

\[
x(t)=x_{\mathrm{low}}(t)+x_{\mathrm{high}}(t)
\]

\[
y(t)=x_{\mathrm{low}}(t)+N(x_{\mathrm{high}}(t))
\]

where \(N\) is a nonlinear processor.

The low band should remain clean or receive only a separately justified, very subtle treatment. The high band can receive controlled nonlinear enrichment.

## 10.3 Nonlinearity candidates

Evaluate:
- \(N(x)=\tanh(gx)\)
- \(N(x)=\frac{x}{\sqrt{1+(gx)^2}}\)

For antiderivative-based ADAA, derive the correct antiderivative for the selected function and implement stable small-delta handling. Do not use an incorrect antiderivative or assume two nonlinearities are interchangeable.

## 10.4 Oversampling and aliasing

Compare:
- Base-rate nonlinear processing.
- ADAA.
- ADAA plus 2x oversampling.
- Higher-rate reference rendering, such as 8x where practical.

A previous measurement reported the following harmonic-to-alias separation for a bright A4 test at +24 dB drive:

| Method | Measured harmonic-to-alias separation |
|---|---:|
| Eco | 37.3 dB |
| ADAA | 47.8 dB |
| ADAA + 2x | 56.3 dB |
| 8x reference | 58.3 dB |

These figures are historical measurements from the existing implementation, not guaranteed results for the new VANTA architecture. Reproduce the test and record new results.

## 10.5 Acceptance tests

- Fundamental and sub-band remain controlled as drive increases.
- Harmonic density increases in a useful way.
- Aliasing is measured, not judged only by ear.
- Crossover recombination is phase coherent.
- No unintended level jump occurs when changing drive or quality.
- Maximum drive cannot produce uncontrolled peaks or numerical instability.

Do not add a master limiter as a workaround for poor nonlinear gain staging.

---

# 11. Transient and mechanical articulation

A modal bank can sound too static if every note begins as a perfectly clean mathematical excitation.

Evaluate a separate, bounded transient layer for:
- Pick/finger contact.
- String attack noise.
- Bridge/body mechanical response.
- Subtle fret or string interaction when appropriate.

Possible implementation:
- Deterministic seeded noise burst.
- Short resonant filter bank.
- Velocity-dependent transient amplitude.
- Pluck-position-dependent spectral shaping.
- A bounded decay envelope.

Requirements:
- Transients must be optional and controllable.
- They must not mask the fundamental.
- They must not create broadband hiss on every note.
- They must be deterministic in tests when seeded.
- They must not require runtime allocation.
- They should be added only if listening tests show a meaningful improvement.

Do not add random noise merely to make a synthetic sound seem “real.”

---

# 12. Source voicing and note consistency

The engine should have a deliberate source-voicing system, but avoid destructive normalization.

Potential internal responsibilities:
- Note-range compensation.
- Fundamental stability.
- Modal energy calibration.
- Pickup output calibration.
- Velocity curve calibration.
- Peak management before output.
- Consistent perceived level across strings/notes.

Do not force every note to the same RMS or spectral centroid. Musical variation is desirable.

Measure:
- Peak level.
- RMS level.
- Crest factor.
- Fundamental-to-harmonic balance.
- Spectral centroid.
- Decay curve.
- Note-to-note level variation.
- Mono compatibility.

Build a test matrix across the entire supported note range and multiple velocities. Any compensation must be smooth across note transitions and must not create obvious velocity compression.

---

# 13. SIMD, data layout, and CPU architecture

SIMD is important for a production instrument, but it should follow a correct scalar reference implementation.

For a workload such as 8 voices × 32 modes, compare at least:

## 13.1 SIMD across voices

A structure-of-arrays or array-of-structures-of-arrays layout can place the same mode across several voices in adjacent lanes.

Conceptual layout:

`state[mode][voice]`

With AVX2, eight float lanes can represent eight voices. This can avoid a horizontal reduction across modes for each voice, because each lane accumulates one voice's output.

## 13.2 SIMD across modes

This can be efficient when there are fewer active voices and many modes per voice, but it may require horizontal reduction to obtain one output per voice.

## 13.3 Hybrid dispatch

Benchmark:
- Scalar.
- SIMD across modes.
- SIMD across voices.
- Hybrid strategy selected by active voice count.

Do not force one layout before benchmarking actual use cases.

## 13.4 Correctness

Keep a scalar reference path for tests, not as a parallel user-selectable engine. Compare SIMD output against scalar output within a documented tolerance across:
- Different notes.
- Different decay times.
- Different modal counts.
- Pitch bends.
- Layer overlaps.
- Nonlinear processing.

## 13.5 Real-time constraints

No allocations, locks, or unpredictable operations in the audio callback. Precompute immutable mode data where possible and update only the state that must change.

---

# 14. Quality modes and oversampling

If the product already supports quality settings, define them by measurable differences.

Possible policy:
- Eco: lowest CPU cost, acceptable aliasing and mode count.
- Normal: intended default balance.
- High: improved nonlinear quality and/or oversampling.

Do not make “High” simply run every part of the entire voice at 2x if selective oversampling provides the same quality at lower cost. Conversely, do not add complex selective oversampling unless it is stable and validated.

If oversampling introduces latency, report and compensate it correctly to the host. Test plugin latency reporting and automation behaviour.

---

# 15. Parameter smoothing and control-rate updates

Control-rate interpolation must not introduce audible errors or violate parameter bounds.

A previous implementation exposed a gain interpolation problem:
- Geometric interpolation between capped endpoints produced substantial errors near the cap.
- The corrected approach ramped uncapped gain and applied the cap per sample.
- A residual error remained at extreme settings due to exponential-versus-linear curvature over a 16-sample block.

Lessons:
- Define the parameter domain in which interpolation occurs.
- Apply nonlinear transforms and clamps in the correct order.
- Test worst-case parameter changes, not only defaults.
- Reduce control block size or use a more accurate interpolation curve where required.
- Never assume a 16-sample ramp is automatically accurate enough.

Test all parameters that influence modal frequency, decay, gain, tilt, pickup response, and nonlinear drive.

---

# 16. Existing implementation findings to account for

The existing codebase previously contained a modal engine with the following findings. Verify each against the current repository before relying on it.

1. **Float32 resonator coefficient error:** independently storing \(r\cos(\omega)\) and \(r\sin(\omega)\) caused small radius errors that accumulated over long decays. A cancellation-resistant complex increment formulation significantly improved measured decay and drift.
2. **Gain interpolation:** applying a cap before geometric interpolation produced large errors at extreme values. Ramp the uncapped quantity and apply the cap in the correct per-sample domain.
3. **Dark excitation:** an approximate \(1/k^2\) excitation envelope was structurally dark, with severe upper partial attenuation. Preset tilt alone is not a complete solution.
4. **Pluck-position nulls:** a pluck position near a modal node can suppress repeated harmonic families. The default position must be chosen intentionally.
5. **Retrigger state:** a shared harmonic evolution state can re-brighten old ringing energy after a new strike. Independent excitation layers are the preferred correction.
6. **Index-based damping:** damping solely by mode index is not a sufficiently flexible model for frequency-dependent string losses.
7. **No amplitude dependence:** the earlier modal model did not include amplitude-dependent tension or mode interaction.
8. **Nonlinear stage:** a shared tanh stage did not fully address sub preservation and bass-specific harmonic control.
9. **Performance:** scalar mode loops and branch-heavy updates need profiling before selecting SIMD layout.

These findings are starting points for inspection, not proof that the current repository still has the same implementation.

---

# 17. Suggested implementation order and gates

| Phase | Work | Gate to proceed |
|---|---|---|
| 1 | Consolidate one VANTA engine; remove old engine paths | Clean build; old engine selector/path gone |
| 2 | Stable modal state and decay | Pitch, T60, stability and drift tests pass |
| 3 | Separate excitation and pickup sensing | Pluck/pickup response tests pass |
| 4 | Independent excitation layers | Overlapping retriggers do not re-brighten old tails |
| 5 | Frequency-dependent damping | Frequency and pitch-bend decay tests pass |
| 6 | Velocity and amplitude-dependent tension | Predictable response; no instability |
| 7 | Split-band nonlinear character | Sub preservation and alias tests pass |
| 8 | Transient articulation | Audible benefit without noise or CPU spikes |
| 9 | SIMD and optimization | Benchmarked improvement with scalar agreement |
| 10 | Full validation | Full note/velocity/host matrix completed |

If implementation dependencies require reordering, explain the dependency and preserve the gates.

---

# 18. Acceptance test matrix

At minimum, render a repeatable test set across:
- Lowest supported note.
- Low register.
- Middle register.
- Upper bass register.
- Highest supported note.
- Soft, medium, and hard velocity.
- Short and long notes.
- Repeated notes with overlapping tails.
- Fast note sequences.
- Pitch bends and slides.
- Different pluck positions.
- Different pickup positions.
- Clean and driven settings.
- All quality modes.
- Supported sample rates.

For every render, retain enough metadata to reproduce:
- Sample rate.
- Note and velocity.
- Parameters.
- Quality mode.
- Random seed for any stochastic transient.
- Build/version identifier.

Measure:
- Fundamental frequency error.
- T60 error by mode/frequency.
- Long-term amplitude drift.
- Peak and RMS.
- Crest factor.
- Harmonic amplitudes.
- Aliasing energy.
- CPU time.
- Layer retirement artefacts.
- Mono compatibility.

Use listening tests in addition to numerical measurements. A numerically correct instrument can still be musically poor.

---

# 19. Research references and further reading

Use these as starting points. Verify full bibliographic details and retrieve the original papers before implementing paper-specific equations.

1. Guadagnin et al. (2017), *Analytical Modeling and Experimental Characterization of a Magnetic Pickup for Electric Guitar*. AES. Pickup physics and magnetic sensing.
2. Paiva et al. (2012), *Acoustics and Modeling of Pickups*. Pickup response, position, width, resonances, and nonlinearities.
3. Bensa et al. (2003), *Simulation of piano string vibration...*. Frequency-dependent losses and dispersion in string modelling. Use as a modelling reference, not as a direct bass-string specification.
4. Tolonen, Välimäki, and Karjalainen (2000), *Modeling of Tension Modulation Nonlinearity in Plucked Strings*. Amplitude-dependent tension and modal interaction.
5. Research on frequency-dependent and fret-dependent damping in bass guitar strings. Use to inform calibration and limitations of simple loss models.

Do not fabricate paper details, equations, or results. If a paper cannot be accessed, state that clearly and work from verified sources.

---

# 20. Final definition of done

VANTA is ready for production evaluation only when:
- It is the single active synthesis engine.
- Old VA/SCME engine selection and implementation paths are removed.
- The modal state is numerically stable.
- Pitch and decay are validated over the supported range.
- Excitation and pickup sensing are distinct and controllable.
- Repeated notes preserve old tails without re-brightening them.
- Frequency-dependent damping behaves predictably.
- Velocity and articulation are expressive without uncontrolled level or pitch changes.
- Nonlinear processing adds useful harmonics while keeping the sub controlled.
- CPU usage is measured at realistic polyphony.
- No real-time audio-thread safety violations are present.
- The plugin builds and is tested in supported hosts.
- Known limitations are documented honestly.

The final product should be one coherent VANTA architecture, not multiple engines kept alive for comparison or backward compatibility.
