// One of 16 voices: pitch, envelopes, expression, the four engines and the per-voice
// part of the Morph Engine (source, timbre, texture and dynamics layers).
#pragma once
#include "../../Parameters/Parameters.h"
#include "../Oscillator/Oscillator.h"
#include "../Resonator/Resonator.h"
#include "../Granular/Granular.h"
#include "../Noise/Noise.h"
#include "../Morph/Morph.h"
#include "../Modulation/Modulation.h"

namespace morphos {
struct VoiceContext {
    const float* g;                 // resolved parameters (smoothed, memory-blended, motion applied)
    const float* src;               // global modulation sources
    float sr = 48000; int os = 2, maxModes = kModes, grainBudget = 256;
    double time = 0; const float* engineGain; // 4 smoothed on/off gains: an engine at 0 is not computed
    float expression = 1;
};

class Voice {
public:
    int note = 60, chan = 0; bool held = false, sustained = false, isActive = false; uint32_t age = 0;
    float bend = 0, press = 0, timbre = 0;                      // per-note expression; bend in semitones
    float weights[4] {}, level = 0, morphX = 0.5f, morphY = 0.5f, env1 = 0, env2 = 0, uniDet = 0, uniPan = 0;

    void prepare (float sr, uint32_t id) { grn.prepare (sr); vid = id; hardReset(); }
    void hardReset() { isActive = held = sustained = pending = false; amp = e1 = e2 = {}; kill = 1; killing = false; level = 0; press = timbre = bend = 0; }
    int grains() const { return isActive ? grn.activeGrains() : 0; }

    void start (int n, int ch, float v, float fromPitch, uint32_t a, float det = 0, float pan = 0) {
        if (isActive) { pend = { n, ch, v, fromPitch, a, det, pan }; pending = killing = true; held = true; note = n; chan = ch; age = a; return; }   // steal: 4 ms fade, then restart
        begin ({ n, ch, v, fromPitch, a, det, pan });
    }
    void legatoTo (int n, float v, bool retrigger) {
        note = n; target = (float) n; vel = v; held = true; sustained = false;
        if (pending) pend.n = n;
        if (retrigger || amp.st == Adsr::Release || amp.st == Adsr::Idle) { amp.on (false); e1.on (false); e2.on (false); strike = true; accent = 1; }
    }
    void release() { held = sustained = false; if (pending) relPending = true; amp.off(); e1.off(); e2.off(); }
    float pitch() const { return cur; }
    void setPitchNow() { cur = target; }

