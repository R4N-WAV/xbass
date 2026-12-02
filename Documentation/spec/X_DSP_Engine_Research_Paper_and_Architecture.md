X — DSP ENGINE RESEARCH PAPER AND ARCHITECTURE
================================================

PROJECT
X — Original Bass Synthesizer

TARGET
C++ / JUCE / VST3

DOCUMENT TYPE
DSP Research Paper and Engineering Specification

ARCHITECTURE
State-Coupled Modal Excitation (SCME)

STATUS
Proposed architecture. Experimental validation required.

PRIMARY OBJECTIVE
Develop a distinctive, mathematically grounded bass synthesis engine
whose sound-generation architecture is designed together with its
real-time CPU execution strategy.


================================================
1. EXECUTIVE SUMMARY
================================================

1.1 THE OBJECTIVE

X should not be designed as a conventional subtractive synthesizer
with several familiar synthesis modules combined into one plugin.

Its identity should originate from the mathematical behaviour of
its sound-generation system.

The proposed direction is a state-dependent modal synthesis
architecture in which each note is represented by a collection
of independently evolving spectral components.

A note is not treated as a static waveform. It is treated as a
time-dependent acoustic state.

The note's spectrum evolves through:

- Independently damped harmonic modes.
- Frequency-dependent energy decay.
- Controlled harmonic phase relationships.
- Time-varying spectral tilt.
- Transient-to-body spectral transitions.
- Pluck-position-dependent excitation.
- Pickup-position-dependent spectral cancellation.
- Nonlinear interaction between modes.
- Optional frequency-dependent dispersion.

These mechanisms provide a foundation for a recognisable bass
sound without relying on conventional subtractive synthesis as
the primary sound-generation method.

1.2 PROPOSED ARCHITECTURE

The proposed architecture is called:

STATE-COUPLED MODAL EXCITATION (SCME).

This is a descriptive name for the proposed architecture.
It is not a claim of mathematical novelty, prior-art novelty,
or patent-level originality.

SCME combines established mathematical concepts in a proposed
configuration:

1. Pluck-shaped modal excitation.
2. A bank of independently evolving damped modes.
3. A shared time-varying harmonic-state controller.
4. Frequency-dependent damping and dispersion.
5. Shared nonlinear interaction.
6. Antialiasing through ADAA and selective oversampling.
7. A real-time-safe polyphonic execution architecture.

The defining design idea is that the modal components are not
controlled by static spectral coefficients alone.

Their relative amplitudes evolve according to a shared internal
note state.

The attack can therefore have a different spectral identity
from the sustain of the same note.

1.3 IMPORTANT DISTINCTION

The component techniques are established DSP concepts.

The proposed contribution is their organisation, parameterisation
and interaction inside X.

The audible identity of X must be established through listening
tests and controlled comparisons.

A mathematically sophisticated architecture is not automatically
a musically useful architecture.

1.4 PRIMARY ENGINEERING DECISIONS

Main sound generation:
Damped modal synthesis.

Excitation:
Pluck-position-dependent modal excitation.

Spectral evolution:
Low-dimensional time-varying harmonic state.

Frequency model:
Harmonic modes with optional stiff-string inharmonicity.

Nonlinear processing:
First-order ADAA, with oversampling as an alternative or supplement.

Output filtering:
Topology-preserving-transform state-variable filter.

Primary audio state:
float32 unless validation demonstrates a need for greater precision.

Coefficient calculations:
double precision where appropriate.

SIMD:
Scalar reference implementation first; SSE2 and AVX2 backends later.

Plugin:
Existing repository framework, with JUCE preferred if the
repository does not already have a suitable framework.

Real-time model:
Preallocated, bounded audio processing.


================================================
2. RESEARCH METHODOLOGY
================================================

2.1 RESEARCH PRIORITIES

The research should prioritise:

1. Peer-reviewed publications.
2. Academic and university research.
3. Established physical-modelling literature.
4. Original research by recognised audio DSP researchers.
5. Official CPU architecture documentation.
6. Official JUCE and VST3 documentation.
7. Reproducible open-source DSP implementations.

2.2 EVIDENCE CLASSIFICATION

All major statements should be separated into four categories.

ESTABLISHED MATHEMATICS:
Results derived from established mathematical or signal-processing
principles.

PUBLISHED RESEARCH:
Techniques and findings documented in publications.

PROPOSED X ADAPTATION:
An engineering configuration proposed for this synthesizer.

EXPERIMENTAL HYPOTHESIS:
A proposed feature whose sonic usefulness, stability or performance
must be established through experiments.

For example, stiff-string inharmonicity is an established physical
phenomenon. The suggestion that dynamically coupling it to a
transient harmonic state will improve X's musical identity is
an experimental hypothesis.


================================================
3. MATHEMATICAL FOUNDATIONS
================================================

3.1 REPRESENTING A SOUND AS MODES

A general time-dependent modal representation is:

    x(t) = SUM[k=1..N] A_k(t) * cos(phi_k(t))

Where:

x(t)       = generated output.
N          = number of active modes.
A_k(t)     = time-varying amplitude of mode k.
phi_k(t)   = instantaneous phase of mode k.

Instantaneous frequency is:

    f_k(t) = (1 / 2*pi) * d(phi_k(t)) / dt

This representation separates three important properties:

1. Modal amplitude.
2. Modal frequency.
3. Modal phase.

For X, the modal amplitudes should not be fixed throughout
the lifetime of a note.

Instead:

    A_k(t) = F(k, q(t), p)

Where:

k          = mode index.
q(t)       = evolving internal note state.
p          = user-controlled parameter collection.

This relationship is the foundation of the proposed
state-dependent harmonic system.

3.2 HARMONIC FREQUENCY RELATIONSHIPS

For an ideal flexible string:

    f_k = k * f_0

Where:

