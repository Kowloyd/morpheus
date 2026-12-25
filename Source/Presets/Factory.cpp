#include "Factory.h"
#include "FactoryBank.inc"
#include "FactoryGains.inc"
#include <iterator>
#include <map>
#include <sstream>
#include <cstdlib>

namespace morphos {
bool applyRecipe (const std::string& r, std::vector<float>& v, std::string* err) {
    std::istringstream in (r); std::string t; bool ok = true;
    while (in >> t) {
        const auto e = t.find ('='); const int i = e == std::string::npos ? -1 : paramIndex (t.substr (0, e));
        if (i < 0) { ok = false; if (err) *err += "unknown: " + t + "; "; continue; }
        const float x = std::strtof (t.c_str() + e + 1, nullptr); const auto& d = paramDefs()[(size_t) i];
        if (x < d.min - 1e-4f || x > d.max + 1e-4f) { ok = false; if (err) *err += "range: " + t + "; "; }
        v[(size_t) i] = d.clamp (x);
    }
    return ok;
}
static std::vector<Preset> buildBank() {
    std::map<std::string, const Recipe*> base, mod; for (auto& b : kBases) base[b.id] = &b;
    for (auto& m : kMods) mod[m.id] = &m;
    std::vector<float> init; for (auto& d : paramDefs()) init.push_back (d.def);
    auto make = [&] (const std::string& b) { auto v = init; applyRecipe (base.at (b)->recipe, v); return v; };
    std::vector<Preset> out; size_t n = 0;
    for (auto& e : kBank) {
        Preset p; p.name = e.name; p.category = kCategories[e.category]; const Recipe* b = base.at (e.base); p.values = make (e.base); p.description = b->text;
        std::istringstream in (e.mods); std::string m; while (in >> m) { applyRecipe (mod.at (m)->recipe, p.values); p.description += std::string (", ") + mod.at (m)->text; }
        applyRecipe (e.extra, p.values); p.description += "."; p.values[PatchGain] = n < std::size (kGains) ? kGains[n] : 0.0f; ++n;
        // Memories: A the patch, B its own far corner, C a contrasting relative, D that relative fully transformed
        p.memory[0] = p.values; auto& B = p.memory[1] = p.values; B[MorphX] = 1 - B[MorphX]; B[MorphY] = 1 - B[MorphY]; B[Timbre] = std::min (1.0f, B[Timbre] + 0.6f); B[Dynamics] = std::min (1.0f, B[Dynamics] + 0.4f);
        p.memory[2] = make (b->relative); auto& D = p.memory[3] = p.memory[2]; D[Texture] = 0.9f; D[Timbre] = 0.7f; D[MorphX] = lerpTo (D[MorphX]); D[MorphY] = lerpTo (D[MorphY]);
        out.push_back (std::move (p));
    }
    return out;
}
const std::vector<Preset>& factoryPresets() { static const auto b = buildBank(); return b; }
}
