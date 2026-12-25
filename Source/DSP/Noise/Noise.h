// ENGINE 4: nine stochastic generators into a colour stage and a state-variable filter.
#pragma once
#include "../../Utilities/Math.h"

namespace morphos {
struct NoiseParams { int type = 0; float color = 0, dens = 0.5f, cut = 4000, res = 0.2f, mod = 0, rate = 20, shape = 0.3f, turb = 0, inst = 0; };

class NoiseEngine {
public:
    void reset (uint32_t seed) { for (int c = 0; c < 2; ++c) ch[c] = {}; ch[0].r.seed (seed); ch[1].r.seed (seed + 101u); type = -1; duck = 0; t = 0; sd = seed; }
    void render (const NoiseParams& p, float sr, float* L, float* R, int n) {
        if (type < 0) { type = p.type; duck = 1; }
        const bool change = p.type != type;                          // structural change: 6 ms dip, swap, recover
        t += (double) n / sr;
        const float wob = valueNoise (t * (1.5 + 6 * p.turb), sd), wob2 = valueNoise (t * (0.7 + 9 * p.inst), sd + 7);
        const float cut = p.cut * std::exp2 (p.mod * 2.0f * valueNoise (t * 3.1, sd + 3) + p.turb * 1.6f * wob), amp = 1.0f - p.turb * 0.75f * clamp01 (0.5f - 0.7f * wob);
        const float rate = p.rate * std::exp2 (p.inst * 2.0f * wob2), dens = clamp01 (p.dens * (1 + p.inst * 0.8f * wob2));
        eventP = std::exp2 (12.0f * dens + 2.0f) / sr; impDec = std::exp (-1.0f / (sr * (0.0002f + 0.03f * p.shape * p.shape)));
        const float tilt = OnePole::coef (700, sr), duckStep = 1.0f / (0.006f * sr);
        for (int c = 0; c < 2; ++c) {
            auto& s = ch[c]; s.f.set (cut, p.res * 0.97f, sr); s.b.set (cut, 0.9f, sr); float* out = c ? R : L; float d = duck;
            for (int i = 0; i < n; ++i) {
                float x = gen (s, type, sr, rate, dens, p);
                const float low = s.t.lp (x, tilt); x += p.color * ((x - low) - low) * 0.9f;
                s.f.tick (x);
                out[i] = 0.8f * softClip (1.2f * amp * d * s.f.lp / (1.0f + 1.5f * p.res * p.res));
                d = change ? std::max (0.0f, d - duckStep) : std::min (1.0f, d + duckStep);
            }
            if (c) { duck = d; if (change && d <= 0) type = p.type; }
        }
    }
private:
    struct Ch { Rng r; float p0 = 0, p1 = 0, p2 = 0, br = 0, hold = 0, ph = 0, env = 0, thr = 1, e2 = 0; OnePole t, sm; Svf f, b; };
    static float pink (Ch& s) {
        const float w = s.r.bi(); s.p0 = 0.99765f * s.p0 + w * 0.0990460f; s.p1 = 0.96300f * s.p1 + w * 0.2965164f; s.p2 = 0.57000f * s.p2 + w * 1.0526913f;
        return 0.32f * (s.p0 + s.p1 + s.p2 + w * 0.1848f);
    }
    float gen (Ch& s, int type, float sr, float rate, float dens, const NoiseParams& p) {
        switch (type) {
            case 0: return s.r.bi() * 0.8f;
            case 1: return pink (s);
            case 2: s.br = 0.997f * s.br + 0.055f * s.r.bi(); return s.br * 1.5f;
            case 3: s.b.tick (s.r.bi()); return s.b.bp * (0.35f + 0.5f * dens);
            case 4: { s.ph += (200.0f + 14000.0f * dens * dens) / sr; if (s.ph >= 1) { s.ph -= ffloor (s.ph); s.hold = (float) ((int) (s.r.next() >> 29) - 3.5f) / 4.0f; } return s.sm.lp (s.hold, 0.7f); }
            case 5: {                                           // impulse train, Shape = decay length
                s.ph += rate / sr; if (s.ph >= s.thr) { s.ph = 0; s.thr = 1.0f + 0.7f * p.inst * s.r.bi(); s.env = 1; s.hold = s.r.next() & 1 ? 1.0f : -1.0f; }
                s.env *= impDec;
                return s.sm.lp (s.env * lerp (s.hold * 2.5f, s.r.bi() * 2.0f, p.shape), 0.6f); }
            case 6: { const float pr = eventP;      // velvet / random events
                if (s.r.uni() < pr) { s.env = 1; s.hold = s.r.bi() * 2.2f; } s.env *= 0.82f + 0.17f * p.shape; return s.hold * s.env; }
            case 7: {                                           // friction: stick-slip relaxation
                s.ph += (40.0f + 900.0f * dens * dens) / sr * (1 + 0.4f * s.r.bi()); if (s.ph >= s.thr) { s.ph = 0; s.thr = 0.35f + s.r.uni(); s.env = 0.4f + 0.6f * s.r.uni(); }
                s.env *= 0.9985f; return (s.ph / s.thr - 0.5f) * 1.1f * s.env + pink (s) * 0.6f * s.env; }
            default: {                                          // turbulence: pink noise under cascaded gusts
                s.e2 += 0.0004f * (s.r.bi() * 3.0f * (0.4f + dens) - 0.08f * s.e2); s.p0 *= 0.9999f; float g = std::abs (s.e2) * 18.0f; return pink (s) * std::min (2.2f, 0.25f + g * g * 4.0f); }
        }
    }
    float impDec = 0, eventP = 0; Ch ch[2]; int type = -1; float duck = 0; double t = 0; uint32_t sd = 1;
};
} // namespace morphos