f_0 = fundamental frequency.
k   = partial index.

Real strings can exhibit inharmonicity due to bending stiffness.

A commonly used stiff-string approximation is:

    f_k = k*f_0*sqrt((1 + B*k^2)/(1 + B))

Where:

B = inharmonicity coefficient.

When B is zero, the partials are harmonically related.

As B increases, upper partials become progressively sharper
relative to exact integer multiples of the fundamental.

This equation should be treated as an idealised stiff-string
frequency model, not as a complete model of an electric bass.

PROPOSED X USE:

Start with B = 0.

Introduce controlled inharmonicity only after the basic modal
engine has been validated.

Avoid large values that create an excessively stretched spectrum.

3.3 FREQUENCY-DEPENDENT DECAY

A damped sinusoidal mode can be represented as:

    A_k(t) = A_k(0) * exp(-t / tau_k)

Where:

A_k(0) = initial amplitude.
tau_k  = amplitude-decay time constant.

A proposed frequency-dependent decay model is:

    tau_k = tau_0 / (1 + d*(k-1)^p)

Where:

tau_0 = low-frequency decay time.
d     = damping differentiation.
p     = curve-shape control.

This allows upper modes to decay faster than lower modes.

A decay time can also be described using T60, the time required
for amplitude to decrease by 60 dB.

For a discrete-time amplitude decay coefficient:

    r_k = 10^(-3 / (fs * T60_k))

Where:

fs      = sample rate.
T60_k   = decay time of mode k in seconds.

The update is:

    A_k[n+1] = r_k * A_k[n]

The T60 representation is recommended for user-facing decay
parameters because its units are meaningful.

3.4 MODAL PHASE

A discrete-time phase update is:

    phi_k[n+1] = phi_k[n] + 2*pi*f_k[n]/fs

Phase must remain continuous when pitch or other parameters change.

Do not reset active oscillator phases when updating frequency.

A phase discontinuity can create a click or broadband transient.

A complex modal representation is useful:

    z_k[n] = a_k[n] + j*b_k[n]

    z_k[n+1] = r_k * exp(j*omega_k) * z_k[n]

Where:

r_k       = damping radius.
omega_k   = angular frequency per sample.
j         = imaginary unit.

The audible modal output is:

    x_k[n] = real(z_k[n])

This recurrence can be implemented using real-valued state
and precomputed sine and cosine coefficients.

3.5 NUMERICAL STABILITY OF MODES

For a damped modal recurrence, the stability condition is:

    0 <= r_k <= 1

For a decaying mode:

    0 <= r_k < 1

The coefficients must be calculated from validated frequencies
and positive decay times.

Never allow invalid parameter values to produce a radius greater
than one unintentionally.

Frequency changes should update the rotation coefficients without
resetting the complex modal state.

For long-term operation, test numerical drift against a
double-precision reference.


================================================
4. REVIEW OF RELEVANT DSP TECHNIQUES
================================================

4.1 DIGITAL WAVEGUIDES

Digital waveguides model travelling waves using delay lines and
reflection relationships.

The one-dimensional continuous wave equation is:

    d^2y/dt^2 = c^2 * d^2y/dx^2

A travelling-wave solution can be expressed as:

    y(x,t) = y_plus(t - x/c) + y_minus(t + x/c)

The two components represent waves travelling in opposite
directions.

Digital waveguides transform this representation into discrete
delay structures.

SONIC CONTRIBUTION:

- String-like excitation.
- Natural reflection behaviour.
- Physical decay characteristics.
- Pluck-position modelling.
- Dispersion and damping.

ADVANTAGES:

A basic waveguide can be efficient and has a strong physical
interpretation.

LIMITATIONS:

A physically plausible model is not automatically a distinctive
electronic bass instrument.

Waveguides require appropriate excitation, boundary conditions,
loss filters, dispersion and pickup modelling.

EXECUTION CONSIDERATIONS:

Delay-line processing has sequential state dependencies.

Straightforward SIMD across samples is difficult.

SIMD across independent voices is more practical.

RECOMMENDATION:

Develop an isolated waveguide prototype for comparison.

Do not make a complete waveguide implementation a requirement
for the first SCME engine.

REFERENCE:

Julius O. Smith III, Physical Audio Signal Processing.

https://www.dsprelated.com/freebooks/pasp/

Electric bass waveguide research:

https://dihana.cps.unizar.es/proceedings/ICASSP/2012/pdfs/0000353.pdf


4.2 MODAL SYNTHESIS

A modal system represents sound as a collection of resonant modes.

A simplified damped modal model is:

    x(t) = SUM[k=1..N]
           A_k * exp(-sigma_k*t)
           * sin(2*pi*f_k*t + theta_k)

Where:

A_k       = initial modal amplitude.
sigma_k   = damping coefficient.
f_k       = modal frequency.
theta_k   = initial phase.

SONIC CONTRIBUTION:

- Individual partial decay.
- Inharmonic relationships.
- Controlled attack.
- Frequency-dependent damping.
- Direct spectral-state control.

COMPUTATIONAL COST:

For V voices, N modes and sample rate fs, the basic update
work scales approximately as:

    O(V * N * fs)

This is an operation-count model, not a CPU-cycle benchmark.

LIMITATIONS:

A modal bank can sound artificial if excitation, damping and
phase relationships are poorly designed.

The model does not automatically produce realistic nonlinear
string behaviour.

RECOMMENDATION:

Use modal synthesis as the main sound-generation foundation.


4.3 PLUCK-POSITION-DEPENDENT EXCITATION

An idealised triangular pluck produces modal amplitudes
proportional to:

    E_k = sin(pi*k*p) / (k^2*p*(1-p))

Where:

k = mode index.
p = normalised pluck position.

Certain modes are suppressed when the pluck position aligns
with their nodes.

