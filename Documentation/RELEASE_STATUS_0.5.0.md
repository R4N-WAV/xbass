# X 0.5.0 — release status: **CANDIDATE** (not a release)

Branch `claude/new-session-mpxn6g` (fast-forwarded from `claude/new-session-mfp44g` @ 4aaaa74; audio baseline 219fa8b).
The shipping sound is identical to 0.4.0 (golden 100/100 bit-identical). Changes that reach users today: the RELEASE
knob follows the engine, the host tail is derived from the patch, version 0.5.0, About plate line.

## Evidence produced in this session (actual runs, cloud Linux container — not the reference machine)

| gate | status | record |
|---|---|---|
| baseline build + freeze (identity, flags, golden 0.3.1 49/49, 0.4.0 100/100) | done | `audio_tests/v0.5.0/baseline/` |
| companion E1 band table, ladder fixture, scalar ladder table | reproduced (≤ 0.001 dB) | `baseline/*.csv` |
| handoff historical 150–1000 Hz E1 shares | **discrepancy**: original fixture not in the repo, not reproduced | `baseline/history.csv` |
| ladder candidates A / B / C + oracle, sweeps, linear, alias, engine fixture | done; C 4 f0 / 8 f0 pass ≤ 1 dB | `ladder/` |
| drive candidates (H48, pre/post, share cap, envelope asymmetry, expanded lock) | done (measured, not promoted) | `drive/` |
| Phone Growl 808 phone share ≥ −20 dB at 0.10 and 0.35 s | **fails** (−18.74 / −27.07) | `drive/drive.csv` |
| preset macro audit (≤ 1 dB fundamental loss) | **58 / 100 fail**; 3 hit the ceiling | `presets/macro_audit.csv` |
| xtests / xsynth_tests / xlab_tests (Release) | 47/47, 32/32, 15/15 | — |
| ASan/UBSan (tools) | 47/47, 32/32, 15/15; golden 0.4.0 100/100 bit-identical under sanitizers | `audio_tests/v0.5.0/asan_ubsan.txt` |
| xuitest state (Linux, Release) | 30/30 | `xuitest_state.txt` |
| editor soak (Linux) | pass (40 cycles × 6 pages, 17 601 blocks) | `xuitest_soak.txt` |
| container callback cost | informational only | `cost_container.csv` |

## Pending gates (each blocks a release)

1. **Owner blind ratings, round 2** (page "X 0.5.0 Listening Round 2"): headphones, phone speaker, phone + earbuds;
   ≥ 70 % per route, no low-end loss, control = "no difference". Then reveal with `audio_tests/v0.5.0/listening/round2_KEY.json`.
2. **Preset inventory 1–5** (0.4.0 page, short sessions): every shipped preset ≥ 4, flags triaged; revoice / relevel /
   rerate; `xrender --level` + `tools/apply_levels.py`, then render the trimmed riff and verify peak ≤ −3.0 dBFS.
3. **Reference-machine benchmark**: warm-up, fixed 8-voice trace, 64 samples, High; p50/p95/p99/max, deadline misses;
   48 kHz p99 < 666.67 µs every source; STRING 96 kHz < 333.33 µs. Not run (no reference machine here).
4. **TSan editor soak, Windows CI (MSVC, static CRT), Steinberg validator, installer**: CI runs on push; results to be
   read from the run, not assumed.
5. **Owner DAW checks** (FL Studio and Reaper) — checklist below.
6. **Not implemented this session** (remain open, no claim made): true residual waveshaping with ADAA at 2x and its
   latency alignment; 808 protected body law, level-coupled bend, transient burst, glide curves and overlap policy;
   STRING alias work (second-order ADAA / 4x; still 59.6 dB at 44.1 kHz) and kernel profile; finger variation; velocity →
   filter, LFO, pressure/CC1; DIGITAL fixed-frequency formants; choke envelope; v3/v4 dirty-instance migration of new
   parameters (none added); Phone Growl late-window revoice. MPE omitted pending owner direction.

## Owner DAW checklist (FL Studio and Reaper, on the owner's machine)

Record for each host: host version, plugin file hash (SHA-256 of `X.vst3/Contents/x86_64-win/X.vst3`), audio device,
ASIO rate and block size.

1. Scan and load X; it starts on **Foundation**, power on, Tune 440 Hz, Octave −1.
2. Open a saved **0.3.x project** and a saved **0.4.0 project** (one with an 808 or resonant ANALOG patch): same preset
   name, same sound as before (bounce 4 bars in each version and compare by ear and by peak/RMS).
3. Change preset, save, close, reopen: preset, macros, Tune, Octave and power persist; presets never change Tune/Octave.
4. Faceplate RELEASE: on a VANTA preset it moves "Release"; on a MODAL (SCME) preset it moves "Modal Release". Automate it
   in both cases: exactly one automation lane, on the right parameter.
5. Automate a macro and a synth parameter (e.g. Cutoff) during playback: no zipper, automation reads back.
6. Sample-accurate MIDI: a 16th-note E1 pattern at 140 BPM, then **render offline** and **record realtime**
   (deterministic MIDI after a reset); align by the reported 16-sample latency only; null the two (report the residual).
7. Tail: one-shot 808 (Vintage Boom) and a long fretless note (Fretless Glide) at the end of the song or loop: the
   bounce must keep the whole release (no cut), and project loop playback must not cut a ringing note.
8. Power off: silence, MIDI ignored; power state saved with the project.

The owner signs off each host; until then 0.5.0 stays a candidate.
