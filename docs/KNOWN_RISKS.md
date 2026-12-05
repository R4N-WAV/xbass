# Known Risks

Severity: **H** = could sink the release or crash hosts, **M** = noticeable quality or schedule hit, **L** = minor.

| ID | Area | Risk | Sev | Mitigation / next action |
|---|---|---|---|---|
| R-01 | Host/UI | Repeat of the IH1-style access violation in FL Studio (root cause never established; could be graphics context, editor lifetime, timer callbacks or threading) | H | Software-rendered editor by default (D-007). No raw `this` captures in timers or async callbacks (use `SafePointer`/weak refs). Editor open/close soak test. Ask the user for the IH1 crash log/dump if it still exists, because it's the best available evidence |
| R-02 | Environment | No Windows/MSVC/FL Studio in the coding container | H | GitHub Actions `windows-latest` build + validator. FL Studio tests run on the user's machine from a scripted checklist. Nothing gets marked "tested in FL Studio" without the user's result |
| R-03 | Licence | JUCE 9 is AGPLv3 or commercial | H | User decision needed before distribution (D-001) |
| R-04 | Sound | The engine is technically clean but musically average | H | Phase 3 listening pack *before* UI work. Matched-loudness A/B. Presets get treated as deliverables |
| R-05 | DSP | Aliasing from drive, PM texture and hard sync at upper bass and above | M | ADAA + 2×/4× oversampling. Alias SNR measured per mode. Bounded PM index at high notes |
| R-06 | DSP | Sub phase cancellation when layering sub + Osc A at octave unison | M | Sub phase reset at note-on. Osc A/B phase option. Mono-fold low-band loss test on every preset |
| R-07 | DSP | Clicks on preset change, voice steal, quality change | M | `presetEpoch` duck, ghost-voice fades, latency-change handling. Automated click detector |
| R-08 | Latency | Oversampling latency changes when Quality changes; some hosts handle `setLatencySamples` changes badly | M | Measure. If needed, use a fixed-latency design (always report the HQ latency, pad lower modes) |
| R-09 | UI | 3D look reduces legibility at 100 % scale | M | Neutral renders + annotated maps in the concept stage. 1×/2× assets. Contrast checks in the implementation phase |
| R-10 | UI | Host DPI scaling on Windows (FL Studio wrapper scaling vs plugin scaling) blurs bitmaps | M | Ship 1× and 2× layers. Test at 100/125/150/200 % |
| R-11 | Visual | The hero visual misrepresents the audio ("fake 3D") | L | Each visual property is tied to a named, measured feature (`Source/Plugin/AnalysisTap.h`). This is documented in the UI help |
| R-12 | Schedule | Blender work done headless and by script only (no interactive sculpting here) | L | Procedural or analytic forms. User can refine the `.blend` files locally |
| R-13 | Content | 48–64 presets that are actually distinct is a big sound-design job | M | Start with 16–24 excellent presets (dossier Stage 4) and grow only when each one passes the preset checklist |
| R-14 | Sound | 0.4.0 synth sources and 51 new presets designed without listening (only measurements) | H | Listening pack + blind pairs in `audio_tests/v0.4.0/listening/`; revise presets from the user's review |
| R-15 | DSP | ~~STRING drive aliases at high drive~~ | — | **Resolved 0.5.1** (D-042): 96.1 dB at 44.1 kHz (+24 dB); +36 dB still 76.1 dB |
| R-16 | DSP | A 4 ms choke of a low note leaves a subsonic DC-blocker settling ~27 dB below the note (no oscillation) | L | Measured and bounded; revisit if heard as a thump |
| R-17 | UI | Chassis key captions (STRING/EXCITE/PICKUP...) are artwork; for synth/SCME the pages show other content (titled natively) | M | New artwork needs the Blender pipeline (out of scope for 0.4.0) |
| R-18 | UI | ~~Faceplate RELEASE knob controls the VANTA release only~~ | — | **Resolved 0.5.0** (D-039): bound to vt_release / sc_release per engine |
| R-19 | Host | ~~Fixed 10 s tail~~ (one-shot strings measured up to 13.7 s) | — | **Resolved 0.5.0** (D-038): patch-derived bound, verified on 100 presets; host caching behaviour still unverified in a DAW (R-20) |
| R-20 | Host | No DAW test of 0.4.0 (85 parameters, state v4) | H | Validator passes on Windows CI; FL Studio + one more DAW on the user's machine |
| R-21 | Sound | 58 of 100 presets lose > 1 dB of E1 fundamental somewhere in their macro range; 3 ANALOG presets hit the ceiling at W1/B1 (`audio_tests/v0.5.0/presets/macro_audit.csv`) | M | Owner ratings decide revoicing; no change by conjecture |
| R-22 | Sound | ~~Phone Growl late window~~ | — | **Resolved 0.5.1**: tone time 1500 ms, −19.5 dB |
| R-23 | DSP | Ladder and synth-state decay reach subnormal magnitudes (~1e-322) in zero-input tails (legacy too) | L | ScopedNoDenormals in the plugin; engine flush to be added if a profile shows cost |
| R-24 | Process | 0.5.0 timings in this repository come from a cloud container, not the reference machine | H | Release requires the reference-machine p99 (gate) |
| R-25 | Process | 0.5.1 defaults chosen without a blind listening round (owner instruction, D-040) | M | Round 2 page still valid for the choices; revise defaults from ratings |
| R-26 | Sound | Saturate drive moves the fundamental (−0.25 dB at 18 dB, IM of the residual) | L | Harmonic remains default; measured, documented |
| R-27 | DSP | STRING model 1 high band: non-linear phase near 20 kHz (group delay 20.9 vs 16 samples at 18 kHz), +1.3 dB at 18 kHz vs 0.4.0 | L | Owner listening; legacy projects unaffected |
| R-28 | MIDI | Per-key note ownership counts note-ons; a stream with unbalanced note-offs (lost off, duplicated on) can leave a key count high until All Notes Off / transport stop | L | Counts clamp at 0; all-notes-off and reset clear them; FL check pending |
| R-29 | Sound | At velocity 127 with every macro at maximum, Stab Bass, Bright Keys Bass, Knock 808, Zip 808 and Pixel Drop 808 reach the output safety knee (soft ceiling, not a clip) | L | Measured in xfeature_tests; revoice if the owner hears it |
| R-30 | Sound | Motion (E10) moves synth sources only; STRING and SCME are not wobbled | L | By design (their pitch is physical); documented |
| R-31 | Sound | 32 new 808s and the E3 bodies voiced from measurements, not yet heard by the owner | M | Blind reel, nearest pairs and matched E3 files in `audio_tests/v0.5.2/`; revise from ratings |
| R-32 | UI | The 0.5.2 unit is re-rendered in Blender, but judged only on 1600 x 1000 screenshots here; the ADVANCED drawer is still drawn natively (flat) over the plate, and the tube glass is a fixed overlay (reflections do not follow the liquid) | L | Owner looks at it in FL at their scale; render the open drawer if the owner keeps it |
| R-33 | Sound | Zip 808 cannot start below pitch (the drop range is 0..36 st downward; changing it would break saved automation) | L | Append a parameter if the owner wants a true from-below start |