This is a useful idealised string model.

It is not a complete model of how a real bass string is excited.

PROPOSED X USE:

Use pluck position to determine the initial energy distribution
of the modal bank.

Do not implement it merely as a cosmetic filter parameter.


4.4 PICKUP-POSITION MODELLING

An idealised observation-position weighting can be represented by:

    P_k(q) = sin(pi*k*q)

Where q is the normalised pickup position.

Combining idealised pluck and pickup relationships:

    A_k = E_k * P_k(q)

This produces mode-dependent reinforcement and cancellation.

LIMITATION:

Real magnetic pickups have finite spatial width, magnetic-field
geometry and frequency-dependent response.

The equation is an idealised starting point, not a complete
electromagnetic pickup model.

PROPOSED X USE:

Implement a controllable pickup-position model and compare it
against the excitation-only version through listening tests.


4.5 NONLINEAR WAVESHAPING

A nonlinear transfer function transforms an input:

    y[n] = f(x[n])

For example:

    f(x) = tanh(g*x)

Where g controls drive.

Nonlinear processing generates additional harmonics and
intermodulation products.

For X, the important choice is to apply a shared nonlinearity
after modal summation.

    x_sum[n] = SUM[k] x_k[n]

    y[n] = f(x_sum[n])

This is not mathematically equivalent to independently applying
the same nonlinearity to every mode.

A common nonlinear stage allows the combined waveform to
influence the generated spectral content.

LIMITATIONS:

Nonlinear processing can generate frequencies above Nyquist.
Those frequencies can fold back into the audible band as aliasing.

RECOMMENDATION:

Use a bounded nonlinear stage with a measured antialiasing strategy.


4.6 ANTIDERIVATIVE ANTIALIASING

Antiderivative antialiasing, or ADAA, can reduce aliasing produced
by memoryless nonlinearities.

For a nonlinear function f(x), define an antiderivative:

    F(x) = integral of f(x) dx

First-order ADAA uses:

    y[n] = (F(x[n]) - F(x[n-1])) /
           (x[n] - x[n-1])

This corresponds to averaging the nonlinearity over a
linearly interpolated input interval.

For:

    f(x) = tanh(g*x)

An antiderivative is:

    F(x) = log(cosh(g*x)) / g

A stable implementation must avoid direct evaluation of
cosh for extremely large values.

Use:

    log(cosh(u)) =
        abs(u) + log(1 + exp(-2*abs(u))) - log(2)

For a small input difference, the quotient can suffer
cancellation error.

Let:

    d = x[n] - x[n-1]
    m = (x[n] + x[n-1])/2

A first approximation is:

    y[n] approximately equals f(m)

A more accurate second-order local expansion is:

    y[n] approximately equals
        f(m) + f''(m)*d^2/24

Use a validated threshold and compare the approximation
against a high-precision reference.

LIMITATIONS:

ADAA is not a universal replacement for oversampling.

Its effectiveness depends on the transfer function, input signal
and implementation.

RECOMMENDATION:

Implement first-order ADAA first.

Test second-order ADAA and oversampling separately.

PRIMARY REFERENCE:

Bilbao et al., Antiderivative Antialiasing for Memoryless
Nonlinearities, IEEE Signal Processing Letters, 2017.

https://doi.org/10.1109/LSP.2017.2675541


4.7 HIGHER-ORDER ADAA

Higher-order ADAA methods use additional antiderivatives.

They can improve aliasing behaviour in certain configurations,
but introduce further numerical and implementation complexity.

Do not implement higher-order ADAA before first-order ADAA has
been validated.

Investigate higher-order methods only when measurements show
that the baseline approach is insufficient.

REFERENCE:

https://dafx2020.mdw.ac.at/proceedings/papers/DAFx2020_paper_35.pdf


4.8 CHEBYSHEV WAVESHAPING

Chebyshev polynomials offer a useful mathematical relationship
between sinusoidal input and harmonic generation.

The first polynomials are:

    T0(x) = 1
    T1(x) = x
    T2(x) = 2*x^2 - 1
    T3(x) = 4*x^3 - 3*x

Their recurrence is:

    T(k+1)(x) = 2*x*T_k(x) - T(k-1)(x)

For an ideal sinusoid:

    T_k(cos(omega*t)) = cos(k*omega*t)

A combined transfer function can be written:

    F(x) = SUM[k=0..N] c_k*T_k(x)

The coefficients determine the generated harmonic content.

PROPOSED X USE:

Test Chebyshev-based harmonic generation as an alternative
to conventional waveshaping.

Do not make it mandatory until controlled listening tests
show a meaningful improvement.

LIMITATION:

Higher polynomial orders generate increasingly high frequencies
and require antialiasing.


4.9 TPT AND ZERO-DELAY FEEDBACK FILTERS

Topology-preserving transforms approximate continuous-time
integrator relationships in discrete time.

The trapezoidal integrator relationship is:

    y[n] - y[n-1] =
        (T/2) * (x[n] + x[n-1])

Where T is the sample period.

TPT structures are useful for stable, continuously modulated
filters.

More complicated zero-delay feedback structures can require
solving simultaneous or nonlinear equations.

PROPOSED X USE:

Use a TPT state-variable filter for the output resonant stage.

Do not implement nonlinear zero-delay feedback unless an
experiment identifies a meaningful sonic requirement.

REFERENCE:

Vadim Zavalishin, The Art of VA Filter Design.

https://www.native-instruments.com/fileadmin/ni_media/downloads/pdf/VAFilterDesign_2.1.0.pdf


4.10 OVERSAMPLING

Oversampling increases the internal sample rate around a
nonlinear operation.

Conceptually:

    input
      |
      v
    interpolation
      |
      v
    nonlinear processing
      |
      v
    low-pass reconstruction
      |
      v
    decimation
      |
      v
    output

