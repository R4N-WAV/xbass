// X engine - SCME effective (macro-applied) values. Restored from X 0.2 (commit db0549b, Effective.h), SCME fields only.
#pragma once

namespace xe::scme
{
struct Effective
{
    float scAttackTilt = 6, scBodyTilt = -6, scT60Scale = 1, scDriveGain = 1, scPluck = 0.2f, scCutoffSemis = 0, scLevel = 1;
};
} // namespace xe::scme
