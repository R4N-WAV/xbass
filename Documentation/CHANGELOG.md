# Changelog

Earlier history (VA engine, PROJECT X editor, installer) is in git log and `docs/`.

## 2026-12-02 — SCME Stage 0 and Stage 1
- **Stage 0:** added `REPOSITORY_AUDIT.md`, `GAP_ANALYSIS.md`, `IMPLEMENTATION_PLAN.md`. Copied the SCME research paper and master prompt into `Documentation/spec/` as the technical source of truth.
- **Stage 1:** added `xe::ModalBank` (`Source/Engine/ModalBank.{h,cpp}`): stiff-string frequency law, index-based T60 law with floor, damped complex recurrence, Nyquist fade/limit, additive excitation, per-mode weight ramps, silence flush. Not wired into the plugin; the shipped sound is unchanged.
- Recurrence evaluated as `z + a·z` (plan P11) after the plain float form failed two tests (measured cause in `VALIDATION.md`).
- Added `xscme_tests` (19 checks), registered with CTest and run by both CI jobs.
- Added `DSP_ARCHITECTURE.md`, `VALIDATION.md`, `PERFORMANCE.md` (benchmarks NOT TESTED), this changelog; README points here.