For oversampling factor L:

    internal_sample_rate = L * host_sample_rate

Advantages:

- Greater frequency space before Nyquist.
- Reduced aliasing from nonlinear processing.
- Compatibility with a wider range of nonlinear models.

Limitations:

- Higher CPU cost.
- Filter latency and phase characteristics.
- More memory and processing state.
- Potentially unnecessary cost for linear systems.

RECOMMENDATION:

Implement 1x, 2x and 4x configurations.

Consider 8x only if a measurable benefit justifies its cost.

Use selective oversampling around nonlinear subsystems rather
than oversampling the complete engine automatically.

JUCE REFERENCE:

https://docs.juce.com/master/classjuce_1_1dsp_1_1Oversampling.html


================================================
5. CRITICAL EVALUATION OF CANDIDATE ARCHITECTURES
================================================

TECHNIQUE                  SONIC POTENTIAL     DECISION

Modal synthesis            Very high           Core architecture
Digital waveguides         Very high           Prototype alternative
Pluck-position modelling   High                Core excitation
Pickup-position modelling  High                Core excitation
Chebyshev waveshaping      High                Experimental
First-order ADAA           High                Implement
Higher-order ADAA           Potentially high    Later research
TPT filtering              High                Implement
Nonlinear zero-delay loop  Specialized         Future research
Full physical string PDE   High potential      Too expensive initially
Neural synthesis           Uncertain            Exclude initially

CONCLUSION:

A state-dependent modal system provides the strongest initial
balance between sonic control, computational cost, maintainability
and testability.


================================================
6. PROPOSED ARCHITECTURE: SCME
================================================

6.1 ARCHITECTURE PRINCIPLE

Every note is represented by a set of resonant modes.

Each mode owns:

- Frequency.
- Phase.
- Damping.
- Complex oscillator state.
- Excitation amplitude.
- Current spectral weighting.

A shared note-state controller influences the relative amplitudes
of those modes.

The state controller causes the attack, body and release to have
different spectral behaviour.

6.2 SIGNAL FLOW

MIDI INPUT
    |
    v
VOICE ALLOCATION
    |
    v
NOTE STATE INITIALISATION
    |
    +------------------------------+
    |                              |
    v                              v
MODAL EXCITATION             HARMONIC STATE
    |                              |
    v                              v
MODE FREQUENCIES             TRANSIENT EVOLUTION
    |                              |
    v                              v
DAMPED MODES <-------------- MODAL WEIGHTS
    |
    v
MODE SUMMATION
    |
    v
SHARED NONLINEARITY
    |
    v
ADAA / OPTIONAL OVERSAMPLING
    |
    v
TPT OUTPUT FILTER
    |
    v
AMPLITUDE ENVELOPE
    |
    v
OUTPUT MANAGEMENT
    |
    v
AUDIO OUTPUT


6.3 MODAL FREQUENCY MODEL

For each mode:

    f_k = k*f0*sqrt((1 + B*k^2)/(1+B))

Angular frequency per sample:

    omega_k = 2*pi*f_k/fs

Modes that exceed the validated frequency limit must be
omitted or smoothly attenuated.

An initial engineering margin may use:

    f_k < 0.45*fs

This is a conservative design margin, not a universal
mathematical requirement.

Mode limits must also consider the nonlinear processing stage.


6.4 MODAL DAMPING

For a desired T60:

    r_k = 10^(-3/(fs*T60_k))

The complex-state recurrence is:

    real_next =
        r_k*(cos_omega*real - sin_omega*imag)

    imag_next =
        r_k*(sin_omega*real + cos_omega*imag)

The audible contribution is:

    mode_output = real_next

Precompute coefficients whenever frequency or decay settings
change.

Do not calculate sine or cosine for every mode on every sample
unless a measured requirement justifies it.


6.5 MODAL EXCITATION

For normalised pluck position p:

    E_k = sin(pi*k*p) /
          (k^2*p*(1-p))

For normalised pickup position q:

    P_k = sin(pi*k*q)

Initial amplitude:

    A_k = E_k*P_k*velocity_gain

This idealised model should be guarded against positions close
to zero or one.

Provide mathematically safe parameter limits.

Initial modal complex state can be represented as:

    real_k = A_k*cos(phi_k)
    imag_k = A_k*sin(phi_k)

The phase relationship must be consistent and tested.

Do not use arbitrary random phase as the default.


6.6 HARMONIC-STATE CONTROLLER

Define a transient state:

    h[n+1] = a_h*h[n]

Where:

    a_h = exp(-1/(fs*tau_h))

At note-on:

    h[0] = 1

As the note develops, h approaches zero.

Define a changing spectral tilt:

    beta[n] =
        beta_body +
        h[n]*(beta_attack - beta_body)

Where:

beta_attack = attack spectral tilt.
beta_body   = sustained spectral tilt.

A simple harmonic weighting relationship is:

    G_k[n] = exp(beta[n]*log(k))

This relationship is a useful mathematical starting point.

For implementation, it must be converted to a properly
normalised and bounded gain model.

An alternative dB representation is:

    gain_db =
        base_level +
        tilt_db_per_octave*log2(k) +
        parity_db*parity(k)

Where parity(k) is either +1 or -1 according to the selected
odd/even convention.

Convert to linear gain:

    gain = 10^(gain_db/20)

IMPORTANT:

The exact parameter interpretation must be documented.

A gain-per-octave control is not the same as a gain-per-harmonic
control.

All spectral changes must be smoothed.

The harmonic-state controller is the proposed defining subsystem
of SCME.

Its benefit must be established through ablation tests.


6.7 VELOCITY RESPONSE

A basic amplitude mapping is:

    velocity_gain = velocity^gamma

Where gamma controls response curvature.

Velocity may also influence:

- Initial excitation.
- Attack brightness.
- Transient duration.
- Nonlinear drive.

