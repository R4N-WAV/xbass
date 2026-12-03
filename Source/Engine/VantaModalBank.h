// VANTA - layered modal state and the per-sample modal kernel.
//
// A voice owns kLayers independent excitation layers. Every layer is a full set of damped complex modes
//     z_jk[n+1] = z_jk[n] + a_jk z_jk[n],   a_jk = r_jk e^{j w_k} - 1          (spec 3.2)
// All layers of a voice share the string's frequencies w_k (one string, one pitch); each layer has its own
// radius r_jk because a fresh strike carries extra, decaying "settle" loss that older layers no longer have
// (spec 6). The sensed output of a layer is y_j = sum_k Re(C_k z_jk) with the pickup weights C_k (spec 2.1).
//
// Layout (spec 13): structure-of-arrays, modes contiguous, padded to a multiple of kLanes. The kernel processes
// kLanes modes at a time with a fixed-size inner loop, so the compiler emits SSE/AVX code without fast-math
// (no floating-point reassociation is needed: each lane keeps its own partial sum and the lanes are reduced in a
// fixed order). The result is deterministic and identical across block sizes.
#pragma once
#include "VantaModel.h"

namespace xe::vanta
{
struct alignas (32) ModeArrays
{
    float re[kMaxModes] {}, im[kMaxModes] {}, ar[kMaxModes] {}, ai[kMaxModes] {};
};

// Production kernel: renders n (<= kControlBlock) samples of one layer into out (overwrites).
// m must be a multiple of kLanes. cr/ci are the sensing weights.
inline void modalKernel (ModeArrays& L, const float* cr, const float* ci, int m, float* out, int n) noexcept
{
    float lanes[kControlBlock][kLanes] {};
    for (int k0 = 0; k0 < m; k0 += kLanes)
    {
        float r[kLanes], i[kLanes], a[kLanes], b[kLanes], c[kLanes], d[kLanes];
        for (int l = 0; l < kLanes; ++l)
        {
            r[l] = L.re[k0 + l]; i[l] = L.im[k0 + l]; a[l] = L.ar[k0 + l]; b[l] = L.ai[k0 + l];
            c[l] = cr[k0 + l]; d[l] = ci[k0 + l];
        }
        for (int s = 0; s < n; ++s)
        {
            for (int l = 0; l < kLanes; ++l)
            {
                const float r1 = r[l] + (a[l] * r[l] - b[l] * i[l]);
                const float i1 = i[l] + (b[l] * r[l] + a[l] * i[l]);
                r[l] = r1; i[l] = i1;
                lanes[s][l] += c[l] * r1 - d[l] * i1;
            }
        }
        for (int l = 0; l < kLanes; ++l) { L.re[k0 + l] = r[l]; L.im[k0 + l] = i[l]; }
    }
    for (int s = 0; s < n; ++s)
    {
        float acc = 0.0f;
        for (int l = 0; l < kLanes; ++l) acc += lanes[s][l];
        out[s] = acc;
    }
}

// Squared magnitude of every mode of a layer, summed (double): used for silence detection.
inline double layerEnergy (const ModeArrays& L, int m) noexcept
{
    double e = 0.0;
    for (int k = 0; k < m; ++k) e += (double) L.re[k] * L.re[k] + (double) L.im[k] * L.im[k];
    return e;
}

// Zero modes whose squared magnitude is below floor: decaying upper modes never reach subnormal range while the
// fundamental keeps ringing (spec 15 / master prompt: avoid denormal CPU spikes).
inline void flushTinyModes (ModeArrays& L, int m, float floor) noexcept
{
    for (int k = 0; k < m; ++k)
        if (L.re[k] * L.re[k] + L.im[k] * L.im[k] < floor) { L.re[k] = 0.0f; L.im[k] = 0.0f; }
}
} // namespace xe::vanta
