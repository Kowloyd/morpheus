#include "Parameters.h"
#include <unordered_map>
#include <cstdio>
#include <set>

namespace morphos {
static std::vector<std::string> split (const std::string& s, char c) {
    std::vector<std::string> r; if (s.empty()) return r;
    size_t a = 0, b;
    while ((b = s.find (c, a)) != std::string::npos) { r.push_back (s.substr (a, b - a)); a = b + 1; }
    r.push_back (s.substr (a)); return r;
}

static std::vector<ParamDef> build() {
    std::vector<ParamDef> d; d.reserve (NumParams);
#define X(e,id,name,grp,kind,mn,mx,df,ctr,unit,ch) d.push_back ({ id, name, grp, Kind::kind, (float) (mn), (float) (mx), (float) (df), (float) (ctr), unit, split (ch, '|') });
    MORPHOS_PARAMS(X)
#undef X
    const char* en[4] = { "osc", "res", "grn", "nse" }; const char* EN[4] = { "Osc", "Res", "Grain", "Noise" };
    for (int c = 0; c < 4; ++c) {
        std::string i = en[c], n = EN[c];
        d.push_back ({ i + "_pan",  n + " Pan",  "MIXER", Kind::Float, -1, 1, 0, 0, "pan", {} });
        d.push_back ({ i + "_mute", n + " Mute", "MIXER", Kind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back ({ i + "_solo", n + " Solo", "MIXER", Kind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back ({ i + "_send", n + " FX Send", "MIXER", Kind::Float, 0, 1, 1, 0, "%", {} });
    }
    auto src = split ("Off|LFO 1|LFO 2|Env 1|Env 2|Random|S&H|Velocity|Mod Wheel|Pressure|Timbre CC74|Key Track|Expression|Motion 1|Motion 2", '|');
    auto dst = split ("Off|Osc Pitch|Osc Waveform|Osc Shape|FM Amount|Osc Cutoff|Res Frequency|Res Damping|Res Material|Grain Size|Grain Density|Grain Pitch|Grain Position|Noise Color|Noise Filter|Morph X|Morph Y|Morph Depth|Morph Complexity|Timbre Morph|Texture Morph|Dynamics Morph|Amplitude|Memory Position|Filter Cutoff|Filter Resonance|Saturation Drive|Chorus Depth|Delay Feedback|Delay Mix|Shimmer Mix|Reverb Mix", '|');
    for (int s = 0; s < 12; ++s) {
        std::string i = "mtx" + std::to_string (s + 1), n = "Slot " + std::to_string (s + 1);
        d.push_back ({ i + "_src", n + " Source", "MATRIX", Kind::Choice, 0, (float) NumModSrc - 1, 0, 0, "", src });
        d.push_back ({ i + "_dst", n + " Destination", "MATRIX", Kind::Choice, 0, (float) NumModDst - 1, 0, 0, "", dst });
        d.push_back ({ i + "_amt", n + " Amount", "MATRIX", Kind::Float, -1, 1, 0, 0, "%", {} });
        d.push_back ({ i + "_pol", n + " Polarity", "MATRIX", Kind::Choice, 0, 2, 0, 0, "", { "Natural", "Unipolar", "Bipolar" } });
        d.push_back ({ i + "_crv", n + " Curve", "MATRIX", Kind::Choice, 0, 3, 0, 0, "", { "Linear", "Soft", "Hard", "S-Curve" } });
    }
    for (int s = 0; s < 16; ++s) {
        char b[8]; std::snprintf (b, sizeof b, "%02d", s + 1);
        std::string i = std::string ("seq_s") + b + "_", n = std::string ("Step ") + b + " ", g = "STEPS";
        d.push_back ({ i + "on",   n + "Active", g, Kind::Bool, 0, 1, 1, 0, "", {} });
        d.push_back ({ i + "note", n + "Note", g, Kind::Int, -24, 24, 0, 0, "st", {} });
        d.push_back ({ i + "vel",  n + "Velocity", g, Kind::Float, 0, 1, 0.8f, 0, "%", {} });
        d.push_back ({ i + "gate", n + "Gate", g, Kind::Float, 0.05f, 1, 0.6f, 0, "%", {} });
        d.push_back ({ i + "prob", n + "Probability", g, Kind::Float, 0, 1, 1, 0, "%", {} });
        d.push_back ({ i + "rat",  n + "Ratchet", g, Kind::Int, 1, 4, 1, 0, "x", {} });
        d.push_back ({ i + "mx",   n + "Morph X", g, Kind::Float, 0, 1, 0.5f, 0, "%", {} });
        d.push_back ({ i + "my",   n + "Morph Y", g, Kind::Float, 0, 1, 0.5f, 0, "%", {} });
        d.push_back ({ i + "md",   n + "Morph Depth", g, Kind::Float, 0, 1, 1, 0, "%", {} });
    }
    static const std::set<std::string> scope { "OSC","RES","GRAIN","NOISE","AMP","MORPH","TIMBRE","TEXTURE","DYNAMICS","MATRIX" };
    for (auto& p : d) p.memory = scope.count (p.group) > 0;
    // Engine switches are deliberately outside memories: a morph between states must never cut an engine.
    for (int i : { (int) OscOn, (int) ResOn, (int) GrnOn, (int) NseOn, (int) GrnSeed, (int) MorphSmooth }) d[(size_t) i].memory = false;
    return d;
}

const std::vector<ParamDef>& paramDefs() { static const std::vector<ParamDef> d = build(); return d; }

int paramIndex (const std::string& id) {
    static const std::unordered_map<std::string, int> m = [] {
        std::unordered_map<std::string, int> r; int i = 0;
        for (auto& p : paramDefs()) r[p.id] = i++;
        return r; }();
    auto it = m.find (id); return it == m.end() ? -1 : it->second;
}

std::string paramText (int index, float v) {
    auto& d = paramDefs()[(size_t) index]; char b[48];
    if (d.kind == Kind::Choice) return d.choices[(size_t) std::clamp ((int) std::lround (v), 0, (int) d.choices.size() - 1)];
    if (d.kind == Kind::Bool) return v > 0.5f ? "On" : "Off";
    auto blend = [&] (const char* const* n, int cnt) {
        int a = std::clamp ((int) v, 0, cnt - 1); float f = v - (float) a;
        if (f < 0.02f || a == cnt - 1) return std::string (n[a]);
        if (f > 0.98f) return std::string (n[a + 1]);
        std::snprintf (b, sizeof b, "%.4s>%.4s %d", n[a], n[a + 1], (int) (f * 100)); return std::string (b); };
    if (d.unit == "wave") return blend (kWaveNames, 7);
    if (d.unit == "mat")  return blend (kMaterialNames, 8);
    if (d.unit == "mem")  { static const char* const m[4] = { "A","B","C","D" }; return blend (m, 4); }
    if (d.unit == "pan")  { int p = (int) std::lround (v * 100); if (! p) return "C"; std::snprintf (b, sizeof b, "%d%c", std::abs (p), p < 0 ? 'L' : 'R'); return b; }
    if (d.unit == "%")    std::snprintf (b, sizeof b, "%d%%", (int) std::lround (v * 100));
    else if (d.kind == Kind::Int) std::snprintf (b, sizeof b, "%d%s%s", (int) std::lround (v), d.unit.empty() ? "" : " ", d.unit.c_str());
    else if (d.unit == "Hz" && std::abs (v) >= 1000) std::snprintf (b, sizeof b, "%.2f kHz", v / 1000);
    else if (d.unit == "s" && v < 0.9995f) std::snprintf (b, sizeof b, "%.0f ms", v * 1000);
    else std::snprintf (b, sizeof b, std::abs (v) >= 100 ? "%.0f %s" : std::abs (v) >= 10 ? "%.1f %s" : "%.2f %s", v, d.unit.c_str());
    return b;
}
} // namespace morphos