    void render (const VoiceContext& c, float* const bus[4][2], int n) {
        const float* g = c.g; const float dt = (float) n / c.sr; const auto G = [g] (int i) { return g[i]; };
        // --- modulation -------------------------------------------------------------
        env1 = e1.run (G (E1A), G (E1D), G (E1S), G (E1R), c.sr, n); env2 = e2.run (G (E2A), G (E2D), G (E2S), G (E2R), c.sr, n);
        float src[NumModSrc]; std::copy (c.src, c.src + NumModSrc, src);
        src[MsEnv1] = env1; src[MsEnv2] = env2; src[MsVel] = vel; src[MsKey] = (float) (note - 60) / 48.0f;
        src[MsPress] = std::max (src[MsPress], press); src[MsTimbre] = std::max (src[MsTimbre], timbre);
        float m[NumModDst] {};
        for (int s = 0; s < 12; ++s) {
            const int si = (int) G (mtxParam (s, MxSrc)), di = (int) G (mtxParam (s, MxDst)); if (! si || ! di) continue;
            m[di] += G (mtxParam (s, MxAmt)) * shapeMod (src[si], isBipolar (si), (int) G (mtxParam (s, MxPol)), (int) G (mtxParam (s, MxCurve)));
        }
        // --- morph layers -------------------------------------------------------------
        const float depth = clamp01 (G (MorphDepth) + m[MdDepth] + src[MsPress] * (1 - G (MorphDepth)));
        const float cplx = clamp01 (G (MorphCplx) + m[MdCplx]) * depth;
        const auto wander = [&] (float rate, uint32_t k) { return valueNoise (c.time * rate + vid * 3.7, 1000u + k); };       // slow, seeded, bounded
        morphX = clamp01 (G (MorphX) + m[MdX] + cplx * 0.12f * wander (0.23f, 1)); morphY = clamp01 (G (MorphY) + m[MdY] + cplx * 0.12f * wander (0.19f, 2));
        const float T = clamp01 (G (Timbre) + m[MdTimbre] + src[MsTimbre]) * depth, X = clamp01 (G (Texture) + m[MdTexture]) * depth, D = clamp01 (G (Dynamics) + m[MdDynamics]) * depth;
        const float move = T * G (TMove) * sin2pi ((float) std::fmod (c.time * 0.21 + vid * 0.13, 1.0)), micro = X * G (XMicro), irr = X * G (XIrr);
        const float tb = T * G (TBright) + 0.35f * move, xc = X * G (XCplx) + cplx * 0.5f;

        float w[4]; sourceWeights (morphX, morphY, G (MorphChar), w);
        const float sd = G (MorphSrc) * depth;
        for (int e = 0; e < 4; ++e) w[e] = lerp (0.5f, w[e], sd);
        w[3] = std::max (0.0f, w[3] * (1 + X * G (XNoise)) + std::max (0.0f, X * G (XNoise)) * 0.12f);
        const float vols[4] = { G (OscVol), G (ResVol), G (GrnVol), G (NseVol) };

        // --- envelope and pitch -------------------------------------------------------
        const float oct = 5.0f * D;
        const float rel = std::min (20.0f, G (AmpR) * std::exp2 (oct * G (DRel)));
        const float env = amp.run (std::min (20.0f, G (AmpA) * std::exp2 (oct * G (DAtt))), G (AmpD) * std::exp2 (oct * G (DDec)), clamp01 (G (AmpS) + D * G (DSus)), rel, c.sr, n);
        const bool released = amp.st == Adsr::Release || amp.st == Adsr::Idle;
        const float trans = D * G (DTrans);
        const float gl = G (Glide); cur = gl < 0.001f ? target : cur + (target - cur) * (1 - std::exp (-dt * 4.0f / gl));
        const float micr = micro * 0.35f * valueNoise (c.time * 11.0 + vid * 5.0, 77) + micro * 0.2f * wander (3.0f, 5);
        const float semis = cur + bend + uniDet * 0.01f + m[MdPitch] * 24.0f + micr, base = 440.0f * std::exp2 ((semis - 69.0f) / 12.0f);
        const float velAmp = lerp (1.0f, vel * vel * 0.8f + 0.2f * vel, G (AmpVel));
        accent *= std::exp (-dt / 0.06f);
        const float ampMod = clamp01 (1.0f + m[MdAmp]) , punch = 1.0f + 1.2f * std::max (0.0f, trans) * accent;

        float L[4][kChunk] {}, R[4][kChunk] {}; bool run[4];
        for (int e = 0; e < 4; ++e) run[e] = c.engineGain[e] > 1e-4f;
        const int gs = (int) G (GrnSrc); const bool grnAudible = run[2] && w[2] * vols[2] > 1e-4f;
        // Engines whose weight is zero are skipped unless another engine listens to them.
        const bool feeds = grnAudible && gs > 0; const float cpl = G (MorphCouple) * depth;

        // --- noise ----------------------------------------------------------------------
        if (run[3] && (w[3] * vols[3] > 1e-4f || (feeds && gs >= 3) ) && amp.st != Adsr::Idle) {
            NoiseParams p; p.type = (int) G (NseType); p.color = std::clamp (G (NseColor) + m[MdNseColor] + tb * 0.7f, -1.0f, 1.0f); p.dens = clamp01 (G (NseDens) + X * G (XDens) * 0.5f);
            p.cut = std::clamp (G (NseCut) * std::exp2 (m[MdNseCut] * 5 + 2.5f * tb + 2 * T * G (TEmph) + cplx * 1.5f * wander (0.4f, 6)), 30.0f, 18000.0f); p.res = clamp01 (G (NseRes) + T * G (TReso) * 0.6f + std::abs (T * G (TEmph)) * 0.4f);
            p.mod = clamp01 (G (NseMod) + xc * 0.5f); p.rate = G (NseRate); p.shape = G (NseShape); p.turb = clamp01 (G (NseTurb) + xc * 0.4f); p.inst = clamp01 (G (NseInst) + irr * 0.6f);
            nse.render (p, c.sr, L[3], R[3], n);
        }
        // --- oscillator ----------------------------------------------------------------
        const bool needOsc = run[0] && (w[0] * vols[0] > 1e-4f || (feeds && (gs == 1 || gs == 4)) || cpl > 0.01f);
        if (needOsc && amp.st != Adsr::Idle) {
            OscParams p; p.hz = std::clamp (base * std::exp2 ((G (OscTune) + G (OscFine) * 0.01f) / 12.0f + G (OscOct)) + G (OscFreq), 8.0f, c.sr * 0.4f);
            p.wave = std::clamp (G (OscWave) + m[MdWave] * 6 + T * G (TWave) * 6 + cplx * 0.6f * wander (0.31f, 3), 0.0f, 6.0f);
            p.pw = G (OscPW); p.fm = clamp01 (G (OscFM) + m[MdFM] + T * G (TInh) * 0.25f * (G (OscFM) > 0.01f ? 1.0f : 0.0f)); p.ratio = G (OscRatio); p.pm = G (OscPM); p.am = G (OscAM);
            p.shape = clamp01 (G (OscShape) + m[MdShape] + 0.5f * move + cplx * 0.2f * wander (0.27f, 4)); p.harm = clamp01 (G (OscHarm) + T * G (THarm)); p.sub = G (OscSub); p.detune = clamp01 (G (OscDetune) + T * G (TDens) * 0.4f); p.spread = G (OscSpread);
            p.uni = (int) G (OscUni); p.drift = irr + micro * 0.5f;
            p.cut = std::clamp (G (OscCut) * std::exp2 (G (OscEnv) * 6 * (env1 * (0.4f + 0.6f * vel)) + m[MdOscCut] * 6 + 3 * tb + 2 * T * G (TEmph)), 30.0f, 20000.0f); p.res = clamp01 (G (OscRes) + T * G (TReso) * 0.4f + std::abs (T * G (TEmph)) * 0.4f);
            osc.render (p, c.sr, c.os, L[0], R[0], n);
        }
        // --- resonator: struck, bowed by its own excitation, and driven by its neighbours on the pad
        if (run[1] && (w[1] * vols[1] > 1e-4f || (feeds && (gs == 2 || gs == 4)))) {
            ResParams p; p.hz = std::min (base * std::exp2 ((G (ResTune) + m[MdResFreq] * 24) / 12.0f), c.sr * 0.4f); p.mat = std::clamp (G (ResMat) + m[MdResMat] * 7 + cplx * 0.8f * wander (0.21f, 7), 0.0f, 7.0f);
            const int mode = (int) G (ResMode); const float want = mode == 0 ? 1.0f : mode == 1 ? 0.0f : 0.5f; harm += (want - harm) * (1 - std::exp (-dt / 0.05f)); if (strike) harm = want; p.harmonic = harm;
            p.reso = clamp01 (G (ResReso) + T * G (TReso) * 0.6f); p.inh = clamp01 (G (ResInh) + T * G (TInh)); p.damp = clamp01 (G (ResDamp) + m[MdResDamp] + D * G (DDamp)); p.exc = clamp01 (G (ResExc) + D * G (DExc));
            p.pos = G (ResPos); p.bright = clamp01 (G (ResBright) + tb * 0.6f); p.size = G (ResSize); p.dens = clamp01 (G (ResDens) + T * G (TDens) * 0.5f); p.spread = G (ResSpread); p.decay = G (ResDecay);
            p.irregular = irr; p.energy = D * G (DEnergy); p.maxModes = c.maxModes; p.releaseTau = released ? 0.25f + rel * 1.6f : 0.0f;
            if (strike) res.strike ((0.35f + 0.65f * vel) * (1.0f + (trans > 0 ? 1.5f : 0.95f) * trans));
            float drive[kChunk] {}; const float d0 = cpl * w[0] * 0.10f * env * c.engineGain[0], d3 = cpl * w[3] * 0.18f * env * c.engineGain[3]; for (int i = 0; i < n; ++i) drive[i] = d0 * (L[0][i] + R[0][i]) + d3 * L[3][i];
            res.render (p, c.sr, drive, env, L[1], R[1], n);
            const float ag = amp.st == Adsr::Attack ? env : 1.0f; for (int i = 0; i < n; ++i) { const float a = lerp (resAtt, ag, (float) (i + 1) / (float) n); L[1][i] *= a; R[1][i] *= a; } resAtt = ag;
        }
        strike = false;
        // --- granular --------------------------------------------------------------------
        if (grnAudible) {
            GrainParams p; p.src = gs; p.mode = (int) G (GrnMode); p.hz = base; p.size = std::clamp (G (GrnSize) * std::exp2 (4 * m[MdGrnSize] + 3 * X * G (XSize)), 4.0f, 600.0f); p.dens = std::clamp (G (GrnDens) * std::exp2 (4 * m[MdGrnDens] + 3 * X * G (XDens)), 0.5f, 300.0f);
            p.pitch = std::clamp (G (GrnPitch) + 24 * m[MdGrnPitch], -36.0f, 36.0f); p.pos = clamp01 (G (GrnPos) + m[MdGrnPos] + cplx * 0.3f * wander (0.33f, 8)); p.jit = clamp01 (G (GrnJit) + xc * 0.5f); p.spread = G (GrnSpread); p.rnd = clamp01 (G (GrnRand) + X * G (XRand)); p.win = G (GrnWin); p.fb = G (GrnFb); p.dir = G (GrnDir); p.tex = clamp01 (G (GrnTex) + xc * 0.4f + tb * 0.3f);
            // Always filled: after a switch to Internal the engine still fades out the previous source.
            float mono[3][kChunk]; const int map[3] = { 0, 1, 3 }; const float* ext[3]; bool have[3];
            for (int k = 0; k < 3; ++k) { const int e = map[k]; have[k] = run[e]; ext[k] = mono[k]; for (int i = 0; i < n; ++i) mono[k][i] = 0.5f * c.engineGain[e] * (L[e][i] + R[e][i]); }
            grn.render (p, c.sr, ext, have, env, amp.st != Adsr::Idle && env > 0.003f, c.grainBudget, L[2], R[2], n);
        }
        // --- gains -------------------------------------------------------------------------
        static constexpr float trim[4] = { 0.62f, 0.50f, 1.15f, 0.62f };
        const float tail = velAmp * ampMod * c.expression, body = tail * env; float peak = 0, killStep = killing ? 1.0f / (0.004f * c.sr) : 0;
        const float pl = std::sqrt (1 - uniPan), pr = std::sqrt (1 + uniPan); float kEnd = kill;
        for (int e = 0; e < 4; ++e) {
            const float tgt = trim[e] * w[e] * vols[e] * c.engineGain[e] * (e == 0 ? body * punch : e == 3 ? body : tail); weights[e] = w[e];
            const float g0 = fresh ? (e == 0 || e == 3 ? 0.0f : tgt) : gain[e], step = (tgt - g0) / (float) n; float a = g0, k = kill; float *bl = bus[e][0], *br = bus[e][1];
            for (int i = 0; i < n; ++i) { a += step; k = std::max (0.0f, k - killStep); const float x = L[e][i] * a * k, y = R[e][i] * a * k; bl[i] += x * pl; br[i] += y * pr; peak = std::max (peak, std::abs (x) + std::abs (y)); }
            gain[e] = tgt; kEnd = k;
        }
        fresh = false; kill = kEnd; level = std::max (peak, level * 0.98f);
        if (killing && kill <= 0) { isActive = false; killing = false; if (pending) { pending = false; const bool r = relPending; relPending = false; begin (pend); if (r) release(); } return; }
        // Voice ends only when envelope, resonator tail and last grains are all finished.
        if (amp.st == Adsr::Idle) { quiet = peak < 3e-5f && (! grnAudible || grn.activeGrains() == 0) ? quiet + 1 : 0; if (quiet > 12) isActive = false; }
    }
    static bool isBipolar (int s) { return s == MsLfo1 || s == MsLfo2 || s == MsRandom || s == MsSH || s == MsKey || s == MsMot1 || s == MsMot2; }
private:
    struct Start { int n, ch; float v, from; uint32_t a; float det, pan; };
    void begin (const Start& s) {
        note = s.n; chan = s.ch; vel = s.v; target = (float) s.n; cur = s.from; age = s.a; uniDet = s.det; uniPan = s.pan; held = true; sustained = false; isActive = true;
        kill = 1; killing = false; fresh = strike = true; accent = 1; resAtt = 0; quiet = 0; level = 1; amp.on (true); e1.on (true); e2.on (true);
        const uint32_t sd = seed * 977u + (uint32_t) s.n * 31u + vid * 7u;             // repeatable: same seed, note and voice
        osc.reset (sd); res.reset (sd + 1); grn.reset (sd + 2); nse.reset (sd + 3);
    }
public:
    uint32_t seed = 1;
private:
    uint32_t vid = 0; float vel = 0, cur = 60, target = 60, kill = 1, gain[4] {}, accent = 0, harm = 0.5f, resAtt = 0; int quiet = 0;
    bool killing = false, pending = false, relPending = false, fresh = true, strike = false; Start pend {};
    Adsr amp, e1, e2; OscillatorEngine osc; ResonatorEngine res; GranularEngine grn; NoiseEngine nse;
};
} // namespace morphos
