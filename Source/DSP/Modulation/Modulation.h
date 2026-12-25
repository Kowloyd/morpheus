// Global LFOs, random generator and sample & hold.
#pragma once
#include "../../Parameters/Parameters.h"
#include "../../Utilities/Math.h"

namespace morphos {
class Lfo {
public:
    float run (int wave, float hz, float phase, float dt, uint32_t seed) {
        ph += (double) hz * dt; const double q = ph + phase; const float f = (float) (q - std::floor (q)); const auto cyc = (uint32_t) (int64_t) std::floor (q);
        switch (wave) {
            case 0: return sin2pi (f);
            case 1: return 1 - 4 * std::abs (wrap01 (f + 0.25f) - 0.5f);
            case 2: return 2 * f - 1;
            case 3: return 1 - 2 * f;
            case 4: return f < 0.5f ? 1.0f : -1.0f;
            case 5: return hash11 (cyc * 7u + seed);
            default: return valueNoise (q, seed);
        }
    }
    void reset() { ph = 0; }
private: double ph = 0;
};

class RandomGen {                                       // stepped random with adjustable slew
public:
    float run (float hz, float smooth, float dt) {
        ph += hz * dt; if (ph >= 1) { ph -= std::floor (ph); tgt = r.bi(); }
        z += (1 - std::exp (-dt / (0.0005f + smooth * 0.5f / hz))) * (tgt - z); return z;
    }
    void reset (uint32_t s) { r.seed (s); ph = 0; tgt = z = r.bi(); }
private: Rng r; float ph = 0, tgt = 0, z = 0;
};

// Polarity 0 keeps the source as it is, 1 maps it to 0..1, 2 maps it to -1..1.
inline float shapeMod (float v, bool srcBipolar, int polarity, int curve) {
    if (polarity == 1 && srcBipolar) v = 0.5f + 0.5f * v; else if (polarity == 2 && ! srcBipolar) v = 2.0f * v - 1.0f;
    const float a = std::abs (v), s = v < 0 ? -1.0f : 1.0f;
    return curve == 1 ? s * std::sqrt (a) : curve == 2 ? s * a * a : curve == 3 ? s * a * a * (3 - 2 * a) : v;
}
} // namespace morphos
