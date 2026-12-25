// Validates every factory preset by rendering it, and optionally writes loudness trims and a WAV tour.
//   MorphosPresetTests                 validate
//   MorphosPresetTests --calibrate f   write Source/Presets/FactoryGains.inc
//   MorphosPresetTests --bench         CPU load per scenario
//   MorphosPresetTests --wav dir n     render preset n (-1 = one per category) to WAV
#include "TestKit.h"
#include "../Source/Presets/FactoryBank.inc"
#include <cstring>
#include <map>
#include <set>
static void load (Rig& r, const Preset& p) { r.p = p.values; for (int m = 0; m < 4; ++m) for (int i = 0; i < NumParams; ++i) r.e->setMemory (m, i, p.memory[(size_t) m][(size_t) i]); }
static Rig play (const Preset& p, double hold = 4, double tail = 1.5, double sr = 48000) { Rig r (sr, 512); load (r, p); const bool mono = p.values[VoiceMode] > 0; r.on (48); if (! mono) { r.on (55); r.on (64); } r.run (hold); r.off (48); if (! mono) { r.off (55); r.off (64); } r.run (tail); return r; }
static double loud (const Rig& r) { double best = 0; for (double t = 0; t < 4; t += .4) best = std::max (best, r.rms (t, t + .4)); return best; }
static std::vector<double> print (const Rig& r) {       // coarse spectro-temporal fingerprint: 16 bands x 5 windows, in dB
    std::vector<double> f; for (int w = 0; w < 5; ++w) { auto m = spectrum (r.L.data() + (size_t) (w * 46000), 16384); double b[16] {}; for (size_t i = 4; i < m.size(); ++i) b[std::clamp ((int) (std::log2 (i * 48000. / 16384 / 50) * 1.9), 0, 15)] += m[i] * m[i]; for (double x : b) f.push_back (10 * std::log10 (x + 1e-6)); } double mean = 0; for (double x : f) mean += x; mean /= (double) f.size(); for (double& x : f) x -= mean; return f; }