Avoid mapping velocity to too many parameters.

The response should remain predictable.


6.8 RELEASE

Note-off should not immediately terminate modal output.

Use a release state and a smoothly changing amplitude multiplier.

For an additional release coefficient:

    release_multiplier =
        exp(-1/(fs*tau_release))

The release should be tested for:

- Abrupt note-off.
- Long notes.
- Short notes.
- Repeated retriggering.
- Sustain pedal.
- Voice stealing.

The modal damping and global release envelope should have
clearly separated responsibilities.


6.9 SHARED NONLINEAR INTERACTION

Sum the weighted modes:

    x_sum[n] = SUM[k] G_k[n]*real_k[n]

Apply a shared nonlinear transfer:

    v[n] = tanh(drive*x_sum[n])

Process v through the selected ADAA implementation.

The shared nonlinear stage is important because the combined
signal determines the nonlinear response.

A separate distortion stage on every oscillator is not
equivalent.

The stage must be bypassable for ablation testing.


================================================
7. PARAMETER SPECIFICATION
================================================

The following ranges are initial research ranges, not final
product specifications.

ACTIVE MODES:
8–32 initial test range.

FUNDAMENTAL:
25–1000 Hz test range.

INHARMONICITY:
0–0.0005 initial investigation range.

PLUCK POSITION:
0.05–0.50.

PICKUP POSITION:
0.02–0.35.

BASE T60:
0.08–8 seconds.

MINIMUM T60:
0.04–4 seconds.

ATTACK TILT:
-12 to +18 dB per octave.

BODY TILT:
-18 to +12 dB per octave.

ODD/EVEN BALANCE:
-12 to +12 dB.

TRANSIENT TIME:
2–250 ms.

NONLINEAR DRIVE:
0–24 dB.

FILTER CUTOFF:
20 Hz to a validated upper limit.

FILTER RESONANCE:
A validated musical range, with stability limits.

All parameters need explicit units, ranges, defaults and
smoothing rules.


================================================
8. IMPLEMENTATION PSEUDOCODE
================================================

8.1 VOICE INITIALISATION

    function startNote(frequency, velocity, p, q):

        reset note lifecycle state

        calculate fundamental frequency

        calculate active mode count

        for each mode k:

            calculate modal frequency

            calculate modal damping

            calculate excitation weight

            calculate pickup weight

            calculate initial amplitude

            initialise modal phase

            initialise complex state

            calculate sine/cosine coefficients

        initialise transient state

        initialise envelopes

        mark voice active

This is pseudocode only.

Production implementation must validate all inputs and avoid
allocating memory inside the audio callback.

8.2 MODAL PROCESSING

    function renderVoiceSample():

        update smoothed harmonic state

        calculate current spectral tilt

        output = 0

        for each active mode:

            read previous real and imaginary state

            calculate next real state

            calculate next imaginary state

            update modal state

            calculate or retrieve modal gain

            output += modal real component * modal gain

        update transient state

        update envelope

        return output

Avoid evaluating logarithms and exponentials for every mode
and sample.

Precompute harmonic index terms.

Update coefficients only when necessary.

8.3 ADAA PROCESSING

    function processADAA(input):

        difference = input - previousInput

        if abs(difference) < epsilon:

            output = stable_small_difference_approximation

        else:

            output =
                (antiderivative(input)
                - antiderivative(previousInput))
                / difference

        previousInput = input

        return output

The antiderivative must exactly correspond to the selected
nonlinear function.


================================================
9. HARDWARE AND CPU EXECUTION ARCHITECTURE
================================================

9.1 FLOAT VERSUS DOUBLE

Use float32 for the primary audio state unless validation
demonstrates that a subsystem needs greater precision.

Use double precision where useful for:

- Coefficient generation.
- High-precision reference calculations.
- Sensitive frequency and time calculations.
- Long-duration numerical tests.

Test both precision paths.

Do not assume every DSP subsystem has identical precision
requirements.

9.2 SIMD ACROSS VOICES

Process the same mode or operation for several independent
voices in separate SIMD lanes.

ADVANTAGES:

- Independent recursive state.
- Similar instruction sequences.
- Good potential for polyphonic processing.

LIMITATIONS:

- Active voice counts may not fill lanes.
- Different voice states complicate organisation.
- Voice allocation and stealing may require masks.

9.3 SIMD ACROSS MODES

Process several modes of one voice in separate SIMD lanes.

ADVANTAGES:

- Modal states are independent before summation.
- SoA storage can be efficient.
- Useful with low polyphony and many modes.

LIMITATIONS:

- Requires output reduction.
- Different mode coefficients occupy different lanes.
- Recursive processing cannot be freely vectorised across time.

9.4 SIMD ACROSS SAMPLES

Suitable for:

- Gain.
- Waveshaping.
- Buffer operations.
- Some filtering operations.
- Independent channel processing.

Not directly suitable for the sequential state recurrence
of one individual modal oscillator.

9.5 SIMD IMPLEMENTATION ORDER

1. Implement scalar reference.
2. Validate output.
3. Implement SSE2.
4. Validate SSE2 against scalar.
5. Implement AVX2.
6. Validate AVX2 against scalar.
7. Benchmark all versions.
8. Retain only optimisations that provide measured benefits.

Do not make AVX2 mandatory.

A scalar fallback must always exist.

9.6 MEMORY LAYOUT

Array of Structures:

    struct Mode
    {
        float real;
        float imag;
        float radius;
        float cosine;
        float sine;
    };

Structure of Arrays:

    struct Modes
    {
        float real[MAX_MODES];
        float imag[MAX_MODES];
        float radius[MAX_MODES];
        float cosine[MAX_MODES];
        float sine[MAX_MODES];
    };

SoA may provide better SIMD access across modes.

