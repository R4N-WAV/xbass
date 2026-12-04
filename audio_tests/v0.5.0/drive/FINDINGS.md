# 0.5.0 synth drive candidates: measured results (stage 3)

`xlab --drive` → drive.csv. Fundamental change is signed and measured re the same patch with drive 0 dB (periodic-Hann
demodulator, 0.5–1.0 s); sub [20,120) and phone [150,1000) shares by periodic BH 8192 at 0.10 and 0.35 s (companion
section 1 fixture). Internal switches: `syInternal.driveHarm`, `drivePlace`, `shareCapDb`, `asymEnvMax/asymA50`,
`lockPolicy`. Defaults unchanged (golden 100/100 bit-identical). Oracles in `xlab_tests` (14/14).

| candidate | what the numbers show |
|---|---|
| projection to H48 (taper 0.40→0.45 fs) | fundamental exact (+0.0000 dB at 36 dB, E1/E2, filter off). Phone share changes ≤ +0.35 dB vs H16 at E1, 36 dB; **no change at factory drive** (Phone Growl 14 dB: −18.74 / −27.07 dB identical). As the companion predicted, more harmonics alone do not reach the phone-band target. |
| share cap (feasible-gain oracle, 808) | the −6 dB and −3 dB caps **never bind**: the driven 808 sub share stays ≥ −1.0 dB at 36 dB (E1 and E2). Crunch at 36 dB: −0.85 / −0.71 dB. The cap works (test: −0.4 dB target lifts −0.77 → −0.36 dB) but at the companion's −6 dB it is inert. The owner's "less bass" is not explained by sub share; it is the level-matched fundamental (≈ sub share) plus the ladder loss of stage 2. |
| pre vs post placement (Warm Saw, Ladder Growl, Acid Line; factory and 30 dB; Lock stored / on; E1 + E2) | post: fundamental change exactly 0.000 dB; pre: +0.01 to +0.40 dB (drive harmonics re-entering the resonant ladder). Phone share within ±1.1 dB of each other. Peak +0.3 to +0.8 dB higher post. Placement is now a clean single-variable listening pair (round 2, pair 3). |
| envelope-dependent asymmetry (bmax 1, A50 0.25) | zero depth nulls against asym 0 (bit-identical). H2/H1 at velocity 0.2: −54.9 dB (law) vs −22.7 (constant); velocity 1.0: −21.9 vs −21.4. The law removes even harmonics in the quiet tail and matches constant asymmetry at full level, as designed; the character label waits for listening. |
| expanded lock (k = 2, 3, raised cosine 90→150 Hz) | E1 saw through a 60 Hz ladder, Lock on: H2 change −0.000 dB (expanded) vs −8.8 dB (fundamental-only); H1 unchanged. DIGITAL excluded (its colour filter follows the table, so a split would not be exact). |
| split 130 Hz (0.3.1 reference) | E1 808 phone share −33 to −35 dB at every drive (the fundamental sits below the crossover: nothing to drive); E2 saw at 36 dB loses −1.09 dB of fundamental. |

**Gates.**
- Phone Growl 808, factory drive, phone share ≥ −20 dB at 0.10 **and** 0.35 s: **fails** for every candidate here
  (−18.74 / −27.07 dB). The late window needs a spectral change (H4–12 tilt at fixed sub fraction, or a revoice of
  the preset) — not done in this session; open.
- Crunch 808 at 36 dB, sub ≥ −6 dB: already passes (−0.80 / −0.70 dB) and keeps passing.

**Not implemented in this session (open):** true residual waveshaping (`N(x)` on the residual with ADAA at 2x, latency
alignment of dry/wet/bypass/switch paths, real f0 leakage and IM on 2f+3f), the 808 protected body law, and therefore
the projection-vs-residual listening pair. The post mode above is additive injection, not waveshaping of the filtered
signal (companion section 3, stated explicitly).
