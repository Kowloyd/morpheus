// Arpeggiator and 16-step sequencer. Both are sample accurate: the engine asks how many
// samples remain until the next event and renders exactly that far.
#pragma once
#include "../../Parameters/Parameters.h"
#include "../../Utilities/Math.h"

namespace morphos {
constexpr int kArpChan = 100, kSeqChan = 101;                   // internal channels, never clash with MIDI 1-16

class NoteQueue {                                               // fixed-capacity scheduled events
public:
    struct Ev { double left; int note, chan; float vel; bool on, used; };
    void clear() { for (auto& e : q) e.used = false; }
    void add (double in, bool on, int note, int chan, float vel) { for (auto& e : q) if (! e.used) { e = { in, note, chan, vel, on, true }; return; } }
    double next() const { double m = 1e18; for (auto& e : q) if (e.used) m = std::min (m, e.left); return m; }
    void advance (double n) { for (auto& e : q) if (e.used) e.left -= n; }
    template <class F> void fire (F&& f) {                      // note-offs first, so repeated notes retrigger
        for (int pass = 0; pass < 2; ++pass) for (auto& e : q) if (e.used && e.on == (pass == 1) && e.left < 0.5) { e.used = false; f (e); }
    }
    template <class F> void flush (int chan, F&& f) { for (auto& e : q) if (e.used && e.chan == chan) { e.used = false; if (! e.on) f (e); } }
private: Ev q[128] {};
};

class StepClock {                                               // swung grid of k * div beats
public:
    int64_t k = 0, base = 0;
    double timeOf (int64_t i, double div, float swing) const { return (double) i * div + ((i & 1) ? swing * div * 0.6 : 0.0); }
    void locate (double beat, double div, float swing) { k = (int64_t) std::floor (beat / div) - 1; while (timeOf (k, div, swing) < beat - 1e-7) ++k; }
};

class HeldNotes {
public:
    int note[32] {}, count = 0, down = 0; float vel[32] {}; bool phys[32] {};
    void on (int n, float v, bool hold) {
        if (hold && down == 0) count = 0;
        for (int i = 0; i < count; ++i) if (note[i] == n) { if (! phys[i]) ++down; phys[i] = true; vel[i] = v; return; }
        if (count < 32) { note[count] = n; vel[count] = v; phys[count++] = true; ++down; }
    }
    void off (int n, bool hold) { for (int i = 0; i < count; ++i) if (note[i] == n && phys[i]) { phys[i] = false; --down; if (! hold) remove (i); return; } }
    void dropReleased() { for (int i = count; --i >= 0;) if (! phys[i]) remove (i); }
    void clear() { count = down = 0; }
private:
    void remove (int i) { for (; i < count - 1; ++i) { note[i] = note[i + 1]; vel[i] = vel[i + 1]; phys[i] = phys[i + 1]; } --count; }
};

class Arpeggiator {
public:
    StepClock clock; int idx = 0; Rng rng;
    void step (const float* p, const HeldNotes& h, double stepSamples, NoteQueue& q) {
        if (! h.count) { idx = 0; return; }
        int ord[32]; for (int i = 0; i < h.count; ++i) ord[i] = i;
        const int mode = (int) p[ArpMode], octs = (int) p[ArpOct], total = h.count * octs;
        if (mode != 5) std::sort (ord, ord + h.count, [&] (int a, int b) { return h.note[a] < h.note[b]; });
        const double gate = stepSamples * std::min (0.98f, p[ArpGate]);
        auto play = [&] (int slot, int oct) { const int n = h.note[ord[slot]] + 12 * oct; if (n > 127) return; const float v = p[ArpVel] > 0.01f ? p[ArpVel] : h.vel[ord[slot]]; q.add (0, true, n, kArpChan, v); q.add (gate, false, n, kArpChan, 0); };
        if (mode == 4) { const int o = idx % octs; for (int i = 0; i < std::min (h.count, 10); ++i) play (i, o); ++idx; return; }
        int i = idx % total;
        if (mode == 1) i = total - 1 - i; else if (mode == 2) { const int per = std::max (1, 2 * total - 2); i = idx % per; if (i >= total) i = per - i; } else if (mode == 3) i = (int) (rng.next() % (uint32_t) total);
        play (i % h.count, i / h.count); ++idx;
    }
};

class StepSequencer {
public:
    StepClock clock; int current = -1; float x = 0.5f, y = 0.5f, d = 1; Rng rng;
    int indexFor (int64_t i, int dir, int len) const {
        i = std::max<int64_t> (0, i); 
        switch (dir) { case 1: return len - 1 - (int) (i % len); case 2: { const int per = std::max (1, 2 * len - 2), j = (int) (i % per); return j < len ? j : per - j; } case 3: return (int) (Rng { (uint32_t) i * 2654435761u | 1u }.next() >> 8) % len; default: return (int) (i % len); }
    }
    void step (const float* p, const HeldNotes& h, double stepSamples, bool notes, NoteQueue& q) {
        const int s = indexFor (clock.k - clock.base, (int) p[SeqDir], (int) p[SeqLen]); current = s;
        const float r = p[SeqRand]; auto P = [&] (int f) { return p[stepParam (s, f)]; };
        x = clamp01 (P (StX) + r * 0.35f * rng.bi()); y = clamp01 (P (StY) + r * 0.35f * rng.bi()); d = P (StDepth);
        const bool chance = rng.uni() <= P (StProb);                                    // drawn every step: patterns stay repeatable
        if (! notes || P (StOn) < 0.5f || ! chance || (! h.count && p[SeqFree] < 0.5f)) return;
        const int rat = std::max (1, (int) P (StRatchet)); const double sub = stepSamples / rat;
        for (int t = 0; t < rat; ++t) {
            const float v = clamp01 (P (StVel) * (1 + r * 0.5f * rng.bi()) * (t ? 0.85f : 1.0f)); const double at = sub * t, len = sub * std::min (0.98f, P (StGate) * (1 + r * 0.3f * rng.bi()));
            for (int i = 0; i < std::max (1, std::min (h.count, 6)); ++i) { const int n = std::clamp ((h.count ? h.note[i] : 48) + (int) P (StNote), 0, 127); q.add (at, true, n, kSeqChan, std::max (0.02f, v * (h.count ? 0.3f + 0.7f * h.vel[i] : 1.0f))); q.add (at + len, false, n, kSeqChan, 0); }
        }
    }
};
} // namespace morphos
