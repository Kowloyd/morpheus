// ENGINE 2: modal resonator bank. Every mode is a damped complex rotation, which stays
// stable while frequency and decay move, so materials can be morphed under a ringing note.
#pragma once
#include "../../Utilities/Math.h"

namespace morphos {
constexpr int kModes = 32;
struct Material { float ratio[kModes], amp[kModes], damp[kModes]; };   // damp: relative decay rate

class Materials {
public:
    static const Materials& get() { static const Materials m; return m; }
    Material m[8];
private:
    Materials() {
        static const float glass[8] = { 1, 2.32f, 4.25f, 6.63f, 9.38f, 12.22f, 15.6f, 19.1f };
        for (int k = 0; k < kModes; ++k) {
            const float n = (float) k + 1, h1 = hash11 ((uint32_t) k * 13u + 5u), h2 = hash11 ((uint32_t) k * 29u + 11u);
            auto set = [&] (int i, float r, float a, float d) { m[i].ratio[k] = r; m[i].amp[k] = a; m[i].damp[k] = d; };
            set (0, k == 0 ? 1.0f : std::pow (n, 1.18f) * (1 + 0.035f * h1) + 0.18f * (float) (k % 3), 1.0f / std::pow (n, 0.55f), 0.35f + 0.035f * n);     // metal plate / bell
            set (1, k < 8 ? glass[k] : 19.1f + 3.6f * (n - 8), 1.0f / std::pow (n, 0.9f), 0.45f + 0.10f * n);                                               // glass
            { float q = (2 * n + 1); set (2, k == 0 ? 1.0f : std::min (60.0f, q * q / 9.0f * 0.98f), 1.0f / std::pow (n, 1.3f), 3.5f + 2.2f * n); }          // wooden bar
            set (3, k == 0 ? 1.0f : 1 + 0.93f * (n - 1) * (1 + 0.08f * h2), 1.0f / std::pow (n, 0.8f), 2.0f + 0.6f * n);                                     // ceramic
            set (4, n * std::sqrt (1 + 0.00012f * n * n), 1.0f / n, 0.5f + 0.07f * n);                                                                       // string
            set (5, k == 0 ? 1.0f : (2 * n - 1) * (1 + 0.012f * h1), (k == 0 ? 1.4f : 0.7f / std::pow (n, 1.1f)), 1.4f + 0.35f * n);                         // hollow body
            set (6, 1 + (n - 1) * 0.5f * (1 + 0.02f * n), 1.0f / std::pow (n, 0.45f), 0.8f);                                                                  // synthetic
            set (7, std::pow (1.61803f, (n - 1) * 0.31f), 0.5f + 0.5f * std::abs (h2), 0.5f + 0.7f * std::abs (h1));                                         // experimental
        }
    }
};

struct ResParams {
    float hz = 220, mat = 1, harmonic = 0.5f, reso = 0.6f, inh = 0.1f, damp = 0.3f, exc = 0.3f, pos = 0.23f, bright = 0.5f, size = 0.5f, dens = 0.7f, spread = 0.5f, decay = 3;
    float irregular = 0, energy = 0, releaseTau = 0;    // releaseTau > 0 once the key is up
    int maxModes = kModes;
};

class ResonatorEngine {
public:
    void reset (uint32_t seed) {
        std::fill (re, re + kModes, 0.0f); std::fill (im, im + kModes, 0.0f);
        rng.seed (seed); strikeEnv = 0; lp = 0; fresh = true; energyNow = 0; count = 0;
    }
    void strike (float amount) { strikeEnv = 3.0f * amount; click = 3.0f * amount; }
    // drive: external excitation (coupled engines). gate: 0..1 envelope for the sustained excitation.
    void render (const ResParams& p, float sr, const float* drive, float gate, float* L, float* R, int n) {
        if (fresh || ++count >= 3) { update (p, sr); count = 0; fresh = false; }
        const float strikeDec = std::exp (-1.0f / (sr * (0.0015f + 0.010f * (1 - p.bright))));
        const float lpk = OnePole::coef (400.0f + 14000.0f * p.bright * p.bright, sr), cont = p.exc * p.exc * gate * 0.22f;
        float e = 0;
        for (int i = 0; i < n; ++i) {
            const float nz = rng.bi();
            float x = nz * (strikeEnv * 0.5f + cont) + click * 0.8f + drive[i]; click = 0; strikeEnv *= strikeDec;
            lp += lpk * (x - lp); x = lp;
            float l[8] {}, r[8] {};
            for (int k = 0; k < kModes; k += 8)
                for (int j = 0; j < 8; ++j) {
                    const int q = k + j; const float a = re[q] * c[q] - im[q] * s[q] + x * in[q], b = re[q] * s[q] + im[q] * c[q];
                    re[q] = a; im[q] = b; l[j] += b * gl[q]; r[j] += b * gr[q];
                }
            float sl = 0, srr = 0; for (int j = 0; j < 8; ++j) { sl += l[j]; srr += r[j]; }
            L[i] = 1.4f * softClip (sl * 0.7f); R[i] = 1.4f * softClip (srr * 0.7f); e = std::max (e, std::abs (sl) + std::abs (srr));
        }
        energyNow = e;
    }
    float energy() const { return energyNow; }
private:
    void update (const ResParams& p, float sr) {
        const auto& M = Materials::get(); const float mt = std::clamp (p.mat, 0.0f, 7.0f); const int a = std::min (6, (int) mt); const float t = mt - (float) a;
        const auto &A = M.m[a], &B = M.m[a + 1];
        const float modes = std::max (3.0f, 4.0f + 28.0f * p.dens), sizeShift = std::exp2 ((0.5f - p.size) * 1.0f), dampMul = std::exp2 (6.0f * p.damp - 2.0f);
        float g2 = 0;
        for (int k = 0; k < kModes; ++k) {
            const float n = (float) k + 1; float r = A.ratio[k] * std::pow (B.ratio[k] / A.ratio[k], t);
            r = lerp (r, k < 1 ? 1.0f : n, p.harmonic);                                         // tuned: modes gather on the harmonic series
            r *= std::sqrt (1.0f + p.inh * p.inh * 0.06f * (n * n - 1.0f));
            if (k) r *= 1.0f + p.irregular * 0.09f * hash11 ((uint32_t) k + 77u);
            const float f = p.hz * (k ? r * lerp (1.0f, sizeShift, 1 - p.harmonic) : 1.0f);
            float amp = lerp (A.amp[k], B.amp[k], t) * std::abs (sin2pi (0.5f * n * p.pos)) * clamp01 (modes - (float) k);
            amp *= std::pow (n, (p.bright - 0.55f) * 1.6f + p.energy * 0.8f) * clamp01 ((sr * 0.46f - f) / (sr * 0.06f));
            if (k >= p.maxModes) amp = 0;
            amp *= 1.0f + p.irregular * hash11 ((uint32_t) k + 177u) * 0.7f;
            const float rel = lerp (A.damp[k], B.damp[k], t);
            float tau = p.decay * (0.25f + 1.5f * p.reso) / (1.0f + rel * dampMul * 0.35f * (1.0f + 0.5f * p.size));
            if (p.releaseTau > 0) tau = std::min (tau, p.releaseTau);
            const float rad = std::exp (-1.0f / (std::max (tau * 0.145f, 0.0015f) * sr)), w = 2 * kPi * std::min (f, sr * 0.47f) / sr;
            c[k] = rad * std::cos (w); s[k] = rad * std::sin (w);
            in[k] = amp * std::sqrt (std::max (1.0f - rad, 1e-6f)) ; g2 += amp * amp;
            const float pan = (k ? ((k & 1) ? 1.0f : -1.0f) * (0.3f + 0.7f * std::abs (hash11 ((uint32_t) k + 9u))) : 0.0f) * p.spread;
            gl[k] = std::sqrt (1 - pan * 0.95f); gr[k] = std::sqrt (1 + pan * 0.95f);
        }
        const float g = 4.2f / std::sqrt (std::max (g2, 1e-5f)); for (int k = 0; k < kModes; ++k) in[k] *= g;
    }
    alignas (32) float re[kModes] {}, im[kModes] {}, c[kModes] {}, s[kModes] {}, in[kModes] {}, gl[kModes] {}, gr[kModes] {};
    Rng rng; float strikeEnv = 0, click = 0, lp = 0, energyNow = 0; int count = 0; bool fresh = true;
};
} // namespace morphos
