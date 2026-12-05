// 0.5.2 Release control law (E6). One definition shared by the host parameter, the editor and the tests.
//   T_ms(u) = 5 expm1(u ln(1 + 12000/5)),   u = ln(1 + T_ms/5) / ln(2401)
// Anchors: u 0 / .10 / .25 / .50 / .75 / .90 / 1 -> 0 / 5.89 / 30.0 / 240 / 1710 / 5507 / 12000 ms. Endpoints are exact.
// Meaning of T (synth sources): time from note-off to -60 dB relative to the envelope at note-off; the tail then ends
// with a 5 ms raised-cosine terminal fade, so a release of T lasts T (plus the 16-sample latency), never longer.
#pragma once
#include <algorithm>
#include <cmath>

namespace xe::releaselaw
{
constexpr double kMaxMs = 12000.0, kKnee = 5.0;
inline double logSpan() noexcept { return std::log1p (kMaxMs / kKnee); }   // ln 2401
inline double toMs (double u) noexcept
{
    if (! (u > 0.0)) return 0.0;
    if (u >= 1.0) return kMaxMs;
    return std::clamp (kKnee * std::expm1 (u * logSpan()), 0.0, kMaxMs);
}
inline double toNorm (double ms) noexcept
{
    if (! (ms > 0.0)) return 0.0;
    if (ms >= kMaxMs) return 1.0;
    return std::clamp (std::log1p (ms / kKnee) / logSpan(), 0.0, 1.0);
}
} // namespace xe::releaselaw
