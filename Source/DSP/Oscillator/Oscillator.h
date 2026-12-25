// ENGINE 1: band-limited oscillator with continuous waveform morphing.
#pragma once
#include "../../Utilities/Math.h"
#include <array>

namespace morphos {
// Eight procedurally generated frames, each stored as a band-limited mip pyramid.
class Wavetable {
public:
    static constexpr int Size = 2048, Frames = 8, Mips = 10;
    static const Wavetable& get() { static const Wavetable t; return t; }
    float read (int mip, float frame, float phase) const {
        int f = std::min ((int) frame, Frames - 2); float ff = std::min (1.0f, frame - (float) f), x = phase * Size;
        int i = (int) x; float t = x - (float) i; i &= Size - 1;
        const float* a = at (f, mip); const float* b = at (f + 1, mip);
        return lerp (lerp (a[i], a[i + 1], t), lerp (b[i], b[i + 1], t), ff);
    }
    static int mipFor (float dt) { int m = 0; float h = 512; while (m < Mips - 1 && h * dt > 0.45f) { h *= 0.5f; ++m; } return m; }
private:
    std::vector<float> d;
    const float* at (int f, int m) const { return d.data() + (size_t) (f * Mips + m) * (Size + 1); }
    static float amp (int frame, int h, float& ph) {
        const float n = (float) h; ph = 0;
        switch (frame) {
            case 0: return h == 1 ? 1.0f : h == 2 ? 0.35f : h == 3 ? 0.12f : 0;                     // warm
            case 1: return (h & 1) ? 1.0f / (n * std::sqrt (n)) : 0.15f / n;                        // hollow reed
            case 2: return (std::exp (-std::pow ((n - 5) / 2.0f, 2.0f)) + 0.6f / n + 0.5f * std::exp (-std::pow ((n - 14) / 3.0f, 2.0f)));  // vowel A
            case 3: return (std::exp (-std::pow ((n - 3) / 1.2f, 2.0f)) + 0.4f / n + 0.7f * std::exp (-std::pow ((n - 24) / 4.0f, 2.0f)));  // vowel I
            case 4: { int k = h; while (k % 2 == 0) k /= 2; return k == 1 ? 1.0f / std::sqrt (n) : 0; }        // octaves / organ
            case 5: ph = 0.25f * n * n * 0.013f; return 1.0f / std::sqrt (n) * std::exp (-n / 60.0f);          // dispersed
            case 6: return (h % 3 == 1) ? 1.0f / std::sqrt (n) : 0.02f / n;                                   // sparse / digital
            default: ph = hash11 ((uint32_t) h * 31u) * 0.5f; return 0.7f / std::sqrt (n);                    // bright cluster
        }
    }
    Wavetable() : d ((size_t) (Frames * Mips * (Size + 1))) {
        std::vector<double> acc ((size_t) Size);
        for (int f = 0; f < Frames; ++f) {
            float norm = 1;
            for (int m = 0; m < Mips; ++m) {
                std::fill (acc.begin(), acc.end(), 0.0);
                for (int h = 1; h <= (512 >> m); ++h) {
                    float ph, a = amp (f, h, ph); if (a < 1e-5f) continue;
                    double c = std::cos (6.283185307 * h / Size), s = std::sin (6.283185307 * h / Size), x = std::sin (6.283185307 * ph), y = std::cos (6.283185307 * ph);
                    for (int i = 0; i < Size; ++i) { acc[(size_t) i] += a * x; double nx = x * c + y * s; y = y * c - x * s; x = nx; }
                }
                float* o = d.data() + (size_t) (f * Mips + m) * (Size + 1);
                if (m == 0) { double e = 0; for (double v : acc) e += v * v; norm = 0.6f / (float) std::sqrt (e / Size); }
                for (int i = 0; i < Size; ++i) o[i] = (float) acc[(size_t) i] * norm;
                o[Size] = o[0];
            }
        }
    }
};

struct OscParams {
    float hz = 220, wave = 2, pw = 0.5f, fm = 0, ratio = 2, pm = 0, am = 0, shape = 0, harm = 0, sub = 0, detune = 0, spread = 0, cut = 10000, res = 0, drift = 0;
    int uni = 1;
};

class OscillatorEngine {
public:
    static constexpr int MaxUni = 7;
    void reset (uint32_t seed) {
        Rng r; r.seed (seed);
        for (int u = 0; u < MaxUni; ++u) { ph[u] = u ? r.uni() : 0; dr[u] = r.bi(); }
        mod = subPh = 0; for (auto& h : hb) h.reset(); fl.reset(); fr.reset(); first = true;
    }
    // os = 1, 2 or 4 times oversampling
    void render (const OscParams& p, float sr, int os, float* L, float* R, int n) {
        const float osr = sr * (float) os, dt0 = std::min (p.hz / osr, 0.45f);
        const int uni = std::clamp (p.uni, 1, MaxUni);
        float dt[MaxUni], gl[MaxUni], gr[MaxUni]; const float g = 0.5f / std::sqrt ((float) uni);
        for (int u = 0; u < uni; ++u) {
            float x = uni > 1 ? 2.0f * (float) u / (float) (uni - 1) - 1.0f : 0.0f;
            dt[u] = std::min (0.45f, dt0 * std::exp2 ((x * p.detune * 45.0f + dr[u] * p.drift * 25.0f) / 1200.0f));
            float pan = x * p.spread * ((u & 1) ? -1.0f : 1.0f);
            gl[u] = g * std::sqrt (1 - pan) ; gr[u] = g * std::sqrt (1 + pan);
        }
        const int w0 = std::clamp ((int) p.wave, 0, 5); const float wf = clamp01 (p.wave - (float) w0);
        const float bw = 1.0f + p.fm * 5.0f + p.pm * 6.0f;
        const int mip = Wavetable::mipFor (dt0 * std::min (bw, 4.0f));
        const float modInc = dt0 * p.ratio, fmA = p.fm * p.fm * 6.0f, pmA = p.pm * p.pm * 1.2f, frame = p.shape * (Wavetable::Frames - 1);
        const float harmLim = clamp01 (2.0f - dt0 * (float) os * 5.0f * 2.2f) * p.harm, hNorm = 1.0f / (1.0f + 0.8f * harmLim);
        const float fold = p.shape * clamp01 (1.5f - dt0 * (float) os * 8.0f);
        if (first) { fl.set (p.cut, p.res, sr); fr = fl; first = false; }
        fl.set (p.cut, p.res * 0.93f, sr); { float a = fr.s1, b = fr.s2; fr = fl; fr.s1 = a; fr.s2 = b; }

        float bl[4], br[4];
        for (int i = 0; i < n; ++i) {
            for (int o = 0; o < os; ++o) {
                const float m = sin2pi (mod); mod += modInc; mod -= ffloor (mod);
                const float am = 1.0f - p.am * (0.5f + 0.5f * m), fmul = 1.0f + fmA * m, pmo = pmA * m;
                float l = 0, r = 0;
                for (int u = 0; u < uni; ++u) {
                    const float d = dt[u] * fmul; ph[u] += d; ph[u] -= ffloor (ph[u]);
                    float q = ph[u] + pmo; q -= ffloor (q);
                    const float ad = std::clamp (std::abs (d) + (pmA > 0 ? pmA * 6.28f * modInc : 0.0f), 1e-6f, 0.45f);
                    float y = wave (w0, q, ad, p, frame, mip);
                    if (wf > 0.001f) y = lerp (y, wave (w0 + 1, q, ad, p, frame, mip), wf);
                    if (harmLim > 0.001f) y = (y + harmLim * (0.55f * sin2pi (2 * q) + 0.4f * sin2pi (3 * q) + 0.3f * sin2pi (5 * q))) * hNorm;
                    if (fold > 0.001f && w0 < 5) y = lerp (y, sin2pi (0.25f * y * (1.0f + 3.0f * fold)), std::min (1.0f, fold * 2.0f));
                    l += y * gl[u]; r += y * gr[u];
                }
                subPh += dt0 * 0.5f; subPh -= ffloor (subPh);
                const float s = p.sub * 0.6f * sin2pi (subPh);
                bl[o] = l * am + s; br[o] = r * am + s;
            }
            float x = bl[0], y = br[0];
            if (os == 4) {
                bl[0] = hb[0].down (bl[0], bl[1]); bl[1] = hb[0].down (bl[2], bl[3]); br[0] = hb[1].down (br[0], br[1]); br[1] = hb[1].down (br[2], br[3]);
            }
            if (os >= 2) { x = hb[2].down (bl[0], bl[1]); y = hb[3].down (br[0], br[1]); }
            fl.tick (x); fr.tick (y); L[i] = fl.lp; R[i] = fr.lp;
        }
    }
private:
    static float blep (float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0;
    }
    static float wave (int w, float p, float dt, const OscParams& o, float frame, int mip) {
        switch (w) {
            case 0: return sin2pi (p);
            case 1: { float q = p + 0.25f; q -= ffloor (q); return 1.0f - 4.0f * std::abs (q - 0.5f); }
            case 2: return 0.8f * (2.0f * p - 1.0f - blep (p, dt));
            case 3: return pulse (p, dt, 0.5f);
            case 4: return pulse (p, dt, o.pw);
            case 5: return Wavetable::get().read (mip, frame, p);
            default: {                                         // procedural: formant-warped sine, index tamed near Nyquist
                float k = (0.15f + 0.6f * o.shape) * clamp01 (1.0f - dt * 12.0f);
                return sin2pi (p + k * sin2pi (3.0f * p + 0.2f * sin2pi (2.0f * p)));
            }
        }
    }
    static float pulse (float p, float dt, float pw) {
        float y = p < pw ? 1.0f : -1.0f, q = p - pw; q -= ffloor (q);
        return 0.7f * (y + blep (p, dt) - blep (q, dt) - (2.0f * pw - 1.0f));
    }
    float ph[MaxUni] {}, dr[MaxUni] {}, mod = 0, subPh = 0; HalfBand hb[4]; Svf fl, fr; bool first = true;
};
} // namespace morphos
