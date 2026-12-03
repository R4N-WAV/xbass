// X engine - effective (macro-applied) values shared by both voice types.
#pragma once

namespace xe
{
// Effective (macro-applied) values the voices read; computed once per parameter update.
struct Effective
{
    float subGain = 1, aGain = 0.5f, bGain = 0, transientGain = 0, driveGain = 1, driveComp = 1;
    float cutoffSemis = 0;           // cutoff as semitones relative to 440 Hz, smoothed per sample
    float resonance = 0.1f, texAmount = 0, lfoAmount = 0, pitchEnvSemis = 0, detuneCents = 0, width = 0;
    float ampDecayScale = 1, subHarm = 0;
    // SCME (macro-applied where a macro target exists)
    float scAttackTilt = 6, scBodyTilt = -6, scT60Scale = 1, scDriveGain = 1, scPluck = 0.2f, scCutoffSemis = 0, scLevel = 1;
    double ratioA = 1, ratioB = 1, detuneRatio = 1, subRatio = 0.5, texRatio = 2;
};
} // namespace xe
