// Width, DC blocking, clip protection and real output metering.
#pragma once
#include "../../Utilities/Math.h"
#include <atomic>
namespace morphos {
class Master {
public:
    std::atomic<float> peakL { 0 }, peakR { 0 }, reduction { 1 };
    void prepare (float r) { sr = r; g = 1; lastG = -1; dc[0] = dc[1] = 0; }
    void process (float* L, float* R, int n, float gain, float width, bool clip) {
        if (lastG < 0) lastG = gain;
        float a = lastG, s = (gain - lastG) / (float) n; lastG = gain; const float rel = 1 - std::exp (-1.0f / (0.09f * sr)), kdc = 2 * kPi * 6.0f / sr; float pl = 0, pr = 0, mg = 1;
        for (int i = 0; i < n; ++i) {
            a += s; dc[0] += kdc * (L[i] - dc[0]); dc[1] += kdc * (R[i] - dc[1]); float l = (L[i] - dc[0]) * a, r = (R[i] - dc[1]) * a; const float m = 0.5f * (l + r), d = 0.5f * (l - r) * width; l = m + d; r = m - d;
            if (clip) { const float pk = std::max (std::abs (l), std::abs (r)), want = pk > 0.89f ? 0.89f / pk : 1.0f; g = want < g ? want : g + rel * (want - g); l *= g; r *= g; mg = std::min (mg, g); } else g = 1;
            L[i] = l; R[i] = r; pl = std::max (pl, std::abs (l)); pr = std::max (pr, std::abs (r));
        }
        const float f = std::exp (-(float) n / (0.25f * sr)); peakL.store (std::max (pl, peakL.load (std::memory_order_relaxed) * f), std::memory_order_relaxed); peakR.store (std::max (pr, peakR.load (std::memory_order_relaxed) * f), std::memory_order_relaxed); reduction.store (mg, std::memory_order_relaxed);
    }
private: float sr = 48000, g = 1, lastG = -1, dc[2] {};
};
} // namespace morphos
