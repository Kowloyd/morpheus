// Factory bank and the versioned preset model (framework independent).
#pragma once
#include "../Parameters/Parameters.h"
#include <array>
namespace morphos {
constexpr int kPresetVersion = 1;
struct Preset {
    std::string name, category, description, author = "MORPHOS"; int version = kPresetVersion; bool factory = true;
    std::vector<float> values; std::array<std::vector<float>, 4> memory;     // full parameter vectors
};
const std::vector<Preset>& factoryPresets();
inline const char* const kCategories[8] = { "Morph Pads","Cinematic Textures","Experimental Leads","Organic Instruments","Metallic Resonances","Granular Atmospheres","Motion Sequences","Sound Design" };
// Applies "id=value id=value ..." to a parameter vector. Returns false on an unknown id or an out-of-range value.
bool applyRecipe (const std::string& recipe, std::vector<float>& v, std::string* error = nullptr);
}
