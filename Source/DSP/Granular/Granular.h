// ENGINE 3: procedural granular engine. No samples: grains read a per-voice ring that is written
// by the internal generator or by the other engines. The grain pool has a fixed capacity.
#pragma once
#include "../../Utilities/Math.h"

namespace morphos {
struct GrainParams {
    int src = 0, mode = 0; float hz = 220, size = 90, dens = 35, pitch = 0, pos = 0.2f, jit = 0.3f, spread = 0.7f, rnd = 0.1f, win = 0, fb = 0, dir = 0, tex = 0.3f;
};

class GranularEngine {
public:
    static constexpr int Pool = 32;
    void prepare (float sr) { int n = 1; while ((float) n < sr * 2.0f) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; }
    void reset (uint32_t seed) {
        for (auto& g : gr) g.on = false;
        rng.seed (seed); w = 0; filled = 0; next = 0; fbz = 0; active = 0; srcNow = -1; srcGain = 1; t = 0; sd = seed;
        std::fill (buf.begin(), buf.begin() + 16, 0.0f);
        for (int k = 0; k < 6; ++k) ph[k] = 0;
    }
    int activeGrains() const { return active; }
    // gate: voice envelope, sampled when a grain is born, so grains already in flight finish naturally.
    // ext: the three other engines (mono); have[i] says whether that engine is running.
    void render (const GrainParams& p, float sr, const float* const ext[3], const bool have[3], float gate, bool spawning, int budget, float* L, float* R, int n) {
        // A source whose engine is switched off falls back to the internal generator, through the same fade.
        const bool any = have[0] || have[1] || have[2]; const int want = (p.src >= 1 && p.src <= 3 && ! have[p.src - 1]) || (p.src == 4 && ! any) ? 0 : p.src;
        if (srcNow < 0) srcNow = want;
        t += (double) n / sr;
        const int len = mask + 1; const float durS = std::clamp (p.size, 2.0f, 700.0f) * 0.001f;
        const float dens = std::min (p.dens, (float) (Pool - 4) / durS), overlap = dens * durS, norm = 0.62f / std::sqrt (std::max (1.0f, overlap));
        const bool frozen = p.mode == 3 && (float) filled > sr * 0.6f;
        const float gs = 1.0f / (0.006f * sr);
        float amps[6]; for (int k = 0; k < 6; ++k) amps[k] = (k ? (0.12f + p.tex) / (float) (k + 1) : 0.7f) * (0.6f + 0.4f * valueNoise (t * (0.8 + 0.3 * k), sd + (uint32_t) k)) * clamp01 ((0.45f - p.hz * (float) (k + 1) / sr) * 20);
        for (int i = 0; i < n; ++i) {
            // 1. feed the ring
            float in = 0;
            if (srcNow == 0) {
                for (int k = 0; k < 6; ++k) { ph[k] += p.hz * ((float) k + 1) * (1 + 0.0011f * (float) (k * k)) / sr; ph[k] -= ffloor (ph[k]); in += amps[k] * sin2pi (ph[k]); }
                in += rng.bi() * 0.10f * p.tex;
            } else if (srcNow < 4) in = ext[srcNow - 1][i] * 1.3f;
            else for (int k = 0; k < 3; ++k) in += ext[k][i] * 0.8f;
            if (srcNow != want) { srcGain -= gs; if (srcGain <= 0) { srcGain = 0; srcNow = want; } } else srcGain = std::min (1.0f, srcGain + gs);
            if (! frozen) { w = (w + 1) & mask; buf[(size_t) w] = in * srcGain + p.fb * softClip (fbz); if (filled < len) ++filled; }
            // 2. schedule
            next -= dens / sr;
            if (next <= 0) {
                const float r = rng.uni();
                next += p.mode == 1 ? 1.0f : p.mode == 2 ? std::min (4.0f, -std::log (1 - 0.98f * r)) : 1.0f + (r - 0.5f) * (0.4f + 1.2f * p.jit);
                next = std::max (next, 0.02f);
                if (spawning && active < std::min (Pool, budget)) spawn (p, sr, durS, norm * gate, frozen, len);
            }
            // 3. sum grains
            float l = 0, r = 0;
            for (auto& g : gr) if (g.on) {
                const auto j = (int64_t) g.pos; const float f = (float) (g.pos - (double) j);
                float x = lerp (buf[(size_t) (j & mask)], buf[(size_t) ((j + 1) & mask)], f);
                g.pos += g.inc; const float a = g.age; g.age += g.da;
                const float hann = 0.5f - 0.5f * sin2pi (a + 0.25f), edge = std::min (1.0f, std::min (a, 1 - a) * 9.0f), perc = std::min (1.0f, a * 40) * g.dec * (1 - a); g.dec *= g.dk;
                const float win = p.win < 0.5f ? lerp (hann, edge, p.win * 2) : lerp (edge, perc * 1.4f, p.win * 2 - 1);
                if (g.tex > 0.01f) { g.f.tick (x); x = lerp (x, g.f.bp * 1.6f, g.tex); }
                x *= win; l += x * g.l; r += x * g.r;
                if (g.age >= 1) { g.on = false; --active; }
            }
            L[i] = l; R[i] = r; fbz = 0.5f * (l + r);
        }
    }
private:
    struct Grain { double pos = 0, inc = 1; float age = 0, da = 0, l = 0, r = 0, tex = 0, dec = 1, dk = 1; Svf f; bool on = false; };
    void spawn (const GrainParams& p, float sr, float durS, float norm, bool frozen, int len) {
        Grain* g = nullptr; for (auto& q : gr) if (! q.on) { g = &q; break; }
        if (! g) return;
        const bool scatter = p.mode == 2; const float rnd = scatter ? 0.35f + 0.65f * p.rnd : p.rnd;
        float ratio = std::exp2 ((p.pitch + (rng.uni() < rnd * 0.5f ? 12.0f * (float) ((int) (rng.next() % 3u) - 1) : 0.0f) + rng.bi() * rnd * 0.35f) / 12.0f);
        ratio = std::clamp (ratio, 0.1f, 8.0f);
        const bool rev = rng.uni() < p.dir; const float drift = frozen ? 0.0f : 1.0f;      // ring movement per sample
        const float avail = (float) std::min (filled, len - 8) - 4.0f;
        float dur = durS * sr * (1 + rng.bi() * rnd * 0.6f);
        const float need = rev ? drift + ratio : std::max (0.0f, ratio - drift);           // ring span a grain consumes
        dur = std::min (dur, 0.9f * (float) len / (1.0f + ratio)); if (need > 0) dur = std::min (dur, std::max (sr * 0.004f, avail / need));
        float p01 = p.pos + rng.bi() * p.jit * 0.5f + (frozen ? 0.18f * valueNoise (t * 0.35, sd + 55) : 0.0f);
        const float lo = rev ? 4.0f : need * dur + 4.0f, hi = rev ? avail - need * dur : avail;
        const float delay = lo + clamp01 (p01) * std::max (0.0f, std::min (hi, sr * 0.8f) - lo);
        g->pos = (double) (w - (int) delay) + (double) len * 4; g->inc = rev ? -ratio : ratio;
        g->age = 0; g->da = 1.0f / std::max (dur, 16.0f); g->dec = 1; g->dk = std::exp (-5.0f * g->da);
        const float pan = std::clamp (rng.bi() * p.spread, -1.0f, 1.0f), a = norm * (1 - rnd * 0.6f * rng.uni()) * (scatter ? 1.4f : 1.0f);
        g->l = a * std::sqrt (1 - pan); g->r = a * std::sqrt (1 + pan);
        g->tex = p.tex * p.tex; g->f.reset(); g->f.set (p.hz * std::exp2 (1.0f + 4.0f * rng.uni() * p.tex), 0.75f, sr); g->on = true; ++active;
    }
    std::vector<float> buf; int mask = 0, w = 0, filled = 0, active = 0, srcNow = -1; float next = 0, fbz = 0, srcGain = 1, ph[6] {}; double t = 0; uint32_t sd = 1;
    Grain gr[Pool]; Rng rng;
};
} // namespace morphos