AoS may be simpler when accessing one complete mode.

Benchmark both.

Do not introduce unnecessary abstraction before measuring.

9.7 CACHE

Recommended:

- Preallocate voices.
- Preallocate modal arrays.
- Keep active DSP state contiguous where practical.
- Avoid repeated allocation.
- Avoid unnecessary copying.
- Separate rarely changed configuration from frequently updated state.

Measure cache behaviour using real workloads.

9.8 FUSED MULTIPLY-ADD

FMA can combine multiplication and addition in one instruction.

However, numerical results can differ slightly from separately
rounded operations.

Test FMA and non-FMA builds.

Do not assume FMA exists on every target processor.

Intel optimisation reference:

https://www.intel.com/content/www/us/en/developer/articles/technical/intel64-and-ia-32-architectures-optimization.html

9.9 DENORMALS

Very small recursive values can produce denormal floating-point
numbers.

Use an appropriate denormal strategy.

JUCE ScopedNoDenormals is one available option.

Test the actual engine under long release and near-silence
conditions.

Do not use arbitrary thresholds without evaluating their
audible consequences.

9.10 SELECTIVE OVERSAMPLING

Do not oversample every part of the engine automatically.

The modal generator is primarily a linear oscillator bank.

Oversampling should be applied where nonlinear processing
generates additional frequencies.

Compare 1x, 2x and 4x modes.


================================================
10. REAL-TIME AUDIO ARCHITECTURE
================================================

10.1 AUDIO CALLBACK RULES

The callback must not:

- Allocate memory.
- Acquire blocking locks.
- Access disk.
- Access the network.
- Wait for GUI operations.
- Perform unnecessary logging.
- Execute unpredictable, unbounded work.

Processing must be predictable.

10.2 PARAMETER COMMUNICATION

Use the plugin framework's parameter system for host automation.

Do not allow the GUI to mutate arbitrary DSP structures
concurrently with audio processing.

Use parameter atomics or another suitable lock-free
communication mechanism for individual parameters.

For coherent multi-parameter updates, use a validated
preallocated transfer mechanism.

Smooth parameters in the audio thread.

10.3 VOICE MANAGEMENT

Define:

- Maximum polyphony.
- Voice allocation.
- Voice stealing.
- Note priority.
- Note retriggering.
- Sustain pedal behaviour.
- Monophonic operation.
- Legato operation.
- Pitch bend.
- Portamento.

The algorithms must have bounded execution.

10.4 SAMPLE RATE CHANGES

On preparation or sample-rate changes:

- Recalculate modal coefficients.
- Recalculate damping coefficients.
- Recalculate filter coefficients.
- Reinitialise oversampling state.
- Validate mode limits.
- Reset or transform state safely.

Do not assume a fixed 44.1 kHz environment.

10.5 BLOCK-SIZE CHANGES

Do not assume a constant block size.

Support the sizes supplied by the host.

Handle zero-sized buffers where applicable.

Do not allocate based on an exact block size inside
the active callback.


================================================
11. C++ / JUCE SOFTWARE ARCHITECTURE
================================================

The repository must be inspected before implementation.

The following structure is a proposal, not an instruction
to overwrite a working project.

    X/
    |
    +-- Source/
    |   |
    |   +-- Plugin/
    |   |   +-- PluginProcessor.h
    |   |   +-- PluginProcessor.cpp
    |   |   +-- PluginEditor.h
    |   |   +-- PluginEditor.cpp
    |   |
    |   +-- Engine/
    |   |   +-- XEngine.h
    |   |   +-- XEngine.cpp
    |   |   +-- EngineConfig.h
    |   |
    |   +-- Voice/
    |   |   +-- Voice.h
    |   |   +-- Voice.cpp
    |   |   +-- VoiceAllocator.h
    |   |   +-- VoiceAllocator.cpp
    |   |
    |   +-- DSP/
    |   |   +-- ModalBank.h
    |   |   +-- ModalBank.cpp
    |   |   +-- HarmonicState.h
    |   |   +-- HarmonicState.cpp
    |   |   +-- ModalExcitation.h
    |   |   +-- ModalExcitation.cpp
    |   |   +-- ADAAWaveshaper.h
    |   |   +-- ADAAWaveshaper.cpp
    |   |   +-- TPTFilter.h
    |   |   +-- TPTFilter.cpp
    |   |   +-- DCBlocker.h
    |   |   +-- DCBlocker.cpp
    |   |
    |   +-- Parameters/
    |   |   +-- Parameters.h
    |   |   +-- ParameterSmoothing.h
    |   |
    |   +-- SIMD/
    |   |   +-- SimdBackend.h
    |   |   +-- SimdScalar.h
    |   |   +-- SimdSSE2.h
    |   |   +-- SimdAVX2.h
    |   |
    |   +-- Presets/
    |   |
    |   +-- UI/
    |
    +-- Tests/
    |   +-- ModalTests.cpp
    |   +-- ExcitationTests.cpp
    |   +-- HarmonicStateTests.cpp
    |   +-- ADAATests.cpp
    |   +-- FilterTests.cpp
    |   +-- NumericalTests.cpp
    |   +-- PerformanceTests.cpp
    |
    +-- Documentation/
    |   +-- DSP_ARCHITECTURE.md
    |   +-- CHANGELOG.md
    |   +-- VALIDATION.md
    |
    +-- CMakeLists.txt


11.1 MODULE RESPONSIBILITIES

XEngine:
Coordinates DSP systems and voice summation.

Voice:
Owns one note's modal state, pitch, envelopes and harmonic state.

ModalBank:
Owns modal frequencies, damping, complex recurrence and summation.

ModalExcitation:
Creates initial modal amplitudes and phase relationships.

HarmonicState:
Controls transient evolution, spectral tilt and modal weights.

ADAAWaveshaper:
Implements nonlinear processing and antiderivative evaluation.

