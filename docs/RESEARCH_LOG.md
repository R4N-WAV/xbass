# Research Log

The dossier (`X_Bass_Synthesis_and_VST3_Engineering_Research.md`, 2026-11-30) is the baseline and has been read in full. This log records only **new verification or open questions**. Broad topics already covered there are not researched again.

| # | Question | Why it matters | Findings / status | Sources | Confidence | Next experiment |
|---|---|---|---|---|---|---|
| Q-01 | Which JUCE version, and what does it require and license? | Build reproducibility, legal | Latest tag **9.0.6**. C++17, CMake ≥ 3.22, VS2019+, Win10 1607+. AGPLv3 / JUCE 9 EULA | S-11, S-12 | High (read at tag) | Build a minimal instrument on Linux, then in Windows CI |
| Q-02 | Which VST3 SDK version, and can the validator run in CI? | Conformance testing | Latest tag **v3.8.1_build_84**, MIT. Validator included. Ubuntu 24.04/GCC 13.3 supported | S-08, S-09 | High | Build `validator` in this container |
| Q-03 | Can Blender run here? | The design gate requires Blender | Downloads blocked. `bpy` 5.3.0 from PyPI works headless with Cycles CPU (0.9 s smoke render) | — | High (measured) | Done; used for all three concepts |
| Q-04 | Band-limited wavetable vs polyBLEP for X's saw/pulse | Core tone and CPU | Open. Dossier §5 lists the trade-offs | dossier §5, S-17 | — | Phase 3: alias SNR + CPU at notes 24–84, 48 kHz |
| Q-05 | Sine vs triangle vs "round" sub per family | The sub is the product's identity | Open | dossier §6 | — | Phase 3 matched-loudness renders on 3 playback systems |
| Q-06 | Split (clean sub) vs full-band drive | Main routing decision (H1) | Open | dossier §13.2, §16 | — | Phase 3 A/B, 6 patches × 2 routings |
| Q-07 | Is ADAA-1 + 2× enough for default drive quality? | CPU/quality default | Open | S-19 | — | Alias SNR vs 8× reference render |
| Q-08 | How do you show a bass sound visually without lying? | Hero visual design | Three mappings proposed (mass/orbits, spectral terrain, membrane modes). Each mapping uses measured features only | `Source/Plugin/AnalysisTap.h` | Medium | Prototype the chosen one in software after the user picks |
| Q-09 | IH1 crash root cause | Avoid repeating it | **Unknown.** No dump available in this session | dossier §24 | — | Ask the user for the FL Studio crash log/dump |
| Q-10 | Does FL Studio's VST3 wrapper handle a latency change on a quality switch? | R-08 | Open | — | — | Manual test on the user's machine in Phase 7 |
