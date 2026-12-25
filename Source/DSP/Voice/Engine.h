// MorphosEngine: the complete, framework-independent instrument.
// Feed it parameter values, MIDI bytes and transport; it fills two float buffers.
#pragma once
#include "Voice.h"
#include "../Effects/Effects.h"
#include "../Mixer/Master.h"
#include "../Sequencer/Sequencer.h"
#include <atomic>
#include <memory>
#include <array>

namespace morphos {
struct MidiEvent { int offset; uint8_t status, d1, d2; };
struct Transport { double bpm = 0, beat = 0; bool playing = false; };       // bpm 0 = use internal tempo

struct Telemetry {                                                         // real values for the GUI, written once per block
    std::atomic<float> x { 0.5f }, y { 0.5f }, depth { 0 }, weight[4] {}, engine[4] {}, bpm { 120 }, wave[128] {};
    std::atomic<int> voices { 0 }, grains { 0 }, step { -1 };
};

class MorphosEngine {
public:
    static constexpr int MaxVoices = 16;
    MorphosEngine();
    void prepare (double sampleRate, int maxBlock);
    void reset();
    // params: NumParams plain values. R may be null for mono output. Never allocates or locks.
    void process (const float* params, const MidiEvent* midi, int numMidi, const Transport& tr, float* L, float* R, int n);
    void setMemory (int slot, int param, float v) { mem[(size_t) slot][(size_t) param].store (v, std::memory_order_relaxed); }
    float getMemory (int slot, int param) const { return mem[(size_t) slot][(size_t) param].load (std::memory_order_relaxed); }
    void setMuted (bool m) { muted.store (m); }                          // short master fade around preset loads
    void requestPanic() { panic.store (true); }
    float peakL() const { return master.peakL.load (std::memory_order_relaxed); }
    float peakR() const { return master.peakR.load (std::memory_order_relaxed); }
    Telemetry tele;
    int activeVoices() const; int activeGrains() const;
    const Voice& voice (int i) const { return voices[(size_t) i]; }
private:
    void handleMidi (const MidiEvent& e, const float* p);
    void noteOn (int note, int chan, float vel); void noteOff (int note, int chan);
    void voiceOn (int note, int chan, float vel); void voiceOff (int note, int chan);
    void monoUpdate (bool wasOn, float vel); void allOff (bool hard);
    void resolve (const float* p, int n); void segment (const float* p, float* L, float* R, int n);
    double clocks (const float* p, double beatsPerSample);
    int  pickVoice(); void applyExpression (Voice& v);
    bool isMember (int chan) const;

    std::array<Voice, MaxVoices> voices; float cur[NumParams] {}, g[NumParams] {}, src[NumModSrc] {};
    std::array<std::array<std::atomic<float>, NumParams>, 4> mem;
    MorphMotion motion[2]; Lfo lfo[2]; RandomGen rnd, sh; MotionOut mo[2];
    MultiFilter filt[2]; Saturator sat; Dimension cho; SpectralDelay dly; Shimmer shm; MorphReverb rev; Master master;
    NoteQueue queue; HeldNotes held; Arpeggiator arp; StepSequencer seq;
    struct Stack { int note[32]; int chan[32]; float vel[32]; int n = 0; } stack;    // mono / unison
    float sr = 48000, bpm = 120, engGain[4] {}, chanL[4] {}, chanR[4] {}, send[4] {}, muteGain = 1, seqX = 0.5f, seqY = 0.5f, seqD = 1, seqMix = 0, memPos = 0, lastPitch = 60, px = 0.5f, py = 0.5f;
    struct Chan { float bend = 0, press = 0, timbre = 0; bool sustain = false; int rpn = 127 * 128 + 127; } ch[17]; float expr = 1, wheel = 0;
    double beat = 0, time = 0; uint32_t noteCounter = 0; bool mixFresh = true, primed = false, clocksLocated = false, wasArp = false, wasSeq = false, wasHold = false, hostPlaying = false; float exprZ = 1; int lastVoice = 0; float lastDivA = -1, lastDivS = -1, lastSwA = -1, lastSwS = -1; std::atomic<bool> muted { false }, panic { false }; uint32_t scope = 0;
    const float* P = nullptr;
};
} // namespace morphos