TPTFilter:
Implements stable state-variable filtering.

VoiceAllocator:
Handles MIDI notes and voice lifecycle.

Parameters:
Defines host-automatable parameters, ranges and smoothing.

SIMD:
Provides scalar and hardware-specific implementations.

Tests:
Validates DSP systems independently.


================================================
12. PERFORMANCE ANALYSIS
================================================

12.1 COMPUTATIONAL WORKLOAD

For:

V = voices
N = modes per voice
fs = sample rate

Approximate modal updates per second:

    C = V*N*fs

Example:

32 voices * 24 modes * 48000 samples/second
= 36,864,000 modal updates per second.

This is an update count.

It is NOT a measured CPU-cycle count or benchmark result.

12.2 BENCHMARK MATRIX

Sample rate:
44.1 / 48 / 88.2 / 96 / 192 kHz.

Block size:
16 / 32 / 64 / 128 / 256 / 512 samples.

Voices:
1 / 4 / 8 / 16 / 32 / 64.

Modes:
8 / 16 / 24 / 32.

Nonlinearity:
Off / ADAA / 2x / 4x oversampling.

Backend:
Scalar / SSE2 / AVX2.

Precision:
Float / selected double reference tests.

Measure:

- Average callback time.
- Maximum callback time.
- 95th percentile.
- 99th percentile.
- CPU usage.
- Missed processing deadlines.
- Memory usage.
- SIMD versus scalar differences.

12.3 DEADLINE CALCULATION

The time budget of an audio block is:

    Tblock = blockSize / sampleRate

At 48 kHz and 64 samples:

    Tblock = 64/48000
           = approximately 1.333 ms

Processing must complete before the next deadline.

The synthesizer must retain meaningful headroom for the host
and other plugins.

12.4 PROFILING

Use release builds for performance comparisons.

Keep compiler settings consistent.

Record:

- CPU model.
- Operating system.
- Compiler.
- Build configuration.
- SIMD backend.
- Sample rate.
- Block size.
- Polyphony.
- Modal count.
- Oversampling factor.

Repeat measurements.

Do not report invented or unrepeatable benchmark results.


================================================
13. SOUND QUALITY AND VALIDATION
================================================

13.1 MODAL TESTS

Test:

- Frequency accuracy.
- Pitch drift.
- Damping accuracy.
- Phase continuity.
- Modal stability.
- Upper-mode limits.
- Parameter changes.

13.2 HARMONIC-STATE TESTS

Test:

- Attack-to-body transition.
- Spectral trajectory.
- Gain continuity.
- Velocity sensitivity.
- Parameter smoothing.
- Repeated note triggering.

13.3 ADAA TESTS

Test:

- Transfer-function accuracy.
- Numerical stability.
- Very small input differences.
- Extreme input values.
- Aliasing compared with oversampled references.

13.4 FILTER TESTS

Test:

- Frequency response.
- Resonance.
- Stability.
- Cutoff modulation.
- Parameter transitions.
- NaN and infinity resistance.

13.5 SPECTRAL TESTS

Measure:

- Fundamental amplitude.
- Partial amplitudes.
- Spectral centroid.
- Harmonic distortion.
- Aliasing.
- Frequency-dependent decay.
- DC offset.
- Peak level.
- RMS level.

Use documented FFT sizes, window functions and analysis
procedures.

13.6 MUSICAL TESTS

Test:

- Low bass notes.
- Midrange notes.
- High bass notes.
- Short plucks.
- Long sustains.
- Long releases.
- Velocity variation.
- Repeated retriggering.
- Pitch bends.
- Portamento.
- Monophonic performance.
- Polyphonic performance.
- Sustain pedal.
- Fast note sequences.

13.7 ABLATION TESTS

Create the following versions:

A. Modal synthesis only.
B. Modal synthesis plus pluck excitation.
C. Modal synthesis plus dynamic harmonic state.
D. Modal synthesis plus nonlinear interaction.
E. Complete SCME engine.
F. Complete SCME without inharmonicity.
G. Complete SCME without dynamic spectral tilt.

Perform level-matched comparisons.

The purpose is to find which components contribute meaningful
audible improvements.

13.8 LISTENING PROCEDURE

Use:

- Identical MIDI sequences.
- Identical velocity.
- Identical output loudness.
- Identical sample rate.
- Identical host processing.
- Randomised A/B presentation.
- Multiple listeners where possible.

Do not mistake loudness for quality.

The instrument should remain musically useful across different
registers and playing styles.


================================================
14. VST3 HOST COMPATIBILITY
================================================

Test in:

- FL Studio.
- Cubase.
- Reaper.

Test:

- Plugin loading.
- Plugin unloading.
- Repeated instantiation.
- Host shutdown.
- Project reopening.
- Preset loading.
- State restoration.
- Parameter automation.
- MIDI note-on and note-off.
- Repeated notes.
- Pitch bend.
- Sustain pedal.
- Sample-rate changes.
- Buffer-size changes.
- Mono and stereo routing.
- Offline rendering.
- Transport start and stop.

The plugin must not rely on undocumented host-specific behaviour.

JUCE AudioProcessor documentation:

https://docs.juce.com/master/classjuce_1_1AudioProcessor.html


================================================
15. UI DIRECTION
================================================

The DSP engine takes priority.

The proposed UI includes:

- Preset list on the left.
- Bass-oriented visualisation.
- Clearly grouped synthesis controls.
- Accessible modulation parameters.
- Professional typography.
- Consistent spacing.
- Readable parameter values.

The visualisation should represent actual engine states.

Possible visual information:

- Active modal frequencies.
- Harmonic energy.
- Transient evolution.
- Spectral tilt.
- Output amplitude.

Do not create visualisations that imply calculations that
the engine does not actually perform.

Before major UI development:

