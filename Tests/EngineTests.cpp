#include "TestKit.h"
#include <cstring>
#include <cstdlib>
#include <new>
static thread_local bool guardOn = false; static int allocations = 0;
void* operator new (size_t n) { if (guardOn) ++allocations; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (guardOn) ++allocations; std::free (p); }
void operator delete (void* p, size_t) noexcept { if (guardOn) ++allocations; std::free (p); }

TEST (params, "Parameters: unique stable IDs, valid defaults") {
    auto& d = paramDefs(); CHECK ((int) d.size() == NumParams, "%d", (int) d.size()); std::vector<std::string> ids; for (auto& p : d) { ids.push_back (p.id); CHECK (p.def >= p.min && p.def <= p.max && p.min < p.max, "%s", p.id.c_str()); CHECK (p.centre == 0 || (p.centre > p.min && p.centre < p.max), "%s", p.id.c_str()); if (p.kind == Kind::Choice) CHECK ((int) p.choices.size() == (int) p.max + 1, "%s", p.id.c_str()); }
    std::sort (ids.begin(), ids.end()); CHECK (std::adjacent_find (ids.begin(), ids.end()) == ids.end(), "duplicate"); CHECK (d[stepParam (15, StDepth)].id == "seq_s16_md", "%s", d[stepParam (15, StDepth)].id.c_str());
}
TEST (oscPitch, "Oscillator: pitch accuracy") {
    for (double sr : { 44100., 48000., 96000., 192000. }) for (int note : { 33, 57, 69, 93 }) { Rig r (sr); r.only (0); r.set ({ { OscWave, 2 }, { OscUni, 1 }, { OscSub, 0 }, { OscCut, 20000 }, { OscEnv, 0 } }); r.on (note); r.run (1.8); const double f = 440 * std::pow (2., (note - 69) / 12.), got = peakHz (r.L, (size_t) (sr * .2), sr > 90000 ? 131072 : 65536, sr); CHECK (std::abs (1200 * std::log2 (got / f)) < 1.0, "sr %.0f note %d: %.3f vs %.3f", sr, note, got, f); }
}
TEST (oscAlias, "Oscillator: aliasing below -60 dB at 2.1 kHz (every waveform)") {
    for (int w = 0; w <= 6; ++w) { Rig r; r.only (0); r.set ({ { OscWave, (float) w }, { OscUni, 1 }, { OscSub, 0 }, { OscCut, 20000 }, { OscEnv, 0 }, { OscShape, w >= 5 ? .5f : 0.f } }); r.on (96); r.run (1.6); const int N = 65536; auto m = spectrum (r.L.data() + 9600, N); const double f = 2093.0045, top = *std::max_element (m.begin(), m.end()); double bad = 0; for (int i = 40; i < N / 2 * 0.75; ++i) { const double hz = i * 48000. / N, h = std::round (hz / f); if (std::abs (hz - h * f) > 12) bad = std::max (bad, m[(size_t) i]); } std::printf ("    %-10s worst alias %.1f dB\n", kWaveNames[w], db (bad / top)); CHECK (db (bad / top) < -60, "wave %d %.1f", w, db (bad / top)); }
}
TEST (halfband, "Half-band filter: stop-band rejection above 80 dB") {
    HalfBand h; double e = 0; for (int i = 0; i < 20000; ++i) { const float a = std::sin (2 * kPi * 0.33f * (float) (2 * i % 100)), b = std::sin (2 * kPi * 0.33f * (float) ((2 * i + 1) % 100)); const float y = h.down (a, b); if (i > 2000) e += y * y; } CHECK (db (std::sqrt (e / 18000)) < -80, "%.1f", db (std::sqrt (e / 18000)));
}
TEST (resStable, "Resonator: stable for all materials, modes and extremes; tuned mode on pitch") {
    for (int m = 0; m <= 7; ++m) for (int mode = 0; mode < 3; ++mode) for (int note : { 24, 60, 108 }) { Rig r; r.only (1); r.set ({ { ResMat, (float) m }, { ResMode, (float) mode }, { ResDecay, 20 }, { ResReso, 1 }, { ResDamp, 0 }, { ResExc, 1 }, { ResDens, 1 }, { ResInh, 1 } }); r.on (note, 127); r.run (2); CHECK (r.finite() && r.peak() < 3.5f && r.rms() > 1e-4, "mat %d mode %d note %d peak %.2f rms %.5f", m, mode, note, r.peak(), r.rms()); }
    Rig r; r.only (1); r.set ({ { ResMat, 4 }, { ResMode, 0 }, { ResExc, 0 }, { ResInh, 0 } }); r.on (57); r.run (1.6); const double f = peakHz (r.L, 4800, 65536, 48000, 150); const double h = std::round (f / 220); CHECK (h >= 1 && std::abs (1200 * std::log2 (f / (h * 220))) < 6, "%.2f", f);
}
TEST (resMorph, "Resonator: glass to metal under a ringing note without clicks") {
    Rig r (48000, 64); r.only (1); r.set ({ { ResMat, 1 }, { ResExc, 0 }, { ResDecay, 12 }, { ResBright, .3f } }); r.on (60); r.run (.5); const float before = r.roughness (.2, .5); for (int i = 0; i < 750; ++i) { r.p[ResMat] = 1 - (float) i / 750; r.run (.001334); } CHECK (r.roughness (.5, 1.4) < before * 2.0f, "%.5f vs %.5f", r.roughness (.5, 1.4), before); CHECK (r.rms (1.2, 1.4) > 1e-4, "silent");
}
TEST (grain, "Granular: works alone, bounded pool, every mode and source") {
    for (int src = 0; src <= 4; ++src) for (int mode = 0; mode < 4; ++mode) { Rig r; r.only (2); r.set ({ { GrnSrc, (float) src }, { GrnMode, (float) mode }, { AmpA, .001f } }); r.on (60); r.run (1.5); CHECK (r.rms (.8, 1.5) > 3e-4 && r.peak() < 3, "src %d mode %d rms %.5f", src, mode, r.rms (.8, 1.5)); }
    Rig r; r.only (2); r.set ({ { GrnDens, 200 }, { GrnSize, 500 }, { GrnRand, 1 }, { Texture, 1 }, { XDens, 1 } }); int mx = 0; for (int i = 0; i < 16; ++i) r.on (40 + i * 3); for (int i = 0; i < 200; ++i) { r.run (.01); mx = std::max (mx, r.e->activeGrains()); } CHECK (mx <= 256 && mx > 50, "%d", mx); CHECK (r.finite(), "nan"); std::printf ("    peak grain count %d (limit 256)\n", mx);
}
TEST (determinism, "Granular and noise: same seed renders identically, new seed differs") {
    auto go = [] (float seed) { Rig r; r.set ({ { GrnSeed, seed }, { MorphX, .6f }, { MorphY, .2f }, { GrnRand, .8f } }); r.on (60); r.run (1); return r.L; }; auto a = go (3), b = go (3), c = go (4); CHECK (a == b, "not repeatable"); CHECK (a != c, "seed has no effect");
}
TEST (noise, "Noise: nine types sound, spectra differ, no DC") {
    std::vector<double> cent; for (int t = 0; t < 9; ++t) { Rig r; r.only (3); r.set ({ { NseType, (float) t }, { NseCut, 18000 }, { NseRes, 0 }, { NseMod, 0 }, { NseTurb, 0 } }); r.on (60); r.run (3); double mean = 0; for (float x : r.L) mean += x; mean /= (double) r.L.size(); CHECK (r.rms() > 1e-3 && r.peak() < 2, "type %d rms %.4f", t, r.rms()); CHECK (std::abs (mean) < 0.01, "dc %.4f", mean); auto m = spectrum (r.L.data() + 48000, 65536); double a = 0, b = 0; for (size_t i = 5; i < m.size(); ++i) { a += (double) i * m[i] * m[i]; b += m[i] * m[i]; } cent.push_back (a / b * 48000 / 65536); } CHECK (cent[0] > cent[1] && cent[1] > cent[2], "white %.0f pink %.0f brown %.0f", cent[0], cent[1], cent[2]);
}
TEST (weights, "Source Morph: equal power, continuous, corners isolate engines") {
    for (float c : { 0.f, .5f, 1.f }) { float prev[4] {}; bool first = true; for (int i = 0; i <= 400; ++i) { const float a = (float) i / 400; float w[4]; sourceWeights (a, .5f + .5f * sin2pi (a), c, w); double p = 0; for (int e = 0; e < 4; ++e) { p += w[e] * w[e]; if (! first) CHECK (std::abs (w[e] - prev[e]) < .09f, "jump %.3f", w[e] - prev[e]); prev[e] = w[e]; } first = false; CHECK (std::abs (p - 1) < 1e-4, "power %.4f", p); } }
    const float cx[4] = { 0, 1, 1, 0 }, cy[4] = { 1, 1, 0, 0 }; for (int e = 0; e < 4; ++e) { float w[4]; sourceWeights (cx[e], cy[e], .5f, w); CHECK (w[e] > .999f, "corner %d", e); }
}
TEST (morphContinuity, "Morph: full pad sweep on a held note has no level holes, clicks or NaN") {
    Rig r (48000, 64); r.set ({ { OscCut, 1200 }, { NseCut, 1200 }, { ResExc, .5f }, { ResBright, .3f }, { AmpS, 1 } }); r.on (48); r.run (1); std::vector<double> lv; for (int i = 0; i < 1500; ++i) { const float a = (float) i / 1500; r.p[MorphX] = .5f + .5f * sin2pi (a); r.p[MorphY] = .5f + .5f * sin2pi (a + .25f); r.p[Timbre] = a; r.p[Texture] = .5f + .5f * sin2pi (a * 2); r.p[Dynamics] = a; r.run (.004); } for (double t = 1.2; t < 6.8; t += .1) lv.push_back (db (r.rms (t, t + .1))); const auto [lo, hi] = std::minmax_element (lv.begin(), lv.end()); std::printf ("    level %.1f .. %.1f dB over the sweep\n", *lo, *hi); CHECK (*hi - *lo < 18, "range %.1f", *hi - *lo); CHECK (r.finite(), "nan"); CHECK (r.roughness (1, 6.9) < .25f, "click %.3f", r.roughness (1, 6.9));
}
TEST (layers, "Morph: every layer and control audibly changes the sound; depth 0 removes it") {
    auto render = [] (std::initializer_list<std::pair<int, float>> s) { Rig r; r.set ({ { MorphX, .55f }, { MorphY, .5f }, { ResExc, .4f } }); r.set (s); r.on (57); r.run (1); r.off (57); r.run (1); return r; };
    auto diff = [] (const Rig& a, const Rig& b) { double d = 0, s = 0; for (size_t i = 0; i < a.L.size(); ++i) { d += (a.L[i] - b.L[i]) * (a.L[i] - b.L[i]); s += a.L[i] * a.L[i]; } return std::sqrt (d / s); };
    auto ref = render ({}); CHECK (diff (ref, render ({})) < 1e-6, "not repeatable");
    const std::pair<const char*, std::pair<int, float>> t[] = { { "timbre", { Timbre, 1.f } }, { "texture", { Texture, 1.f } }, { "dynamics", { Dynamics, 1.f } }, { "character", { MorphChar, 1.f } }, { "complexity", { MorphCplx, 1.f } }, { "x", { MorphX, .1f } }, { "coupling", { MorphCouple, 1.f } }, { "depth", { MorphDepth, .2f } } }; for (auto& x : t) CHECK (diff (ref, render ({ x.second })) > .05, "%s %.3f", x.first, diff (ref, render ({ x.second })));
    auto z = render ({ { MorphDepth, 0.f } }); CHECK (diff (z, render ({ { MorphDepth, 0.f }, { Timbre, 1.f }, { Texture, 1.f }, { Dynamics, 1.f }, { MorphCplx, 1.f }, { MorphX, 0.f } })) < 1e-4, "depth 0 leaks");
}
TEST (motionT, "Motion: four modes move, stay bounded and drive the pad") {
    for (int m = 0; m < 4; ++m) { Rig r (48000, 128); r.set ({ { M1Mode, (float) m }, { M1Depth, 1 }, { M1Speed, 1 }, { M1Smooth, .1f }, { MorphX, .5f }, { MorphY, .5f } }); r.on (60); float lo = 1, hi = 0; for (int i = 0; i < 400; ++i) { r.run (.01); lo = std::min (lo, r.e->tele.x.load()); hi = std::max (hi, r.e->tele.x.load()); } CHECK (hi - lo > .4f && lo >= 0 && hi <= 1, "mode %d %.2f..%.2f", m, lo, hi); }
}
TEST (memory, "Morph Memory: endpoints match stored states, travel is continuous") {
    Rig r (48000, 64); auto A = r.p, B = r.p; A[MorphX] = 0; A[MorphY] = 1; A[OscCut] = 400; A[ResDecay] = 1; B[MorphX] = 1; B[MorphY] = 1; B[OscCut] = 6400; B[ResDecay] = 9; B[ResExc] = .5f; for (int i = 0; i < NumParams; ++i) { r.e->setMemory (0, i, A[(size_t) i]); r.e->setMemory (1, i, B[(size_t) i]); }
    r.set ({ { MemBlend, 1 }, { MemPos, 0 }, { MorphX, .5f } }); r.on (48); r.run (.5); CHECK (r.e->tele.weight[0].load() > .99f, "A %.3f", r.e->tele.weight[0].load()); for (int i = 0; i < 750; ++i) { r.p[MemPos] = (float) i / 749; r.run (.002); } r.run (.3); CHECK (r.e->tele.weight[1].load() > .99f, "B %.3f", r.e->tele.weight[1].load()); CHECK (r.roughness (.3, 2.2) < .2f, "click %.3f", r.roughness (.3, 2.2));
}
TEST (voicesT, "Voices: 16-voice limit, stealing, release, no stuck notes") {
    Rig r; r.set ({ { AmpR, .1f }, { ResDecay, .5f } }); for (int i = 0; i < 30; ++i) { r.on (36 + i); r.run (.02); } CHECK (r.e->activeVoices() == 16, "%d", r.e->activeVoices()); for (int i = 0; i < 30; ++i) r.off (36 + i); r.run (4); CHECK (r.e->activeVoices() == 0, "stuck %d", r.e->activeVoices()); CHECK (r.finite(), "nan");
    Rig s (48000, 64); s.only (0); s.set ({ { VoiceMax, 1 }, { OscWave, 0 }, { OscUni, 1 }, { AmpA, .01f } }); s.on (45); s.run (.5); const float ref = s.roughness (.2, .5); s.on (48); s.run (.3); CHECK (s.roughness (.5, .8) < ref + .012f, "steal click %.4f / %.4f", s.roughness (.5, .8), ref);
}
TEST (tails, "Voices: resonator tail outlives the amp envelope") {
    Rig r; r.only (1); r.set ({ { ResDecay, 10 }, { ResDamp, 0 }, { ResMat, 1 }, { AmpR, 2 }, { ResExc, 0 } }); r.on (60); r.run (.1); r.off (60); r.run (1.2); CHECK (r.rms (.6, 1.) > 1e-4, "%.6f", r.rms (.6, 1.)); r.run (12); CHECK (r.e->activeVoices() == 0, "voice never ends");
}
TEST (monoT, "Voices: mono legato, note priority, glide, unison, sustain pedal") {
    auto hz = [] (Rig& r, double t) { return peakHz (r.L, (size_t) (t * 48000), 16384, 48000); }; auto rig = [] { Rig r; r.only (0); r.set ({ { OscWave, 0 }, { OscUni, 1 }, { OscSub, 0 }, { VoiceMode, 1 } }); return r; };
    { Rig r = rig(); r.on (57); r.run (.5); r.on (69); r.run (.5); r.off (69); r.run (.5); CHECK (r.e->activeVoices() == 1, "%d", r.e->activeVoices()); CHECK (std::abs (hz (r, .6) - 440) < 2 && std::abs (hz (r, 1.1) - 220) < 2, "%.1f %.1f", hz (r, .6), hz (r, 1.1)); }
    { Rig r = rig(); r.p[Priority] = 1; r.on (57); r.run (.3); r.on (69); r.run (.6); CHECK (std::abs (hz (r, .5) - 220) < 2, "low prio %.1f", hz (r, .5)); }
    { Rig r = rig(); r.p[Glide] = 1; r.on (45); r.run (.4); r.on (69); r.run (2); const double a = hz (r, .45), b = hz (r, 1.9); CHECK (a > 115 && a < 400 && std::abs (b - 440) < 4, "glide %.1f %.1f", a, b); }
    { Rig r = rig(); r.set ({ { VoiceMode, 2 }, { VoiceUni, 5 } }); r.on (60); r.run (.2); CHECK (r.e->activeVoices() == 5, "%d", r.e->activeVoices()); r.off (60); r.run (3); CHECK (r.e->activeVoices() == 0, "stuck"); }
    { Rig r; r.set ({ { AmpR, .05f }, { ResDecay, .2f } }); r.midi (0xB0, 64, 127); r.on (60); r.run (.1); r.off (60); r.run (1); CHECK (r.e->activeVoices() == 1 && r.rms (.8, 1.1) > 1e-3, "pedal"); r.midi (0xB0, 64, 0); r.run (3); CHECK (r.e->activeVoices() == 0, "pedal release"); }
}
TEST (midiT, "MIDI: sample-accurate note start, pitch bend, velocity, all-notes-off") {
    { Rig r (48000, 512); r.only (0); r.set ({ { AmpA, .001f }, { OscWave, 3 } }); r.midi (0x90, 60, 127, 300); r.run (.02); size_t i = 0; while (i < r.L.size() && std::abs (r.L[i]) < 1e-5f) ++i; CHECK (i >= 300 && i < 330, "%d", (int) i); }
    { Rig r; r.only (0); r.set ({ { OscWave, 0 }, { OscUni, 1 }, { OscSub, 0 } }); r.midi (0xE0, 127, 127); r.on (69); r.run (1); const double f = peakHz (r.L, 9600, 32768, 48000); CHECK (std::abs (f - 493.88) < 1, "%.2f", f); }
    { Rig a, b; a.on (60, 30); b.on (60, 127); a.run (.5); b.run (.5); CHECK (db (b.rms() / a.rms()) > 6, "%.1f", db (b.rms() / a.rms())); }
    { Rig r; r.set ({ { AmpR, .05f }, { ResDecay, .2f } }); for (int i = 0; i < 8; ++i) r.on (50 + i); r.run (.2); r.midi (0xB0, 123, 0); r.run (3); CHECK (r.e->activeVoices() == 0, "%d", r.e->activeVoices()); }
}
TEST (mpe, "MPE: per-note bend, pressure and timbre stay independent, both zones") {
    for (int zone = 0; zone < 2; ++zone) { const int c1 = zone ? 14 : 1, c2 = zone ? 13 : 2; Rig r; r.set ({ { MpeOn, 1 }, { MpeZone, (float) zone } }); r.on (60, 100, c1); r.on (64, 100, c2); r.midi (0xE0 | c1, 0, 96); r.midi (0xD0 | c2, 100, 0); r.midi (0xB0 | c1, 74, 90); r.run (.1); const Voice *a = nullptr, *b = nullptr; for (int i = 0; i < 16; ++i) { auto& v = r.e->voice (i); if (v.isActive && v.note == 60) a = &v; if (v.isActive && v.note == 64) b = &v; } CHECK (a && b, "voices"); if (a && b) { CHECK (std::abs (a->bend - 24) < .1f && b->bend == 0, "bend %.2f %.2f", a->bend, b->bend); CHECK (a->press == 0 && b->press > .7f, "press"); CHECK (a->timbre > .7f && b->timbre == 0, "timbre"); } }
}
TEST (matrix, "Modulation: every destination responds, LFO shapes are bounded") {
    for (int d = 1; d < NumModDst; ++d) { auto go = [d] (float amt) { Rig r; r.set ({ { MorphX, .5f }, { MorphY, .5f }, { Timbre, .3f }, { Texture, .3f }, { Dynamics, .3f }, { MorphDepth, .7f }, { ResExc, .4f }, { FltOn, 1 }, { FltCut, 1500 }, { SatOn, 1 }, { ChoOn, 1 }, { DlyOn, 1 }, { DlySync, 0 }, { DlyTime, 60 }, { ShmOn, 1 }, { RevOn, 1 }, { MemBlend, d == MdMemory ? 1.f : 0.f } }); if (d == MdMemory) for (int i = 0; i < NumParams; ++i) for (int s = 1; s < 4; ++s) r.e->setMemory (s, i, i == OscCut ? 300.f : i == MorphX ? .9f : r.p[(size_t) i]); r.p[(size_t) mtxParam (3, MxSrc)] = MsLfo1; r.p[(size_t) mtxParam (3, MxDst)] = (float) d; r.p[(size_t) mtxParam (3, MxAmt)] = amt; r.p[L1Rate] = 3; r.on (60); r.run (.6); return r; }; auto a = go (0), b = go (.6f); double x = 0, s = 0; for (size_t i = 0; i < a.L.size(); ++i) { x += std::pow (a.L[i] - b.L[i], 2); s += std::pow (a.L[i], 2); } CHECK (std::sqrt (x / s) > .003, "dest %d %s: %.4f", d, paramText (mtxParam (0, MxDst), (float) d).c_str(), std::sqrt (x / s)); CHECK (b.finite(), "nan"); }
    Lfo l; for (int w = 0; w < 7; ++w) { float lo = 9, hi = -9; for (int i = 0; i < 9000; ++i) { const float v = l.run (w, 3, 0, .001f, 5); lo = std::min (lo, v); hi = std::max (hi, v); } CHECK (lo >= -1.001f && hi <= 1.001f && hi - lo > 1, "lfo %d %.2f %.2f", w, lo, hi); }
}
static std::vector<double> onsets (const Rig& r, float th = .02f) { std::vector<double> o; bool on = false; int q = 0; for (size_t i = 0; i < r.L.size(); ++i) { if (std::abs (r.L[i]) > th) { if (! on) o.push_back ((double) i / r.sr); on = true; q = 0; } else if (on && ++q > 300) on = false; } return o; }
TEST (seqT, "Sequencer: timing locked to host tempo, swing, ratchet, pattern length") {
    auto rig = [] { Rig r (48000, 333); r.only (0); r.set ({ { AmpA, .001f }, { AmpR, .005f }, { OscWave, 3 }, { OscUni, 1 }, { OscCut, 20000 }, { SeqOn, 1 }, { SeqRate, 4 } }); for (int s = 0; s < 16; ++s) r.p[(size_t) stepParam (s, StGate)] = .3f; r.tr = { 140, 0, true }; return r; };
    { Rig r = rig(); r.on (60); r.run (4); auto o = onsets (r); CHECK (o.size() >= 36, "%d steps", (int) o.size()); double worst = 0; const double st = 60. / 140 / 4; for (size_t i = 0; i < o.size(); ++i) { const double j = std::abs (o[i] - o[0] - (double) i * st); if (j > .0008) std::printf ("    step %d off by %.3f ms\n", (int) i, j * 1000); worst = std::max (worst, j); } std::printf ("    worst step jitter %.3f ms\n", worst * 1000); CHECK (worst < .0008, "%.5f", worst); }
    { Rig r = rig(); r.p[SeqSwing] = 1; r.on (60); r.run (1); auto o = onsets (r); CHECK (o.size() > 3 && (o[1] - o[0]) > 1.3 * (o[2] - o[1]), "swing"); }
    { Rig r = rig(); r.p[(size_t) stepParam (0, StRatchet)] = 4; r.p[SeqLen] = 4; r.p[(size_t) stepParam (1, StOn)] = 0; r.on (60); r.run (.42); auto o = onsets (r); CHECK (o.size() == 6, "%d", (int) o.size()); }
    { Rig r; r.set ({ { SeqMorph, 1 }, { SeqRate, 8 }, { MorphSmooth, .005f }, { (int) stepParam (0, StX), 0.f }, { (int) stepParam (1, StX), 1.f } }); r.tr = { 120, 0, true }; r.on (60); r.run (.4); const float a = r.e->tele.x.load(); r.run (.5); const float b = r.e->tele.x.load(); CHECK (a < .05f && b > .95f && r.e->activeVoices() == 1, "morph lane %.2f %.2f", a, b); }
    StepSequencer q; for (int d = 0; d < 4; ++d) for (int len = 1; len <= 16; ++len) for (int64_t i = 0; i < 50; ++i) { const int x = q.indexFor (i, d, len); CHECK (x >= 0 && x < len, "index"); }
}
TEST (arpT, "Arpeggiator: six modes, octaves, hold, free run, clean stop") {
    for (int m = 0; m < 6; ++m) { Rig r; r.set ({ { ArpOn, 1 }, { ArpMode, (float) m }, { ArpOct, 2 }, { AmpR, .02f }, { ResDecay, .2f } }); r.on (60); r.on (64); r.on (67); std::vector<int> seen (128, 0); for (int i = 0; i < 200; ++i) { r.run (.01); for (int v = 0; v < 16; ++v) if (r.e->voice (v).isActive && r.e->voice (v).held) seen[(size_t) r.e->voice (v).note] = 1; } int n = 0; for (int x : seen) n += x; CHECK (n == 6, "mode %d saw %d notes", m, n); r.off (60); r.off (64); r.off (67); r.run (3); CHECK (r.e->activeVoices() == 0, "stuck %d", r.e->activeVoices()); }
    Rig r; r.set ({ { ArpOn, 1 }, { ArpHold, 1 }, { AmpR, .02f }, { ResDecay, .2f } }); r.on (60); r.run (.1); r.off (60); r.run (1); r.clear(); r.run (.5); CHECK (r.rms() > 1e-3, "hold"); r.p[ArpHold] = 0; r.run (3); CHECK (r.e->activeVoices() == 0, "hold release");
}
TEST (fx, "Effects: each module changes the sound, stays bounded at extremes, tail decays") {
    const int sw[6] = { FltOn, SatOn, ChoOn, DlyOn, ShmOn, RevOn }; auto dry = [] { Rig r; r.on (57); r.run (1); return r.L; }(); for (int k = 0; k < 6; ++k) for (double sr : { 44100., 192000. }) { Rig r (sr); r.p[(size_t) sw[k]] = 1; r.p[FltCut] = 500; r.on (57); r.run (1); if (sr == 44100.) { Rig z (sr); z.on (57); z.run (1); double d = 0; for (size_t i = 0; i < z.L.size(); ++i) d = std::max (d, (double) std::abs (z.L[i] - r.L[i])); CHECK (d > .01, "fx %d %.4f", k, d); } r.off (57); r.set ({ { FltRes, 1 }, { FltDrive, 1 }, { SatDrive, 1 }, { ChoFb, .9f }, { DlyFb, .95f }, { ShmFb, .95f }, { ShmDecay, 20 }, { RevDecay, 30 }, { RevDiff, 1 }, { FltMix, 1 }, { DlyMix, 1 }, { ShmMix, 1 }, { RevMix, 1 }, { SatMix, 1 }, { ChoMix, 1 } }); r.on (45, 127); r.on (52, 127); r.run (6); CHECK (r.finite() && r.peak() < 12, "fx %d sr %.0f peak %.2f", k, sr, r.peak()); }
    for (int mode = 0; mode < 4; ++mode) { Rig r; r.set ({ { SatOn, 1 }, { SatMode, (float) mode }, { SatDrive, 1 } }); r.on (57); r.run (.5); CHECK (r.finite() && r.rms() > .005 && r.peak() < 3, "sat %d", mode); }
    Rig r; r.set ({ { RevOn, 1 }, { RevDecay, 1 }, { RevMix, 1 }, { AmpR, .01f }, { ResDecay, .1f } }); r.on (60); r.run (.3); r.off (60); r.run (4); CHECK (db (r.rms (3.8, 4.2) / r.rms (.1, .3)) < -50, "%.1f", db (r.rms (3.8, 4.2) / r.rms (.1, .3)));
}
TEST (mixer, "Mixer: pan, mute, solo, send, mono output, clip protection") {
    auto go = [] (std::initializer_list<std::pair<int, float>> s, bool mono = false) { Rig r; r.mono = mono; r.set ({ { MorphX, .5f }, { MorphY, .9f } }); r.set (s); r.on (57); r.run (.6); return r; };
    { Rig r = go ({ { chanParam (0, ChPan), -1.f }, { chanParam (0, ChSolo), 1.f } }); double l = 0, q = 0; for (size_t i = 9600; i < r.L.size(); ++i) { l += r.L[i] * r.L[i]; q += r.R[i] * r.R[i]; } CHECK (l > 100 * q, "pan"); }
    { Rig r = go ({ { chanParam (0, ChMute), 1.f }, { chanParam (1, ChMute), 1.f }, { chanParam (2, ChMute), 1.f }, { chanParam (3, ChMute), 1.f } }); CHECK (r.rms (.3, .6) < 1e-5, "mute"); }
    { Rig a = go ({ { RevOn, 1 }, { RevMix, 1 } }), b = go ({ { RevOn, 1 }, { RevMix, 1 }, { chanParam (0, ChSend), 0.f }, { chanParam (1, ChSend), 0.f }, { chanParam (2, ChSend), 0.f }, { chanParam (3, ChSend), 0.f } }), c = go ({}); double d = 0, e = 0; for (size_t i = 24000; i < c.L.size(); ++i) { d += std::pow (b.L[i] - c.L[i], 2); e += std::pow (a.L[i] - c.L[i], 2); } CHECK (d < e * .001, "send %.5f %.5f", d, e); }
    { Rig r = go ({}, true); CHECK (r.rms() > .003 && r.finite(), "mono"); }
    { Rig r; r.set ({ { ClipOn, 1 }, { MasterVol, 6 }, { PatchGain, 24 } }); for (int i = 0; i < 16; ++i) r.on (40 + i, 127); r.run (1); CHECK (r.peak() <= .9f, "clip %.3f", r.peak()); }
}
TEST (toggles, "No clicks when engines, quality or noise type switch under a held note") {
    Rig r (48000, 64); r.set ({ { MorphX, .5f }, { MorphY, .5f }, { OscCut, 700 }, { NseCut, 700 }, { ResBright, .2f }, { AmpS, 1 } }); r.on (45); r.run (1); const float ref = r.roughness (.5, 1); for (int i = 0; i < 40; ++i) { const int e[4] = { OscOn, ResOn, GrnOn, NseOn }; r.p[(size_t) e[i % 4]] = 1 - r.p[(size_t) e[i % 4]]; r.p[NseType] = (float) (i % 3); r.p[GrnSrc] = (float) (i % 5); r.run (.05); } CHECK (r.roughness (1, 3) < ref * 3 + .02f, "%.4f vs %.4f", r.roughness (1, 3), ref);
}
TEST (grainSource, "No clicks when the grain source switches, including back to Internal") {
    for (int seed = 1; seed <= 8; ++seed) { Rig r (48000, 64); r.set ({ { MorphX, .5f }, { MorphY, .5f }, { OscCut, 700 }, { NseCut, 700 }, { ResBright, .2f }, { AmpS, 1 }, { GrnSeed, (float) seed } }); r.on (45); r.run (1); const float ref = r.roughness (.5, 1); for (int i = 0; i < 40; ++i) { r.p[GrnSrc] = (float) (i % 5); r.run (.05); } CHECK (r.roughness (1, 3) < ref * 3 + .02f, "seed %d: %.4f vs %.4f", seed, r.roughness (1, 3), ref); CHECK (r.peak() < 2, "peak %.2f", r.peak()); }
}
TEST (stress, "Stress: random parameters, MIDI and block sizes at six sample rates") {
    Rng q; q.seed (99); for (double sr : { 44100., 48000., 88200., 96000., 176400., 192000. }) { Rig r (sr, 97); r.p[ClipOn] = 1; const auto& d = paramDefs(); for (int k = 0; k < 60; ++k) { for (int j = 0; j < 25; ++j) { const size_t i = q.next() % (uint32_t) NumParams; r.p[i] = d[i].clamp (d[i].min + q.uni() * (d[i].max - d[i].min)); } r.p[ClipOn] = 1; r.block = 1 + (int) (q.next() % 700u); for (int j = 0; j < 3; ++j) r.midi (0x80 | (int) (q.next() % 7u) << 4 | (int) (q.next() % 16u), (int) (q.next() % 128u), (int) (q.next() % 128u)); r.on (30 + (int) (q.next() % 60u)); r.run (.03); } CHECK (r.finite() && r.peak() <= 1.0f, "sr %.0f peak %.2f", sr, r.peak()); }
}
TEST (realtime, "Real-time safety: no heap use in process(), across every factory preset") {
    std::vector<float> L (512), R (512); auto e = std::make_unique<MorphosEngine>(); e->prepare (48000, 512); const auto& bank = factoryPresets(); allocations = 0;
    for (auto& p : bank) { MidiEvent on[3] { { 0, 0x90, 50, 100 }, { 100, 0x90, 57, 90 }, { 400, 0xB0, 1, 70 } }, off[2] { { 0, 0x80, 50, 0 }, { 9, 0x80, 57, 0 } }; guardOn = true; for (int k = 0; k < 24; ++k) e->process (p.values.data(), k == 0 ? on : off, k == 0 ? 3 : k == 16 ? 2 : 0, {}, L.data(), R.data(), 512); guardOn = false; }
    CHECK (allocations == 0, "%d heap calls", allocations);
}
int main (int argc, char** argv) {
    int bad = 0; for (auto& t : tests()) { if (argc > 1 && ! std::strstr (t.name, argv[1])) continue; const int f = fails; std::printf ("%s\n", t.name); std::fflush (stdout); t.fn(); std::printf (fails == f ? "  ok\n" : "  FAILED\n"); bad += fails != f; } std::printf ("\n%d of %d test groups failed\n", bad, (int) tests().size()); return bad ? 1 : 0;
}
