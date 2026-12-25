#pragma once
#include "../Source/DSP/Voice/Engine.h"
#include "../Source/Presets/Factory.h"
#include <cstdio>
#include <complex>
#include <chrono>
#include <functional>
using namespace morphos;
struct Test { const char* name; std::function<void()> fn; }; inline std::vector<Test>& tests() { static std::vector<Test> t; return t; }
struct Reg { Reg (const char* n, std::function<void()> f) { tests().push_back ({ n, f }); } }; inline int fails = 0;
#define TEST(id, name) static void id(); static Reg reg_##id (name, id); static void id()
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("    FAIL %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

inline std::vector<float> defaults() { std::vector<float> v; for (auto& d : paramDefs()) v.push_back (d.def); return v; }
struct Rig {                                       // renders the engine the way a host would
    std::unique_ptr<MorphosEngine> e = std::make_unique<MorphosEngine>(); std::vector<float> p = defaults(), L, R; double sr; int block; std::vector<MidiEvent> q; Transport tr; bool mono = false;
    Rig (double s = 48000, int b = 256) : sr (s), block (b) { e->prepare (s, b); p[RevOn] = 0; p[MasterVol] = 0; p[ClipOn] = 0; p[MorphCplx] = 0; }
    Rig& set (std::initializer_list<std::pair<int, float>> l) { for (auto& x : l) p[(size_t) x.first] = x.second; return *this; }
    void only (int eng) { for (int i : { (int) OscOn, (int) ResOn, (int) GrnOn, (int) NseOn }) p[(size_t) i] = 0; p[(size_t) (eng == 0 ? OscOn : eng == 1 ? ResOn : eng == 2 ? GrnOn : NseOn)] = 1; p[MorphX] = eng == 1 || eng == 2 ? 1.f : 0.f; p[MorphY] = eng < 2 ? 1.f : 0.f; }
    void midi (int s, int a, int b, int off = 0) { q.push_back ({ off, (uint8_t) s, (uint8_t) a, (uint8_t) b }); } void on (int n, int v = 100, int ch = 0) { midi (0x90 | ch, n, v); } void off (int n, int ch = 0) { midi (0x80 | ch, n, 0); }
    void run (double sec) { int n = (int) (sec * sr); size_t at = L.size(); L.resize (at + (size_t) n); R.resize (at + (size_t) n); while (n > 0) { const int k = std::min (block, n); e->process (p.data(), q.data(), (int) q.size(), tr, L.data() + at, mono ? nullptr : R.data() + at, k); q.clear(); if (tr.playing) tr.beat += tr.bpm / 60 / sr * k; at += (size_t) k; n -= k; } }
    void clear() { L.clear(); R.clear(); }
    double rms (double a = 0, double b = 1e9) const { size_t i = (size_t) (a * sr), z = std::min (L.size(), (size_t) (b * sr)); double s = 0; size_t n = 0; for (; i < z; ++i, ++n) s += L[i] * L[i] + (mono ? 0 : R[i] * R[i]); return std::sqrt (s / std::max<size_t> (1, n) / 2); }
    float peak() const { float m = 0; for (float x : L) m = std::max (m, std::abs (x)); for (float x : R) m = std::max (m, std::abs (x)); return m; }
    bool finite() const { for (float x : L) if (! std::isfinite (x)) return false; for (float x : R) if (! std::isfinite (x)) return false; return true; }
    // Largest second difference: a click detector for smooth material
    float roughness (double a, double b) const { float m = 0; for (size_t i = (size_t) (a * sr) + 2; i < (size_t) (b * sr); ++i) m = std::max (m, std::abs (L[i] - 2 * L[i - 1] + L[i - 2])); return m; }
};
inline double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
inline std::vector<double> spectrum (const float* x, int N) {       // Blackman-Harris magnitude
    std::vector<std::complex<double>> a ((size_t) N); for (int i = 0; i < N; ++i) { const double t = 6.283185307179586 * i / N; a[(size_t) i] = x[i] * (0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t)); }
    for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[(size_t) i], a[(size_t) j]); }
    for (int l = 2; l <= N; l <<= 1) { const std::complex<double> w = std::polar (1.0, -6.283185307179586 / l); for (int i = 0; i < N; i += l) { std::complex<double> c = 1; for (int k = 0; k < l / 2; ++k) { auto u = a[(size_t) (i + k)], v = a[(size_t) (i + k + l / 2)] * c; a[(size_t) (i + k)] = u + v; a[(size_t) (i + k + l / 2)] = u - v; c *= w; } } }
    std::vector<double> m ((size_t) N / 2); for (int i = 0; i < N / 2; ++i) m[(size_t) i] = std::abs (a[(size_t) i]); return m;
}
inline double peakHz (const std::vector<float>& x, size_t at, int N, double sr, double lo = 20) { if (at + (size_t) N > x.size()) { ++fails; std::printf ("    FAIL analysis window exceeds the recording\n"); return 0; } auto m = spectrum (x.data() + at, N); size_t b = std::max<size_t> (2, (size_t) (lo * N / sr)); for (size_t i = b; i + 1 < m.size(); ++i) if (m[i] > m[b]) b = i; const double a = std::log (m[b - 1] + 1e-20), c = std::log (m[b] + 1e-20), d = std::log (m[b + 1] + 1e-20); return ((double) b + 0.5 * (a - d) / (a - 2 * c + d)) * sr / N; }
