# 0.5.0 ladder candidates: measured results (stage 2)

Built with `build/` (GCC 13.3.0, -O3 -DNDEBUG -ffp-contract=off; identity in ../baseline/identity.txt). This is a
cloud container, not the reference machine. Candidates are recalled through `Patch::syInternal.ladderComp` and
`ladderAuxRatio`; the shipping default is unchanged (0.4.0 golden pack 100/100 bit-identical).

| file | command |
|---|---|
| ../baseline/ladder_scalar.csv | `xlab --ladder-scalar`, companion section 2 scalar experiment |
| sweep.csv | `xlab --ladder-sweep`, scalar saw at -36/-18/-6/0 dBFS peak, r 0..1 step 0.05 |
| linear.csv | `xlab --ladder-linear`, DC gain, resonance peak, ring-down, zero-input boundedness |
| engine_e1.csv | `xlab --ladder-engine`, stock voice E1 fixture (saw shape 0.5, 400 Hz, key 0, Lock off) |
| alias.csv | `xlab --ladder-alias`, the `xrender --alias` ladder fixture (A4, 3 kHz, reso 70 %, +24 dB) |

Scalar experiment reproduces the companion's table within 0.001 dB (−3.067 vs −3.066, −4.941 vs −4.940, +0.562 vs
+0.563, −8.980 vs −8.979, −6.619 vs −6.618; the residual difference is the last rounding digit).

Gate: stock-voice E1 fundamental change ≤ 1 dB over r = 0..1 (21 steps), alias ≥ 90 dB at 44.1 kHz.

| candidate | worst E1 change (engine) | A4 alias 44.1 kHz | resonance peak re DC, r = 1 | verdict |
|---|---|---|---|---|
| legacy sqrt makeup | −6.29 dB | 92.8 dB | +36.8 dB (DC −6.9 dB) | baseline (fails, known) |
| A input makeup | **+4.23 dB** (rises; ceiling duty 5 % at r = 1) | **54.7 dB** (ceiling clips, peak 0 dBFS) | +36.8 dB (DC 0 dB) | fails at stock level; passes the scalar sweep at −36/−18/−6 dBFS (≤ +0.85 dB) and fails from 0 dBFS peak (+1.26 / +1.79 dB at r 0.6 / 1) |
| B HP loop 0.5/0.75/1.0 f0 | −12.6 / −11.8 / −11.0 dB | 93.1–93.6 dB | +13.2 / +10.6 / +8.6 dB | fails (the loop still subtracts f0) |
| C parallel 2 f0 | −1.82 dB | 94.7 dB | +23.0 dB | fails (just) |
| **C parallel 4 f0** | **−0.27 dB** | 94.1 dB | +23.1 dB | **passes** |
| **C parallel 8 f0** | **+0.34 dB** (worst abs) | 93.5 dB | +23.2 dB | **passes** |

A's linear algebra is exact (unity DC at every K) but it raises the nonlinear operating level by (1+K)/sqrt(1+K): the
companion's caution ("a fixed m cannot restore gain at every amplitude") is confirmed at the stock voice level.
C keeps the loop (and therefore ring-down, peak frequency and zero-input decay) identical to legacy; it lowers the
absolute resonance peak relative to the legacy sqrt makeup (≈ −7 dB at r = 1) because the bass is no longer pulled
down. Whether the filter "still speaks" is a listening question: it is the first pair of round 2.

Advanced to blind comparison: **C parallel 8 f0** (smallest worst-case change that keeps the most upper resonance
energy; phone share −8.96 dB vs −10.53 for 4 f0 at r = 1). C 4 f0 stays recallable.
Zero-input decay reaches subnormal magnitudes (~1e-322) for every path, legacy included: a pre-existing denormal
risk in the ladder state, noted, unchanged.
