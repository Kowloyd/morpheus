// Small, dependency-free DSP helpers. Everything here is real-time safe.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>
#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

namespace morphos {
constexpr float kPi = 3.14159265358979f;
constexpr int kChunk = 32;                     // control-rate segment, in samples

inline float clamp01 (float v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : v; }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
// Branch-free floor for phase arithmetic: a plain SSE2/NEON conversion instead of a library call
inline float ffloor (float x) { const float t = (float) (int) x; return t - (t > x ? 1.0f : 0.0f); }
inline float wrap01 (float p) { return p - ffloor (p); }
inline float dbToGain (float db) { return std::exp (db * 0.11512925465f); }

// sin(2*pi*p) for any p, error < 2e-5 (about -94 dB)
inline float sin2pi (float p) {
    p -= ffloor (p + 0.5f);                          // -0.5 .. 0.5
    if (p > 0.25f) p = 0.5f - p; else if (p < -0.25f) p = -0.5f - p;
    const float x = p * 6.28318530718f, x2 = x * x;
    return x * (1.0f + x2 * (-0.16666667f + x2 * (0.0083333310f + x2 * (-0.00019840874f + x2 * 2.7525562e-6f))));
}
inline float softClip (float x) { x = std::clamp (x, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }

struct Rng {                                   // xorshift: deterministic for a given seed
    uint32_t s = 0x9E3779B9u;
    void seed (uint32_t v) { s = v * 2654435761u ^ 0x9E3779B9u; if (! s) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi()  { return uni() * 2.0f - 1.0f; }
};
inline float hash11 (uint32_t n) { Rng r; r.seed (n); return r.bi(); }
// Smooth bounded 1-D value noise in -1..1
inline float valueNoise (double x, uint32_t seed) {
    double f = (double) (int64_t) x; if (f > x) f -= 1; float t = (float) (x - f); auto i = (uint32_t) (int64_t) f;
    t = t * t * t * (t * (t * 6 - 15) + 10);
    return lerp (hash11 (i * 7919u + seed), hash11 ((i + 1u) * 7919u + seed), t);
}

struct OnePole { float z = 0;
    float lp (float x, float k) { return z += k * (x - z); }
    static float coef (float hz, float sr) { return 1.0f - std::exp (-2.0f * kPi * std::min (hz, sr * 0.49f) / sr); }
};

// Topology-preserving state-variable filter: stable under fast modulation
struct Svf {
    float s1 = 0, s2 = 0, g = 0.1f, k = 1, a1 = 1, a2 = 0, a3 = 0; float lp = 0, bp = 0, hp = 0;
    void set (float hz, float res, float sr) {
        g = std::tan (kPi * std::clamp (hz, 10.0f, sr * 0.47f) / sr); k = 2.0f - 1.92f * clamp01 (res);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void tick (float x) {
        float v3 = x - s2; bp = a1 * s1 + a2 * v3; lp = s2 + a2 * s1 + a3 * v3; hp = x - k * bp - lp;
        s1 = 2 * bp - s1; s2 = 2 * lp - s2;
    }
    void reset() { s1 = s2 = 0; }
};

// 2:1 decimator / interpolator, 12th-order polyphase IIR half-band
struct HalfBand {
    static constexpr int N = 6;
    float ax[N + 1] {}, bx[N + 1] {};
    static float run (float* st, const float* c, float x) {      // st[i] = previous input of stage i
        for (int i = 0; i < N; ++i) { float y = st[i] + c[i] * (x - st[i + 1]); st[i] = x; x = y; }
        st[N] = x; return x;
    }
    static const float* ca() { static constexpr float c[N] = { 0.036681502f, 0.274631759f, 0.561098970f, 0.769741834f, 0.892260818f, 0.962094548f }; return c; }
    static const float* cb() { static constexpr float c[N] = { 0.136547625f, 0.423138617f, 0.677540050f, 0.839889625f, 0.931541960f, 0.987816371f }; return c; }
    float down (float older, float newer) { return 0.5f * (run (ax, ca(), newer) + run (bx, cb(), older)); }
    void up (float x, float& first, float& second) { first = run (ax, ca(), x); second = run (bx, cb(), x); }
    void reset() { std::fill (ax, ax + N + 1, 0.0f); std::fill (bx, bx + N + 1, 0.0f); }
};

// Power-of-two delay line; memory is allocated in prepare() only
struct DelayLine {
    std::vector<float> b; int w = 0, mask = 0;
    void prepare (int maxSamples) { int n = 1; while (n < maxSamples + 8) n <<= 1; b.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void push (float x) { w = (w + 1) & mask; b[(size_t) w] = x; }
    float at (int d) const { return b[(size_t) ((w - d) & mask)]; }
    float read (float d) const { d = std::clamp (d, 0.0f, (float) mask - 3); int i = (int) d; float f = d - (float) i; return lerp (at (i), at (i + 1), f); }
};

struct Adsr {
    enum Stage { Idle, Attack, Decay, Release } st = Idle; float v = 0;
    void on (bool reset) { if (reset) v = 0; st = Attack; }
    void off() { if (st != Idle) st = Release; }
    // Advances n samples; returns the new level.
    float run (float a, float d, float s, float r, float sr, int n) {
        const float t = (float) n / sr;
        switch (st) {
            case Attack:  v += t / std::max (a, 0.0005f); if (v >= 1) { v = 1; st = Decay; } break;
            case Decay:   v = s + (v - s) * std::exp (-4.6f * t / std::max (d, 0.002f)); break;
            case Release: v *= std::exp (-6.9f * t / std::max (r, 0.002f)); if (v < 1e-4f) { v = 0; st = Idle; } break;
            default: v = 0;
        }
        return v;
    }
};

struct ScopedNoDenormals {
#if defined(__SSE__) || defined(_M_X64)
    unsigned old = _mm_getcsr();
    ScopedNoDenormals()  { _mm_setcsr (old | 0x8040); }
    ~ScopedNoDenormals() { _mm_setcsr (old); }
#elif defined(__aarch64__) && ! defined(_MSC_VER)
    uint64_t old = 0;
    ScopedNoDenormals()  { asm volatile ("mrs %0, fpcr" : "=r" (old)); uint64_t n = old | (1ull << 24); asm volatile ("msr fpcr, %0" : : "r" (n)); }
    ~ScopedNoDenormals() { asm volatile ("msr fpcr, %0" : : "r" (old)); }
#endif
};
} // namespace morphos