static void wav (const char* fn, const Rig& r) { FILE* f = std::fopen (fn, "wb"); if (! f) return; auto w4 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto w2 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); }; const auto n = (uint32_t) r.L.size() * 4; std::fwrite ("RIFF", 1, 4, f); w4 (36 + n); std::fwrite ("WAVEfmt ", 1, 8, f); w4 (16); w2 (1); w2 (2); w4 ((uint32_t) r.sr); w4 ((uint32_t) r.sr * 4); w2 (4); w2 (16); std::fwrite ("data", 1, 4, f); w4 (n); for (size_t i = 0; i < r.L.size(); ++i) for (float x : { r.L[i], r.R[i] }) w2 ((uint16_t) (int16_t) (std::clamp (x, -1.f, 1.f) * 32767)); std::fclose (f); }
static void bench() {
    struct S { const char* n; int voices, quality; double sr; std::initializer_list<std::pair<int, float>> s; }; const std::pair<int, float> all[] = { { FltOn, 1 }, { SatOn, 1 }, { ChoOn, 1 }, { DlyOn, 1 }, { ShmOn, 1 }, { RevOn, 1 } };
    const S t[] = { { "init patch, 4 notes", 4, 1, 48000, {} }, { "init patch, 16 voices", 16, 1, 48000, {} }, { "worst case: 16 voices, all engines, unison 7, all FX", 16, 1, 48000, { { MorphX, .5f }, { MorphY, .5f }, { OscUni, 7 }, { OscWave, 2.5f }, { OscHarm, .5f }, { GrnDens, 200 }, { GrnSize, 300 } } }, { "worst case, Eco quality", 16, 0, 48000, { { MorphX, .5f }, { MorphY, .5f }, { OscUni, 7 }, { OscWave, 2.5f }, { OscHarm, .5f }, { GrnDens, 200 }, { GrnSize, 300 } } }, { "16 voices at 96 kHz", 16, 1, 96000, { { MorphX, .5f }, { MorphY, .5f } } } };
    for (auto& s : t) { Rig r (s.sr); r.p = defaults(); r.set (s.s); r.p[Quality] = (float) s.quality; if (s.voices == 16 && s.s.size() > 3) for (auto& a : all) r.p[(size_t) a.first] = a.second; for (int i = 0; i < s.voices; ++i) r.on (36 + i * 3); r.run (.5); const auto a = std::chrono::steady_clock::now(); r.run (4); const double d = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); std::printf ("  %-55s %5.1f %% of one core\n", s.n, d / 4 * 100); }
}
int main (int c, char** v) {
    const auto& bank = factoryPresets(); if (c > 1 && ! std::strcmp (v[1], "--bench")) { bench(); return 0; }
    if (c > 3 && ! std::strcmp (v[1], "--wav")) { const int n = std::atoi (v[3]); std::set<std::string> done; for (size_t i = 0; i < bank.size(); ++i) if (n >= 0 ? (int) i == n : done.insert (bank[i].category).second) { std::string fn = std::string (v[2]) + "/" + bank[i].name + ".wav"; wav (fn.c_str(), play (bank[i], 9, 4)); std::printf ("%s\n", fn.c_str()); } return 0; }
    int bad = 0; auto fail = [&] (const char* what, const std::string& n, double x) { ++bad; std::printf ("FAIL %s: %s (%.2f)\n", what, n.c_str(), x); };
    for (auto* t : { kBases, kMods }) { const size_t n = t == kBases ? std::size (kBases) : std::size (kMods); for (size_t i = 0; i < n; ++i) { auto x = defaults(); std::string e; if (! applyRecipe (t[i].recipe, x, &e)) fail ("recipe", std::string (t[i].id) + " " + e, 0); } } for (auto& b : kBank) { auto x = defaults(); std::string e; if (! applyRecipe (b.extra, x, &e)) fail ("override", std::string (b.name) + " " + e, 0); }
    if (c > 2 && ! std::strcmp (v[1], "--calibrate")) {
        std::vector<float> g; for (auto p : bank) { p.values[PatchGain] = 0; for (auto& m : p.memory) m[PatchGain] = 0; p.values[ClipOn] = 0; g.push_back ((float) std::round (std::clamp (-15.0 - db (loud (play (p))), -24., 24.) * 10) / 10); }
        FILE* f = std::fopen (v[2], "w"); std::fprintf (f, "// Generated by MorphosPresetTests --calibrate: loudness trim per factory preset, in dB\nstatic const float kGains[] = {"); for (size_t i = 0; i < g.size(); ++i) std::fprintf (f, "%s%.1ff,", i % 16 ? " " : "\n    ", g[i]); std::fprintf (f, "\n};\n"); std::fclose (f); return 0; }
    std::map<std::string, int> cats; std::set<std::string> names; std::vector<std::vector<double>> fp; double lo = 99, hi = -99;
    for (auto& p : bank) { ++cats[p.category]; if (! names.insert (p.name).second) fail ("duplicate name", p.name, 0); Rig r = play (p); const double l = db (loud (r)); lo = std::min (lo, l); hi = std::max (hi, l); if (! r.finite()) fail ("not finite", p.name, 0); if (l < -28 || l > -9) fail ("level", p.name, l); if (r.peak() > .9f) fail ("peak", p.name, r.peak()); fp.push_back (print (r)); }
    double nearest = 1e9; std::string pair; int close = 0; for (size_t i = 0; i < fp.size(); ++i) for (size_t j = i + 1; j < fp.size(); ++j) { double d = 0; for (size_t k = 0; k < fp[i].size(); ++k) d += std::pow (fp[i][k] - fp[j][k], 2); d = std::sqrt (d / (double) fp[i].size()); if (d < 2.0) { ++close; fail ("too similar", bank[i].name + " / " + bank[j].name, d); } if (d < nearest) { nearest = d; pair = bank[i].name + " / " + bank[j].name; } }
    std::printf ("%d presets, %d categories, loudness %.1f .. %.1f dB RMS, most similar pair %.1f dB apart (%s)\n", (int) bank.size(), (int) cats.size(), lo, hi, nearest, pair.c_str()); if (bank.size() < 200) fail ("count", "bank", (double) bank.size()); for (auto& x : cats) if (x.second < 20) fail ("category", x.first, x.second);
    std::printf ("%d failures\n", bad); return bad ? 1 : 0;
}
