# Phase 3 sound pack — listening notes

**Limit of these notes:** I (Claude Code) can't hear audio in this environment. Everything below comes from measurements and spectrograms (`spectrograms_48k.png`), not from listening. **The sound is not approved until you listen.** The master prompt ranks sound quality first, so your ears are the gate.

## Files (48 kHz, 24-bit, same 5.5 s phrase each)

The phrase is A1, a repeated A1, C2, a legato slide down to G1, then a long E1.

| File | Family | What to listen for |
|---|---|---|
| `renders/48000/01_bedrock.wav` | Pure sub | Clean, stable sine. No thump or click on starts/stops |
| `02_low_signal.wav` | Enhanced sub | Same weight, but audible on laptop speakers / phone (2nd + 3rd harmonics) |
| `03_drop_point.wav` | 808 | Pitch-drop attack, long one-shot tail, re-strikes on repeats, slide on the overlapping note |
| `04_warm_circuit.wav` | Analog | Round saw/pulse with envelope filter "bow" |
| `05_dark_rotor.wav` | Reese | Slow beating, wide top, **mono low end** (try summing to mono) |
| `06_pick_attack.wav` | Pluck | Short percussive articulation, clear note separation |
| `07_split_jaw.wav` | Aggressive | Folded, driven top while the sub stays solid |
| `08_alloy.wav` | FM / metallic | Bright metallic attack settling into body |
| `renders/ab_route_split.wav` vs `ab_route_fullband.wav` | A/B | Open question Q-06: does sub-protected drive keep more weight than full-band drive? |
| `renders/ab_alias_eco_.wav` / `ab_alias_stan.wav` / `ab_alias_high.wav` | A/B | Same tone, three quality modes: listen for harsh inharmonic fizz in Eco |

## Measured observations
- All 8 presets are level-matched to within ~2 dB short-term loudness, with peaks at or below −3 dBFS. This is not a perceptual loudness measure (no K-weighting); bass-heavy patches may still sound quieter than bright ones at the same RMS.
- No measurable DC on any preset. The low band (< 120 Hz) is mono on all presets; the widest, Dark Rotor, measures side/mid −32 dB.
- The spectrograms show a short broadband burst at note starts and ends on the clean subs. That is the 3–4 ms amp attack and release, about 60 dB down. Listen specifically for a "tick" on Bedrock. If you hear one, I'll lengthen the minimum attack or use a raised-cosine attack shape.

## Please tell me
1. Which of the eight families sound **good**, which sound **generic**, and which sound **bad**.
2. On the routing A/B, which keeps more weight: split or full-band?
3. Anything that clicks, buzzes or feels unstable, with the file and timestamp.
