// SOURCE MORPH weights and the autonomous Morph Motion generators.
#pragma once
#include "../../Parameters/Parameters.h"
#include "../../Utilities/Math.h"

namespace morphos {
// Corners: (0,1) oscillator, (1,1) resonator, (1,0) granular, (0,0) noise. Weights are equal-power:
// the squares always sum to 1, so the level holds steady anywhere on the pad.
inline void sourceWeights (float x, float y, float character, float w[4]) {
    x = clamp01 (x); y = clamp01 (y); x = x * x * (3 - 2 * x); y = y * y * (3 - 2 * y);
    const float c = (character - 0.5f) * 2.0f;                       // -1 tonal ... +1 granular/noisy
    float b[4] = { (1 - x) * y * std::exp2 (-1.5f * c), x * y * std::exp2 (-0.8f * c), x * (1 - y) * std::exp2 (1.0f * c), (1 - x) * (1 - y) * std::exp2 (1.5f * c) };
    const float s = b[0] + b[1] + b[2] + b[3];
    for (int i = 0; i < 4; ++i) w[i] = std::sqrt (b[i] / s);
}

struct MotionOut { float x = 0, y = 0; };
class MorphMotion {
public:
    void reset() { ph = 0; z = {}; }
    MotionOut run (const float* p, int base, float bpm, float globalSpeed, float dtSec, uint32_t seed) {    // base = M1Dest or M2Dest
        auto v = [&] (int e) { return p[base + (e - M1Dest)]; };
        const float hz = v (M1Sync) > 0.5f ? bpm / 60.0f / (float) kDivBeats[(int) v (M1Rate)] : v (M1Speed);
        ph += (double) hz * globalSpeed * dtSec;
        double q = ph + v (M1Phase); const int dir = (int) v (M1Dir);
        if (dir == 1) q = -q; else if (dir == 2) { double c = std::floor (q * 0.5); q -= c * 2; if (q > 1) q = 2 - q; }
        const float shape = v (M1Shape), rnd = v (M1Rand); MotionOut o; const float f = (float) (q - std::floor (q));
        switch ((int) v (M1Mode)) {
            case 0: {                                                   // SMOOTH: gentle Lissajous path
                float a = sin2pi (f); o.x = lerp (1 - 4 * std::abs (wrap01 (f + 0.25f) - 0.5f), a, shape); o.y = sin2pi ((float) (q * 0.5 - std::floor (q * 0.5)) + 0.25f); break; }
            case 1: {                                                   // FRACTURE: jumps between fixed waypoints
                auto i = (uint32_t) (int64_t) std::floor (q * 4) & 15u; float g = (float) (q * 4 - std::floor (q * 4)), k = clamp01 (g / (0.04f + 0.9f * shape)); k = k * k * (3 - 2 * k);
                auto pt = [&] (uint32_t n, uint32_t s) { return hash11 ((n & 15u) * 101u + s + seed); };
                o.x = lerp (pt (i + 15u, 1), pt (i, 1), k); o.y = lerp (pt (i + 15u, 2), pt (i, 2), k); break; }
            case 2: {                                                   // KINETIC: rotation, Shape squares the orbit
                float a = sin2pi (f), b = sin2pi (f + 0.25f), k = 1 + 3 * shape; o.x = softClip (a * k) / softClip (k); o.y = softClip (b * k) / softClip (k); break; }
            default:                                                    // ORGANIC: bounded smooth noise in two octaves
                o.x = 0.75f * valueNoise (q * 2, seed + 1) + 0.25f * (1 + shape) * valueNoise (q * 5, seed + 2);
                o.y = 0.75f * valueNoise (q * 2, seed + 3) + 0.25f * (1 + shape) * valueNoise (q * 5, seed + 4);
        }
        if (rnd > 0) { o.x = lerp (o.x, valueNoise (q * 3, seed + 9), rnd * 0.7f); o.y = lerp (o.y, valueNoise (q * 3, seed + 10), rnd * 0.7f); }
        const float sm = v (M1Smooth), k = 1.0f - std::exp (-dtSec / (0.004f + 0.8f * sm * sm / std::max (hz, 0.05f)));
        z.x += k * (std::clamp (o.x, -1.0f, 1.0f) - z.x); z.y += k * (std::clamp (o.y, -1.0f, 1.0f) - z.y);
        return z;
    }
private:
    double ph = 0; MotionOut z;
};
} // namespace morphos
