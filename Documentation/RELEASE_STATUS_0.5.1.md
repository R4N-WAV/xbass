# X 0.5.1 — release status

Built from branch `claude/new-session-mpxn6g`. The owner asked for the complete 0.5.0 design, live (D-040). Everything
in it is implemented, tested against scalar oracles / limiting cases, and on in the factory library and new instances.
One engine: there is no older-engine mode, and projects saved before this build open on the startup preset (D-044).

## Done (actual runs; records in `audio_tests/v0.5.1/`)
Ladder Hold, Low Band lock, post drive, H48, Saturate drive (2x ADAA, aligned), dynamic asymmetry, 808 body law, level
bend, transient, glide curves, velocity / LFO / pressure / wheel modulation, DIGITAL formants, smooth choke, STRING 4x
antialiasing, finger variation, release noise, RELEASE knob per engine, patch-derived host tail, Phone Growl revoice,
re-levelled library, state v6 (no migration of older states), detail pages, About, docs. See `Documentation/VALIDATION.md`.

## Still requires the owner (cannot be done from this container)
1. Listening: the defaults were chosen without a blind round. The round-2 page remains valid for these choices.
2. FL Studio and Reaper checklist (`Documentation/RELEASE_STATUS_0.5.0.md`, unchanged), including reopening a 0.4.0 and a
   0.3.x project (they must sound exactly as before) and the new parameters' automation.
3. Reference-machine benchmark (container timings are informational).

## Measured limits that remain
- STRING at +36 dB drive: 76.1 dB alias at 44.1 kHz (≥ 85 met at +24 dB, the specified fixture).
- 54 presets still lose > 1 dB of E1 fundamental somewhere in their macro range (mostly deliberate WEIGHT darkening or
  808 decay length); needs the owner's ratings to revoice, not conjecture.
- Second-order ADAA was implemented and measured but not shipped (worse in my implementation).
- MPE omitted (owner direction pending).
