// Six-module effects rack: filter > saturation > dimension > spectral delay > shimmer > reverb.
#pragma once
#include "../../Parameters/Parameters.h"
#include "../../Utilities/Math.h"

namespace morphos {
struct Ramp { float v = 0; void go (float t, int n, float& a, float& s) { a = v; s = (t - v) / (float) n; v = t; } };

class MultiFilter {
public:
    void prepare (float r) { sr = r; f[0].reset(); f[1].reset(); }
    void process (float* L, float* R, int n, int mode, float cut, float res, float drive, float morph, float mix) {
        float a, s; wet.go (mix, n, a, s); if (a < 1e-5f && mix < 1e-5f) return;
        float t[4] {}; if (mode < 4) t[mode] = 1; else { const float m = morph * 3; const int i = std::min (2, (int) m); t[i < 1 ? 0 : i == 1 ? 2 : 1] = 1 - (m - (float) i); t[i < 1 ? 2 : i == 1 ? 1 : 3] = m - (float) i; }
        for (int k = 0; k < 4; ++k) { w0[k] = tap[k]; tap[k] = first ? t[k] : tap[k] + 0.2f * (t[k] - tap[k]); if (first) w0[k] = t[k]; } first = false;
        const float dg = 1 + drive * 7, og = 1 / std::sqrt (dg);
        for (int c = 0; c < 2; ++c) {
            float* x = c ? R : L; float w = a; f[c].set (cut, res * 0.985f, sr);
            for (int i = 0; i < n; ++i) {
                w += s; const float u = (float) i / (float) n; float in = drive > 0.001f ? softClip (x[i] * dg) * og : x[i]; f[c].tick (in);
                const float bp = f[c].bp * f[c].k, y = f[c].lp * lerp (w0[0], tap[0], u) + f[c].hp * lerp (w0[1], tap[1], u) + bp * lerp (w0[2], tap[2], u) + (in - bp) * lerp (w0[3], tap[3], u);
                x[i] = lerp (x[i], y, w);
            }
        }
    }
private: Svf f[2]; float sr = 48000, tap[4] {}, w0[4] {}; bool first = true; Ramp wet;
};

class Saturator {                                       // 2x oversampled waveshaper
public:
    void process (float* L, float* R, int n, int mode, float drive, float mix) {
        float a, s; wet.go (mix, n, a, s); if (a < 1e-5f && mix < 1e-5f) return;
        if (mode != cur) { fade -= 0.12f; if (fade <= 0) { cur = mode; fade = 0; } } else fade = std::min (1.0f, fade + 0.12f);
        const float d = std::exp2 (drive * 5.5f), og = 1.0f / std::pow (d, 0.62f);
        for (int c = 0; c < 2; ++c) {
            float* x = c ? R : L; float w = a;
            for (int i = 0; i < n; ++i) {
                w += s; float p, q; up[c].up (x[i], p, q); const float y = dn[c].down (shape (p * d), shape (q * d)); const float dc = c1[c] += 0.0008f * (y - c1[c]);
                x[i] = lerp (x[i], (y - dc) * og, w * fade);
            }
        }
    }
private:
    float shape (float x) const {
        switch (cur) {
            case 0: return softClip (x);
            case 1: { const float b = softClip (x + 0.35f) - 0.338f; return x > 0 ? b : 1.15f * softClip (x * 0.8f + 0.35f) - 0.389f; }     // asymmetric: even harmonics
            case 2: return std::clamp (x, -0.8f, 0.8f);
            default: return sin2pi (0.25f * softClip (x * 0.6f) * (1.0f + 2.2f * std::min (std::abs (x), 1.5f)));                             // wavefolder
        }
    }
    HalfBand up[2], dn[2]; float c1[2] {}, fade = 1; int cur = 0; Ramp wet;
};

class Dimension {
public:
    void prepare (float r) { sr = r; for (auto& x : d) x.prepare ((int) (r * 0.05f)); }
    void process (float* L, float* R, int n, float rate, float depth, float width, float fb, float mix) {
        float a, s; wet.go (mix, n, a, s); if (a < 1e-5f && mix < 1e-5f) { if (! idle) { for (auto& x : d) x.clear(); z[0] = z[1] = 0; idle = true; } return; } idle = false;
        for (int i = 0; i < n; ++i) {
            a += s; ph += rate / sr; ph -= ffloor (ph); dz += 0.002f * (depth - dz); float o[2];
            d[0].push (L[i] + fb * softClip (z[1] * 0.83f)); d[1].push (R[i] + fb * softClip (z[0] * 0.83f));
            for (int c = 0; c < 2; ++c) {
                const float p = ph + 0.25f * (float) c, m = sr * 0.001f;
                o[c] = 0.6f * (d[c].read (m * (9 + 5 * dz * sin2pi (p))) + d[c].read (m * (14 + 6 * dz * sin2pi (p * 1 + 0.37f))));
            }
            z[0] = o[0]; z[1] = o[1]; const float mid = 0.5f * (o[0] + o[1]), sd = (o[0] - o[1]) * width;
            L[i] += a * (mid + sd - 0.4f * L[i]); R[i] += a * (mid - sd - 0.4f * R[i]);
        }
    }
private: DelayLine d[2]; float sr = 48000, ph = 0, z[2] {}, dz = 0; bool idle = true; Ramp wet;
};

struct Allpass { DelayLine d; int len = 1; void prepare (int l) { len = l; d.prepare (l + 4); } float tick (float x, float g) { const float y = d.at (len - 1), v = x + g * y; d.push (v); return y - g * v; } };

// Four bands with their own delay times: Spectral Shift spreads the echoes over the spectrum.
class SpectralDelay {
public:
    void prepare (float r) { sr = r; for (auto& c : d) for (auto& b : c) b.prepare ((int) (r * 4.2f)); int k = 0; for (auto& c : ap) for (auto& x : c) x.prepare ((int) (r * (0.0047f + 0.0031f * (float) k++))); for (auto& t : tz) t = r * 0.3f; }
    void process (float* L, float* R, int n, float time, float fb, float shift, float filt, float diff, float mix) {
        float a, s; wet.go (mix, n, a, s); if (a < 1e-5f && mix < 1e-5f) { if (! idle) { clear(); idle = true; } return; } idle = false;
        const float k1 = OnePole::coef (250, sr), k2 = OnePole::coef (1100, sr), k3 = OnePole::coef (4200, sr), kf = OnePole::coef (filt, sr), kh = OnePole::coef (70, sr), g = diff * 0.62f, slew = 1 - std::exp (-1.0f / (0.12f * sr));
        float tgt[4]; for (int b = 0; b < 4; ++b) tgt[b] = std::clamp (time * std::exp2 (shift * ((float) b - 1.0f) * 0.5f), 0.002f, 4.0f) * sr;
        for (int i = 0; i < n; ++i) {
            a += s; for (int b = 0; b < 4; ++b) tz[b] += slew * (tgt[b] - tz[b]);
            const float in[2] = { L[i], R[i] }; float o[2];
            for (int c = 0; c < 2; ++c) { o[c] = 0; for (int b = 0; b < 4; ++b) o[c] += d[c][b].read (tz[b]); }
            for (int c = 0; c < 2; ++c) {
                float f = lp[c].lp (o[1 - c], kf); f -= hp[c].lp (f, kh); float x = in[c] + fb * softClip (f);
                for (auto& p : ap[c]) x = lerp (x, p.tick (x, g), std::min (1.0f, diff * 4));
                const float l1 = x1[c].lp (x, k1), l2 = x2[c].lp (x, k2), l3 = x3[c].lp (x, k3); d[c][0].push (l1); d[c][1].push (l2 - l1); d[c][2].push (l3 - l2); d[c][3].push (x - l3);
            }
            L[i] += a * lp2[0].lp (o[0], kf); R[i] += a * lp2[1].lp (o[1], kf);
        }
    }
private:
    void clear() { for (auto& c : d) for (auto& b : c) b.clear(); for (auto& c : ap) for (auto& x : c) x.d.clear(); }
    DelayLine d[2][4]; Allpass ap[2][3]; OnePole lp[2], lp2[2], hp[2], x1[2], x2[2], x3[2]; float tz[4] {}, sr = 48000; bool idle = true; Ramp wet;
};

// Eight-line feedback delay network, shared design of reverb and shimmer.
class Fdn {
public:
    void prepare (float r, float baseMs) { sr = r; static const float m[8] = { 1, 1.171f, 1.319f, 1.523f, 1.733f, 1.907f, 2.113f, 2.371f }; for (int i = 0; i < 8; ++i) { base[i] = baseMs * 0.001f * m[i] * r; d[i].prepare ((int) (base[i] * 1.7f + 64)); len[i] = base[i]; }
        static const float am[8] = { 1.13f, 1.61f, 2.87f, 4.31f, 1.31f, 1.79f, 3.07f, 4.79f }; for (int i = 0; i < 8; ++i) ap[i].prepare ((int) (am[i] * 0.0021f * r)); }
    void clear() { for (auto& x : d) x.clear(); for (auto& x : ap) x.d.clear(); for (auto& z : dz) z.z = 0; }
    void setup (float size, float decay, float damp) { sz = 0.35f + 1.25f * size; dec = decay; kd = OnePole::coef (18000.0f * std::exp2 (-5.0f * damp), sr); for (int i = 0; i < 8; ++i) g[i] = std::pow (10.0f, -3.0f * len[i] / (sr * std::max (0.1f, dec))); }
    void tick (float inL, float inR, float diff, float& oL, float& oR) {
        const float gd = 0.72f * diff; for (int k = 0; k < 4; ++k) { inL = ap[k].tick (inL, gd); inR = ap[k + 4].tick (inR, gd); }
        ph += 0.37f / sr; if (ph >= 1) ph -= 1; float x[8], sum = 0;
        for (int i = 0; i < 8; ++i) { len[i] += 0.0004f * (base[i] * sz - len[i]); const float md = i < 4 ? sr * 0.00022f * sin2pi (ph + 0.25f * (float) i) : 0; x[i] = g[i] * dz[i].lp (d[i].read (len[i] + md), kd); sum += x[i]; }
        sum *= 0.25f; for (int i = 0; i < 8; ++i) d[i].push ((i & 1 ? inR : inL) * 0.5f + x[i] - sum);
        oL = x[0] - x[3] + x[4] - x[7] + 0.5f * (x[2] - x[5]); oR = x[1] - x[2] + x[5] - x[6] + 0.5f * (x[3] - x[4]);
    }
private: DelayLine d[8]; Allpass ap[8]; OnePole dz[8]; float base[8] {}, len[8] {}, g[8] {}, sr = 48000, sz = 1, dec = 2, kd = 0.5f, ph = 0;
};

class Shimmer {
public:
    void prepare (float r) { sr = r; net.prepare (r, 31); for (auto& x : ps) x.prepare ((int) (r * 0.12f)); }
    void process (float* L, float* R, int n, float pitch, float fb, float diff, float decay, float mix) {
        float a, s; wet.go (mix, n, a, s); if (a < 1e-5f && mix < 1e-5f) { if (! idle) { net.clear(); for (auto& x : ps) x.clear(); z[0] = z[1] = 0; idle = true; } return; } idle = false;
        net.setup (0.7f, decay, 0.35f); const float win = 0.07f * sr, inc = (1 - std::exp2 (pitch / 12.0f)) / win;
        for (int i = 0; i < n; ++i) {
            a += s; ph += inc; ph -= ffloor (ph); const float p2 = wrap01 (ph + 0.5f), w1 = 0.5f - 0.5f * sin2pi (ph + 0.25f), w2 = 1 - w1; float sh[2];
            for (int c = 0; c < 2; ++c) { ps[c].push ((c ? R[i] : L[i]) + fb * softClip (z[c])); sh[c] = w1 * ps[c].read (2 + ph * win) + w2 * ps[c].read (2 + p2 * win); }
            net.tick (sh[0], sh[1], diff, z[0], z[1]); L[i] += a * 0.8f * z[0]; R[i] += a * 0.8f * z[1];
        }
    }
private: Fdn net; DelayLine ps[2]; float sr = 48000, ph = 0, z[2] {}; bool idle = true; Ramp wet;
};

class MorphReverb {
public:
    void prepare (float r) { sr = r; net.prepare (r, 34); pre[0].prepare ((int) (r * 0.27f)); pre[1].prepare ((int) (r * 0.27f)); }
    void process (float* L, float* R, int n, float size, float decay, float preMs, float damp, float diff, float width, float mix) {
        float a, s; wet.go (mix, n, a, s); if (a < 1e-5f && mix < 1e-5f) { if (! idle) { net.clear(); pre[0].clear(); pre[1].clear(); idle = true; } return; } idle = false;
        net.setup (size, decay, damp); const float dt = preMs * 0.001f * sr + 1;
        for (int i = 0; i < n; ++i) {
            a += s; pz += 0.001f * (dt - pz); pre[0].push (L[i]); pre[1].push (R[i]); float x, y; net.tick (pre[0].read (pz), pre[1].read (pz), diff, x, y);
            const float m = 0.5f * (x + y), d = 0.5f * (x - y) * width; const float dry = 1 - 0.6f * a * a; L[i] = L[i] * dry + a * 1.1f * (m + d); R[i] = R[i] * dry + a * 1.1f * (m - d);
        }
    }
private: Fdn net; DelayLine pre[2]; float sr = 48000, pz = 0; bool idle = true; Ramp wet;
};
} // namespace morphos
