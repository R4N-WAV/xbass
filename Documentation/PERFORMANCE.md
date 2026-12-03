# Performance

**No SCME benchmark has been run yet. Every entry of the benchmark matrix (IMPLEMENTATION_PLAN.md §5) is NOT TESTED.**

The harness (`xbench`) is part of Stage 7. When results are recorded here they will state CPU, OS, compiler, flags, sample rate, block size, voices, modes, nonlinearity mode and backend, and will report mean / max / p95 / p99 block time and deadline misses. Numbers from the cloud container will be labelled as such; they do not stand in for the user's machine.

## Cost model (operation count, not a measurement)

Per active mode per sample, the Stage 1 scalar kernel does 4 multiplies + 4 adds for the recurrence (P11 form; the plain form would be 4 + 2), plus 1 multiply-add for the output and 1 add for the gain ramp.
Example from R§12.1: 32 voices × 24 modes × 48 kHz = 36.9 M mode-updates/s ≈ 370 M floating-point operations/s before SIMD.

## Earlier VA-engine figures
See `docs/TEST_RESULTS.md` (render speed 72–320× real time for one mono voice, measured 2026-11-30 in this container).