1. Create alternative mockups.
2. Present the alternatives.
3. Explain the advantages and compromises.
4. Wait for the user's selection.

Blender may be used to create static or exported visual assets.

Blender must not become a runtime dependency.


================================================
16. KNOWN LIMITATIONS AND RISKS
================================================

16.1 MODEL AUTHENTICITY

SCME is physically inspired, not a complete physical simulation
of an electric bass.

It does not automatically reproduce:

- Fret noise.
- String collisions.
- Magnetic pickup electromagnetic behaviour.
- Amplifier circuits.
- Cabinet response.
- Every aspect of player interaction.

These systems can be investigated separately.

16.2 SPECTRAL WEIGHTING

Aggressive harmonic weighting can create artificial changes
in amplitude and timbre.

The controller must be bounded and smoothed.

16.3 MODAL COST

Large modal banks can become expensive at high polyphony.

The number of active modes should be frequency dependent.

16.4 NONLINEAR ALIASING

ADAA reduces aliasing but does not guarantee alias-free
processing in every configuration.

The complete system requires measured validation.

16.5 PERCEPTUAL NOVELTY

A mathematically sophisticated engine can still sound generic.

The architecture must be judged by its actual sound.


================================================
17. IMPLEMENTATION PRIORITIES
================================================

STAGE 1:
Create a stable scalar modal engine.

STAGE 2:
Implement pluck and pickup excitation.

STAGE 3:
Implement frequency-dependent modal decay.

STAGE 4:
Implement the harmonic-state controller.

STAGE 5:
Implement shared nonlinear interaction.

STAGE 6:
Implement ADAA and compare oversampling.

STAGE 7:
Implement TPT filtering and output management.

STAGE 8:
Implement SIMD backends.

STAGE 9:
Complete validation and benchmarking.

STAGE 10:
Develop the UI and preset system.

Every stage must compile and pass relevant tests before the
next stage introduces additional complexity.


================================================
18. ACCEPTANCE CRITERIA
================================================

The initial complete engine must demonstrate:

- Correct pitch.
- Stable modal behaviour.
- Predictable decay.
- Continuous phase.
- Smooth note transitions.
- Stable release.
- Controlled DC offset.
- No NaN or infinite audio output.
- Acceptable aliasing.
- Reproducible rendering.
- Reliable voice allocation.
- Reliable sample-rate changes.
- Reliable automation.
- No real-time allocations.
- Scalar/SIMD agreement within documented tolerances.
- Successful testing in FL Studio.
- Successful testing in Cubase.
- Successful testing in Reaper.

The engine must also demonstrate an audible benefit from
its dynamic harmonic-state system through controlled
A/B and ablation tests.


================================================
19. FUTURE RESEARCH
================================================

Only investigate these after the core engine is functional.

19.1 NONLINEAR STRING INTERACTION

Study amplitude-dependent frequency and damping.

19.2 STRING/FRET COLLISION

Investigate physically inspired collision systems.

19.3 WAVE DIGITAL STRUCTURES

Explore nonlinear circuit-inspired processing.

19.4 HIGHER-ORDER ADAA

Investigate higher-order antiderivatives and conditioning.

19.5 ADVANCED DISPERSION

Explore improved frequency-dependent phase and decay.

19.6 DYNAMIC MODAL COUPLING

Investigate whether controlled energy transfer between modes
produces musically useful behaviours.

This system must be mathematically stable and independently
testable.


================================================
20. SOURCE BIBLIOGRAPHY
================================================

PHYSICAL MODELLING AND WAVEGUIDES

1. Julius O. Smith III.
   Physical Audio Signal Processing.

   https://www.dsprelated.com/freebooks/pasp/

2. A Digital Waveguide Model of the Electric Bass Guitar
   Including Different Playing Techniques.

   ICASSP 2012.

   https://dihana.cps.unizar.es/proceedings/ICASSP/2012/pdfs/0000353.pdf

3. Player-Instrument Interaction Models for Digital Waveguide
   Synthesis of Guitar: Touch and Collisions.

   IEEE Transactions on Audio, Speech, and Language Processing.

   https://doi.org/10.1109/TASL.2009.2038822

OSCILLATORS AND ALIASING

4. Välimäki and Huovilainen.
   Antialiasing Oscillators in Subtractive Synthesis.

   IEEE Signal Processing Magazine, 2007.

   https://doi.org/10.1109/MSP.2007.338130

NONLINEAR PROCESSING

5. Bilbao et al.
   Antiderivative Antialiasing for Memoryless Nonlinearities.

   IEEE Signal Processing Letters, 2017.

   https://doi.org/10.1109/LSP.2017.2675541

6. Higher-order antiderivative antialiasing in nonlinear
   wave digital structures.

   DAFx 2020.

   https://dafx2020.mdw.ac.at/proceedings/papers/DAFx2020_paper_35.pdf

FILTER DESIGN

7. Vadim Zavalishin.
   The Art of VA Filter Design.

   https://www.native-instruments.com/fileadmin/ni_media/downloads/pdf/VAFilterDesign_2.1.0.pdf

HARDWARE

8. Intel.
   Intel 64 and IA-32 Architectures Optimization Reference Manual.

   https://www.intel.com/content/www/us/en/developer/articles/technical/intel64-and-ia-32-architectures-optimization.html

FRAMEWORK AND PLUGIN

9. JUCE AudioProcessor documentation.

   https://docs.juce.com/master/classjuce_1_1AudioProcessor.html

10. JUCE Oversampling documentation.

    https://docs.juce.com/master/classjuce_1_1dsp_1_1Oversampling.html

11. Steinberg VST3 developer portal.

    https://steinbergmedia.github.io/vst3_dev_portal/

12. Faust documentation.

    https://faustdoc.grame.fr/


================================================
END OF DOCUMENT
================================================