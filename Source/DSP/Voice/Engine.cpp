#include "Engine.h"
#include <cstring>

namespace morphos {
MorphosEngine::MorphosEngine() {
    auto& d = paramDefs(); for (auto& s : mem) for (size_t i = 0; i < (size_t) NumParams; ++i) s[i].store (d[i].def, std::memory_order_relaxed);
    Wavetable::get(); Materials::get();                                   // built here, never on the audio thread
}

void MorphosEngine::prepare (double sampleRate, int) {
    sr = (float) sampleRate; uint32_t id = 0; for (auto& v : voices) v.prepare (sr, id++);
    for (auto& f : filt) f.prepare (sr);
    cho.prepare (sr); dly.prepare (sr); shm.prepare (sr); rev.prepare (sr); master.prepare (sr); reset();
}

void MorphosEngine::reset() {
    for (auto& v : voices) v.hardReset();
    queue.clear(); held.clear(); stack.n = 0; for (auto& c : ch) c = {}; expr = exprZ = 1; wheel = 0; for (auto& m : motion) m.reset(); for (auto& l : lfo) l.reset();
    rnd.reset (11); sh.reset (23); arp.rng.seed (5); seq.rng.seed (6); beat = time = 0; primed = clocksLocated = false; mixFresh = true; seq.current = -1;
}

int MorphosEngine::activeVoices() const { int c = 0; for (auto& v : voices) c += v.isActive; return c; }
int MorphosEngine::activeGrains() const { int c = 0; for (auto& v : voices) c += v.grains(); return c; }

// ------------------------------------------------------------------ MIDI
bool MorphosEngine::isMember (int c) const {
    if (P[MpeOn] < 0.5f) return false;
    const int m = (int) P[MpeChans]; return P[MpeZone] < 0.5f ? (c >= 2 && c <= 1 + m) : (c <= 15 && c >= 16 - m);
}

void MorphosEngine::handleMidi (const MidiEvent& e, const float* p) {
    P = p; const int type = e.status & 0xF0, c = (e.status & 0x0F) + 1; auto& C = ch[c];
    switch (type) {
        case 0x90: if (e.d2) { noteOn (e.d1, c, (float) e.d2 / 127.0f); break; } [[fallthrough]];
        case 0x80: noteOff (e.d1, c); break;
        case 0xE0: C.bend = (float) ((e.d2 << 7 | e.d1) - 8192) / 8192.0f * (isMember (c) ? p[MpeBend] : p[BendRange]); break;
        case 0xD0: C.press = (float) e.d1 / 127.0f; break;
        case 0xA0: for (auto& v : voices) if (v.isActive && v.note == e.d1 && v.chan == c) v.press = (float) e.d2 / 127.0f; break;
        case 0xB0: {
            const float x = (float) e.d2 / 127.0f;
            switch (e.d1) {
                case 1: wheel = x; break;
                case 11: expr = x; break;
                case 74: C.timbre = x; break;
                case 64: {
                    const bool on = e.d2 >= 64, mpe = p[MpeOn] > 0.5f; for (int k = 1; k <= 16; ++k) if (! mpe || k == c || ! isMember (c)) ch[k].sustain = on;
                    if (! on) for (auto& v : voices) if (v.sustained && (! mpe || v.chan == c || ! isMember (c))) v.release();
                    break; }
                case 120: allOff (true); break;
                case 123: allOff (false); break;
                case 121: C.bend = C.press = C.timbre = 0; wheel = 0; expr = 1; break;
                default: break;
            }
        } break;
        default: break;
    }
}

void MorphosEngine::allOff (bool hard) {
    queue.clear(); held.clear(); stack.n = 0; for (auto& c : ch) c.sustain = false;
    for (auto& v : voices) if (v.isActive) { if (hard) v.hardReset(); else v.release(); }
}

void MorphosEngine::noteOn (int note, int c, float vel) {
    const bool first = held.down == 0, useSeq = P[SeqOn] > 0.5f, useArp = P[ArpOn] > 0.5f; held.on (note, vel, P[ArpHold] > 0.5f && useArp && ! useSeq);
    if (first) {                                                         // first key: restart patterns; without a host the grid restarts too
        const bool rs = P[SeqReset] > 0.5f, ra = P[ArpRetrig] > 0.5f;
        if (! hostPlaying && ((useSeq && rs) || (useArp && ra))) { beat = 0; seq.clock.k = arp.clock.k = 0; }
        if (rs) seq.clock.base = seq.clock.k;
        if (ra) arp.idx = 0;
    }
    if (! useSeq && ! useArp) voiceOn (note, c, vel);
}
void MorphosEngine::noteOff (int note, int c) { held.off (note, P[ArpHold] > 0.5f && P[ArpOn] > 0.5f && P[SeqOn] < 0.5f); voiceOff (note, c); }

int MorphosEngine::pickVoice() {
    const int limit = (int) P[VoiceMax]; int n = 0, best = -1; float score = -1;
    for (int i = 0; i < MaxVoices; ++i) { if (! voices[(size_t) i].isActive) { if (best < 0) best = i; } else ++n; }
    if (n < limit && best >= 0) return best;
    for (int i = 0; i < MaxVoices; ++i) {                               // steal: released before held, quiet before loud, old before new
        auto& v = voices[(size_t) i]; if (! v.isActive) continue;
        const float s = (v.held ? 0.0f : v.sustained ? 50.0f : 100.0f) + 20.0f * (1 - std::min (1.0f, v.level)) + 10.0f * std::min (1.0f, (float) (noteCounter - v.age) / 64.0f);
        if (s > score) { score = s; best = i; }
    }
    return std::max (0, best);
}

void MorphosEngine::applyExpression (Voice& v) {
    const int c = v.chan; const bool member = c >= 1 && c <= 16 && isMember (c); const int mc = P[MpeZone] < 0.5f ? 1 : 16;
    if (member) { v.bend = ch[c].bend + ch[mc].bend; v.press = ch[c].press; v.timbre = ch[c].timbre; }
    else v.bend = c >= 1 && c <= 16 ? ch[c].bend : ch[1].bend;
}

void MorphosEngine::voiceOn (int note, int c, float vel) {
    ++noteCounter; const int mode = (int) P[VoiceMode]; const uint32_t seed = (uint32_t) P[GrnSeed];
    if (mode == 0) {
        const int i = pickVoice(); auto& v = voices[(size_t) i]; lastVoice = i; v.seed = seed; const bool glide = P[Glide] > 0.001f && (P[Porta] < 0.5f || held.down > 1);
        v.start (note, c, vel, glide ? lastPitch : (float) note, noteCounter); v.press = v.timbre = 0; applyExpression (v); lastPitch = (float) note; return;
    }
    if (stack.n == 32) { for (int k = 0; k < 31; ++k) { stack.note[k] = stack.note[k + 1]; stack.chan[k] = stack.chan[k + 1]; stack.vel[k] = stack.vel[k + 1]; } --stack.n; }
    const bool was = stack.n > 0; stack.note[stack.n] = note; stack.chan[stack.n] = c; stack.vel[stack.n++] = vel; monoUpdate (was, vel);
}

void MorphosEngine::monoUpdate (bool wasOn, float vel) {
    int b = stack.n - 1; const int pr = (int) P[Priority];
    for (int k = 0; k < stack.n; ++k) if ((pr == 1 && stack.note[k] < stack.note[b]) || (pr == 2 && stack.note[k] > stack.note[b])) b = k;
    const int note = stack.note[b], c = stack.chan[b], count = (int) P[VoiceMode] == 2 ? std::min ((int) P[VoiceUni], (int) P[VoiceMax]) : 1;
    int sounding = 0; for (auto& v : voices) if (v.isActive && (v.held || v.sustained)) ++sounding;
    const bool legato = wasOn && sounding >= count;
    if (legato) {
        for (auto& v : voices) if (v.isActive && (v.held || v.sustained)) { if (v.note != note) v.legatoTo (note, vel, P[Legato] < 0.5f); v.chan = c; if (P[Glide] < 0.001f) v.setPitchNow(); }
    } else {
        for (auto& v : voices) if (v.isActive && v.held) v.release();
        const bool glide = P[Glide] > 0.001f && (P[Porta] < 0.5f || wasOn);
        for (int u = 0; u < count; ++u) {
            const float x = count > 1 ? 2.0f * (float) u / (float) (count - 1) - 1 : 0; const int i = pickVoice(); auto& v = voices[(size_t) i]; lastVoice = i; v.seed = (uint32_t) P[GrnSeed]; 
            v.start (note, c, vel / std::sqrt ((float) count) * 1.2f > 1 ? 1.0f : vel, glide ? lastPitch : (float) note, noteCounter, x * P[VoiceUniDet], 0.6f * x); v.press = v.timbre = 0; applyExpression (v);
        }
    }
    lastPitch = (float) note;
}

void MorphosEngine::voiceOff (int note, int c) {
    if ((int) P[VoiceMode] != 0 && stack.n > 0) {
        int w = 0; bool hit = false; for (int k = 0; k < stack.n; ++k) { if (! hit && stack.note[k] == note && stack.chan[k] == c) { hit = true; continue; } stack.note[w] = stack.note[k]; stack.chan[w] = stack.chan[k]; stack.vel[w++] = stack.vel[k]; } stack.n = w;
        if (hit && stack.n) { monoUpdate (true, stack.vel[stack.n - 1]); return; }
    }
    const bool sus = ch[c >= 1 && c <= 16 ? c : 1].sustain && c <= 16;
    for (auto& v : voices) if (v.isActive && v.held && v.note == note && v.chan == c) { if (sus) { v.held = false; v.sustained = true; } else v.release(); }
}

// ------------------------------------------------------------------ clocks
// Fires everything due now, returns the number of samples until the next event.
double MorphosEngine::clocks (const float* p, double bps) {
    const bool useSeq = p[SeqOn] > 0.5f, useSeqM = p[SeqMorph] > 0.5f, useArp = p[ArpOn] > 0.5f && ! useSeq; const auto offs = [this] (const NoteQueue::Ev& e) { voiceOff (e.note, e.chan); };
    if (wasArp && ! useArp) { queue.flush (kArpChan, offs); held.dropReleased(); }
    if (wasSeq && ! useSeq) queue.flush (kSeqChan, offs);
    if (wasHold && p[ArpHold] < 0.5f) held.dropReleased();
    wasArp = useArp; wasSeq = useSeq; wasHold = p[ArpHold] > 0.5f;
    const double divS = kDivBeats[(int) p[SeqRate]], divA = p[ArpSync] > 0.5f ? kDivBeats[(int) p[ArpDiv]] : bps * sr / p[ArpRate];
    const float swS = p[SeqSwing], swA = p[ArpSwing];
    if (! clocksLocated || (float) divS != lastDivS || swS != lastSwS) { const auto old = seq.clock.k; seq.clock.locate (beat, divS, swS); seq.clock.base += seq.clock.k - old; if (! clocksLocated) seq.clock.base = 0; lastDivS = (float) divS; lastSwS = swS; }
    if (! clocksLocated || (float) divA != lastDivA || swA != lastSwA) { arp.clock.locate (beat, divA, swA); lastDivA = (float) divA; lastSwA = swA; }
    clocksLocated = true; double nxt = 1e18; const double eps = 0.5 * bps;
    auto runClock = [&] (StepClock& c, double div, float sw, auto&& fire) {
        int guard = 0; while (c.timeOf (c.k, div, sw) <= beat + eps && guard++ < 4) { fire ((c.timeOf (c.k + 1, div, sw) - c.timeOf (c.k, div, sw)) / bps); ++c.k; }
        if (guard >= 4) c.locate (beat, div, sw);
        nxt = std::min (nxt, (c.timeOf (c.k, div, sw) - beat) / bps); };
    if (useArp) runClock (arp.clock, divA, swA, [&] (double s) { arp.step (p, held, s, queue); }); else while (arp.clock.timeOf (arp.clock.k, divA, swA) <= beat + eps && divA > 1e-6) ++arp.clock.k;
    if (useSeq || useSeqM) runClock (seq.clock, divS, swS, [&] (double s) { seq.step (p, held, s, useSeq, queue); }); else { seq.current = -1; seq.clock.locate (beat, divS, swS); }
    queue.fire ([this] (const NoteQueue::Ev& e) { if (e.on) voiceOn (e.note, e.chan, e.vel); else voiceOff (e.note, e.chan); });
    return std::max (1.0, std::min (nxt, queue.next()));
}

// ------------------------------------------------------------------ parameters
void MorphosEngine::resolve (const float* p, int n) {
    auto& defs = paramDefs(); const float dt = (float) n / sr, k = 1 - std::exp (-dt / 0.008f), km = 1 - std::exp (-dt / std::max (0.003f, p[MorphSmooth] * 0.4f));
    if (! primed) { std::copy (p, p + NumParams, cur); memPos = p[MemPos]; px = p[MorphX]; py = p[MorphY]; primed = true; for (int e = 0; e < 4; ++e) engGain[e] = p[e == 0 ? OscOn : e == 1 ? ResOn : e == 2 ? GrnOn : NseOn]; }
    for (int i = 0; i < SeqFirst; ++i) {
        if (defs[(size_t) i].discrete()) cur[i] = p[i];
        else { const bool slow = i == MorphX || i == MorphY || i == MorphDepth || i == Timbre || i == Texture || i == Dynamics || i == MemPos; cur[i] += (slow ? km : k) * (p[i] - cur[i]); }
    }
    std::copy (cur, cur + SeqFirst, g);
    // Motion first: it may drive the memory position
    const float dts = dt; uint32_t sd = 40; for (int m = 0; m < 2; ++m) mo[m] = motion[m].run (cur, m ? M2Dest : M1Dest, bpm, cur[MorphSpeed], dts, sd += 100);
    float add[9][2] {}; for (int m = 0; m < 2; ++m) { const int b = m ? M2Dest : M1Dest, d = (int) cur[b]; const float a = cur[b + M1Depth - M1Dest]; add[d][0] += a * mo[m].x; add[d][1] += a * mo[m].y; }

    // Global modulation sources
    const auto hz = [&] (int sync, int div, int rate) { return cur[sync] > 0.5f ? bpm / 60.0f / (float) kDivBeats[(int) cur[div]] : cur[rate]; };
    src[MsLfo1] = cur[L1Depth] * lfo[0].run ((int) cur[L1Wave], hz (L1Sync, L1Div, L1Rate), cur[L1Phase], dt, 301); src[MsLfo2] = cur[L2Depth] * lfo[1].run ((int) cur[L2Wave], hz (L2Sync, L2Div, L2Rate), cur[L2Phase], dt, 407);
    src[MsRandom] = rnd.run (cur[RndRate], cur[RndSmooth], dt); src[MsSH] = sh.run (hz (SHSync, SHDiv, SHRate), 0.0f, dt); src[MsMot1] = mo[0].x; src[MsMot2] = mo[1].x;
    const bool mpe = p[MpeOn] > 0.5f; const int mc = mpe ? (p[MpeZone] < 0.5f ? 1 : 16) : 0; float pr = 0, tb = 0; if (mc) { pr = ch[mc].press; tb = ch[mc].timbre; } else for (int c = 1; c <= 16; ++c) { pr = std::max (pr, ch[c].press); tb = std::max (tb, ch[c].timbre); }
    src[MsPress] += 0.15f * (pr - src[MsPress]); src[MsTimbre] += 0.15f * (tb - src[MsTimbre]); src[MsWheel] += 0.15f * (wheel - src[MsWheel]); src[MsExpr] = expr;
    const auto& lv = voices[(size_t) lastVoice]; float gm[NumModDst] {}; float s2[NumModSrc]; std::copy (src, src + NumModSrc, s2); s2[MsEnv1] = lv.env1; s2[MsEnv2] = lv.env2; s2[MsVel] = 0.8f; s2[MsKey] = (float) (lv.note - 60) / 48.0f;
    for (int s = 0; s < 12; ++s) { const int si = (int) cur[mtxParam (s, MxSrc)], di = (int) cur[mtxParam (s, MxDst)]; if (si && di >= NumVoiceDst) gm[di] += cur[mtxParam (s, MxAmt)] * shapeMod (s2[si], Voice::isBipolar (si), (int) cur[mtxParam (s, MxPol)], (int) cur[mtxParam (s, MxCurve)]); }

    // Morph Memory: continuous interpolation across A-B-C-D. Frequencies and times move geometrically,
    // structural choices change at the midpoint, where the engines crossfade them internally.
    const float blend = cur[MemBlend];
    if (blend > 0.0005f) {
        const float pos = std::clamp (cur[MemPos] + add[8][0] * 1.5f + gm[MdMemory] * 3, 0.0f, 3.0f); const int a = std::min (2, (int) pos); const float t = pos - (float) a;
        for (int i = 0; i < SeqFirst; ++i) {
            const auto& d = defs[(size_t) i]; if (! d.memory) continue; const float A = getMemory (a, i), B = getMemory (a + 1, i);
            if (d.discrete()) { if (blend >= 0.5f) g[i] = t < 0.5f ? A : B; }
            else if (d.centre > 0 && d.min > 0) g[i] = cur[i] * std::pow (A * std::pow (B / A, t) / cur[i], blend);
            else g[i] = lerp (cur[i], lerp (A, B, t), blend);
        }
    }
    // Morph sequencer lane, then motion
    const float kq = km; seqMix += k * ((p[SeqMorph] > 0.5f && seq.current >= 0 ? 1.0f : 0.0f) - seqMix); seqX += kq * (seq.x - seqX); seqY += kq * (seq.y - seqY); seqD += kq * (seq.d - seqD);
    g[MorphX] = clamp01 (lerp (g[MorphX], seqX, seqMix) + 0.5f * (add[1][0] + add[3][0])); g[MorphY] = clamp01 (lerp (g[MorphY], seqY, seqMix) + 0.5f * (add[2][0] + add[3][1]));
    g[MorphDepth] = clamp01 (g[MorphDepth] * lerp (1.0f, seqD, seqMix) + 0.5f * add[4][0]);
    g[Timbre] = clamp01 (g[Timbre] + 0.5f * (add[5][0] + std::max (0.0f, cur[M1Dest] == 5 ? cur[M1Depth] : 0.0f) + (cur[M2Dest] == 5 ? cur[M2Depth] : 0.0f)));
    g[Texture] = clamp01 (g[Texture] + 0.5f * (add[6][0] + (cur[M1Dest] == 6 ? cur[M1Depth] : 0.0f) + (cur[M2Dest] == 6 ? cur[M2Depth] : 0.0f)));
    g[Dynamics] = clamp01 (g[Dynamics] + 0.5f * (add[7][0] + (cur[M1Dest] == 7 ? cur[M1Depth] : 0.0f) + (cur[M2Dest] == 7 ? cur[M2Depth] : 0.0f)));
    // Global modulation destinations
    g[FltCut] = std::clamp (g[FltCut] * std::exp2 (6 * gm[MdFltCut]), 20.0f, 20000.0f); const int one[7][2] = { { FltRes, MdFltRes }, { SatDrive, MdSatDrive }, { ChoDepth, MdChoDepth }, { DlyMix, MdDlyMix }, { ShmMix, MdShmMix }, { RevMix, MdRevMix }, { DlyFb, MdDlyFb } };
    for (auto& o : one) g[o[0]] = std::clamp (g[o[0]] + gm[o[1]], 0.0f, o[0] == DlyFb ? 0.95f : 1.0f);
    // Engine switches fade over about 12 ms
    const int on[4] = { OscOn, ResOn, GrnOn, NseOn }; const float ke = 1 - std::exp (-dt / 0.012f);
    for (int e = 0; e < 4; ++e) { engGain[e] += ke * ((p[on[e]] > 0.5f ? 1.0f : 0.0f) - engGain[e]); if (engGain[e] < 1e-4f && p[on[e]] < 0.5f) engGain[e] = 0; }
}

// ------------------------------------------------------------------ audio
void MorphosEngine::segment (const float* p, float* L, float* R, int n) {
    resolve (p, n); time += (double) n / sr; exprZ += 0.15f * (expr - exprZ);
    const int q = (int) p[Quality]; VoiceContext c; c.g = g; c.src = src; c.sr = sr; c.os = q == 0 || sr > 100000 ? 1 : q == 2 && sr < 90000 ? 4 : 2; c.maxModes = q == 0 ? 16 : kModes; c.time = time; c.engineGain = engGain; c.expression = exprZ * exprZ;
    const int global = q == 0 ? 128 : q == 1 ? 256 : 384;
    float eb[4][2][kChunk]; std::memset (eb, 0, sizeof eb); float* bus[4][2]; for (int e = 0; e < 4; ++e) { bus[e][0] = eb[e][0]; bus[e][1] = eb[e][1]; }
    int total = activeGrains();
    for (auto& v : voices) if (v.isActive) { applyExpression (v); const int own = v.grains(); c.grainBudget = own + std::max (0, global - total); v.render (c, bus, n); total += v.grains() - own; }
    float sum = 0; for (int e = 0; e < 4; ++e) for (int i = 0; i < n; ++i) sum += eb[e][0][i] + eb[e][1][i];
    if (! std::isfinite (sum)) { std::memset (eb, 0, sizeof eb); for (auto& v : voices) v.hardReset(); }      // a broken voice must never reach the effects
    // Mixer: each engine is split between the rack bus (Send) and the direct bus
    float rl[kChunk] {}, rr[kChunk] {}, dl[kChunk] {}, dr[kChunk] {}; bool solo = false; for (int e = 0; e < 4; ++e) solo |= p[chanParam (e, ChSolo)] > 0.5f; const float k = 1 - std::exp (-(float) n / (0.008f * sr));
    const float k0 = mixFresh ? 1.0f : k; mixFresh = false;
    for (int e = 0; e < 4; ++e) {
        const bool aud = p[chanParam (e, ChMute)] < 0.5f && (! solo || p[chanParam (e, ChSolo)] > 0.5f); const float pan = cur[chanParam (e, ChPan)], tl = aud ? std::sqrt (1 - pan * 0.999f) : 0, tr = aud ? std::sqrt (1 + pan * 0.999f) : 0;
        const float nl = chanL[e] + k0 * (tl - chanL[e]), nr = chanR[e] + k0 * (tr - chanR[e]), ns = cur[chanParam (e, ChSend)]; float pk = 0;
        for (int i = 0; i < n; ++i) { const float u = (float) i / (float) n, x = eb[e][0][i] * lerp (chanL[e], nl, u), y = eb[e][1][i] * lerp (chanR[e], nr, u), s = lerp (send[e], ns, u); rl[i] += x * s; rr[i] += y * s; dl[i] += x * (1 - s); dr[i] += y * (1 - s); pk = std::max (pk, std::max (std::abs (x), std::abs (y))); }
        chanL[e] = nl; chanR[e] = nr; send[e] = ns; tele.engine[e].store (std::max (pk, tele.engine[e].load (std::memory_order_relaxed) * (1 - (float) n / (0.2f * sr))), std::memory_order_relaxed);
    }
    const auto on = [&] (int sw, int mix) { return p[sw] > 0.5f ? g[mix] : 0.0f; };
    const float fm = on (FltOn, FltMix); filt[0].process (rl, rr, n, (int) p[FltMode], g[FltCut], g[FltRes], g[FltDrive], g[FltMorph], fm); filt[1].process (dl, dr, n, (int) p[FltMode], g[FltCut], g[FltRes], g[FltDrive], g[FltMorph], fm);
    sat.process (rl, rr, n, (int) p[SatMode], g[SatDrive], on (SatOn, SatMix)); cho.process (rl, rr, n, g[ChoRate], g[ChoDepth], g[ChoWidth], g[ChoFb], on (ChoOn, ChoMix));
    const float dt = p[DlySync] > 0.5f ? (float) std::min (4.0, kDivBeats[(int) p[DlyDiv]] * 60.0 / bpm) : g[DlyTime] * 0.001f; dly.process (rl, rr, n, dt, g[DlyFb], g[DlyShift], g[DlyFilter], g[DlyDiff], on (DlyOn, DlyMix));
    shm.process (rl, rr, n, g[ShmPitch], g[ShmFb], g[ShmDiff], g[ShmDecay], on (ShmOn, ShmMix)); rev.process (rl, rr, n, g[RevSize], g[RevDecay], g[RevPre], g[RevDamp], g[RevDiff], g[RevWidth], on (RevOn, RevMix));
    for (int i = 0; i < n; ++i) { L[i] = rl[i] + dl[i]; R[i] = rr[i] + dr[i]; }
    muteGain = std::clamp (muteGain + (muted.load (std::memory_order_relaxed) ? -1.0f : 1.0f) * (float) n / (0.012f * sr), 0.0f, 1.0f);
    const float mv = g[MasterVol] <= -59.5f ? 0.0f : dbToGain (g[MasterVol] + g[PatchGain]); master.process (L, R, n, mv * muteGain * muteGain, g[MasterWidth], p[ClipOn] > 0.5f);
}

void MorphosEngine::process (const float* p, const MidiEvent* midi, int numMidi, const Transport& tr, float* L, float* R, int n) {
    ScopedNoDenormals nd; P = p; bpm = std::clamp (tr.bpm > 1 ? (float) tr.bpm : p[Bpm], 20.0f, 400.0f); const double bps = bpm / 60.0 / sr;
    if (tr.playing) { if (! hostPlaying || std::abs (tr.beat - beat) > 0.01) { beat = tr.beat; clocksLocated = false; } } hostPlaying = tr.playing;
    if (panic.exchange (false)) allOff (true);
    int pos = 0, m = 0; float tl[kChunk], trr[kChunk];
    while (pos < n) {
        while (m < numMidi && midi[m].offset <= pos) handleMidi (midi[m++], p);
        const double nx = clocks (p, bps); int len = std::min (kChunk, n - pos); if (m < numMidi) len = std::min (len, std::max (1, midi[m].offset - pos)); len = (int) std::min ((double) len, std::ceil (nx - 1e-9)); len = std::max (1, len);
        segment (p, tl, trr, len); beat += bps * len; queue.advance (len);
        if (R) for (int i = 0; i < len; ++i) { L[pos + i] = tl[i]; R[pos + i] = trr[i]; } else for (int i = 0; i < len; ++i) L[pos + i] = 0.5f * (tl[i] + trr[i]);
        for (int i = 0; i < len; ++i) if (((scope++) & 7) == 0) tele.wave[(scope >> 3) & 127].store (0.5f * (tl[i] + trr[i]), std::memory_order_relaxed);
        pos += len;
    }
    while (m < numMidi) handleMidi (midi[m++], p);
    const Voice* lead = nullptr; for (auto& v : voices) if (v.isActive && (! lead || v.age > lead->age)) lead = &v;
    float w[4]; if (lead) std::copy (lead->weights, lead->weights + 4, w); else sourceWeights (g[MorphX], g[MorphY], g[MorphChar], w);
    for (int e = 0; e < 4; ++e) tele.weight[e].store (w[e], std::memory_order_relaxed);
    tele.x.store (lead ? lead->morphX : g[MorphX]); tele.y.store (lead ? lead->morphY : g[MorphY]); tele.depth.store (g[MorphDepth]); tele.voices.store (activeVoices()); tele.grains.store (activeGrains()); tele.step.store (seq.current); tele.bpm.store (bpm);
}
} // namespace morphos
