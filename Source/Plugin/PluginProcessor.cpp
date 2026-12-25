#include "PluginProcessor.h"
#include "../GUI/Editor.h"
using namespace juce;
using morphos::NumParams; using morphos::Kind; using morphos::paramDefs;

static float parseText (int index, const String& t) {
    const auto& d = paramDefs()[(size_t) index]; const auto s = t.trim().toLowerCase();
    for (int i = 0; i < (int) d.choices.size(); ++i) if (s == String (d.choices[(size_t) i]).toLowerCase()) return (float) i;
    if (d.kind == Kind::Bool) return s == "on" || s.getFloatValue() > 0.5f ? 1.0f : 0.0f;
    const auto named = [&] (const char* const* n, int count) { for (int i = 0; i < count; ++i) if (s == String (n[i]).toLowerCase()) return (float) i; return d.clamp (s.getFloatValue()); };
    static const char* const mem[4] = { "A", "B", "C", "D" };
    if (d.unit == "wave") return named (morphos::kWaveNames, 7);
    if (d.unit == "mat")  return named (morphos::kMaterialNames, 8);
    if (d.unit == "mem")  return named (mem, 4);
    float v = s.getFloatValue();
    if (d.unit == "%") v *= 0.01f; else if (d.unit == "pan") { v *= 0.01f; if (s.endsWithChar ('l')) v = -v; }
    else if (d.unit == "Hz" && s.contains ("k")) v *= 1000.0f; else if (d.unit == "s" && s.contains ("ms")) v *= 0.001f;
    return d.clamp (v);
}

AudioProcessorValueTreeState::ParameterLayout MorphosProcessor::layout() {
    AudioProcessorValueTreeState::ParameterLayout l; std::map<String, std::unique_ptr<AudioProcessorParameterGroup>> groups; std::vector<String> order;
    for (int i = 0; i < NumParams; ++i) {
        const auto& d = paramDefs()[(size_t) i]; const ParameterID id { d.id, 1 };
        const String grp (d.group), shown = d.group == "MIXER" || d.group == "MATRIX" || d.group == "STEPS" ? String (d.name) : (String (d.name).startsWithIgnoreCase (grp) ? String (d.name) : grp.substring (0, 1) + grp.substring (1).toLowerCase() + " " + d.name);
        std::unique_ptr<RangedAudioParameter> p;
        if (d.kind == Kind::Choice) { StringArray c; for (auto& s : d.choices) c.add (s); p = std::make_unique<AudioParameterChoice> (id, shown, c, (int) d.def); }
        else if (d.kind == Kind::Bool) p = std::make_unique<AudioParameterBool> (id, shown, d.def > 0.5f);
        else if (d.kind == Kind::Int) p = std::make_unique<AudioParameterInt> (id, shown, (int) d.min, (int) d.max, (int) d.def, AudioParameterIntAttributes().withStringFromValueFunction ([i] (int v, int) { return String (morphos::paramText (i, (float) v)); }));
        else {
            NormalisableRange<float> r (d.min, d.max); if (d.centre > 0) r.setSkewForCentre (d.centre);
            p = std::make_unique<AudioParameterFloat> (id, shown, r, d.def, AudioParameterFloatAttributes().withStringFromValueFunction ([i] (float v, int) { return String (morphos::paramText (i, v)); }).withValueFromStringFunction ([i] (const String& t) { return parseText (i, t); }));
        }
        if (! groups.count (grp)) { groups[grp] = std::make_unique<AudioProcessorParameterGroup> (grp, grp, " | "); order.push_back (grp); }
        groups[grp]->addChild (std::move (p));
    }
    for (auto& g : order) l.add (std::move (groups[g]));
    return l;
}

MorphosProcessor::MorphosProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)), apvts (*this, nullptr, "MORPHOS", layout()) {
    for (int i = 0; i < NumParams; ++i) { const String id (paramDefs()[(size_t) i].id); raw[(size_t) i] = apvts.getRawParameterValue (id); params[(size_t) i] = apvts.getParameter (id); jassert (raw[(size_t) i] && params[(size_t) i]); }
    for (auto& c : cc) c = -1;
    for (auto& v : ccValue) v = -1.0f;
    cc[1] = morphos::M1Depth;                                       // default: Mod Wheel > Morph Motion Depth
    startTimerHz (60);
}

void MorphosProcessor::prepareToPlay (double sr, int block) { engine.prepare (sr, block); load.reset (sr, block); keyboard.reset(); }
bool MorphosProcessor::isBusesLayoutSupported (const BusesLayout& l) const { return l.getMainInputChannelSet().isDisabled() && (l.getMainOutputChannelSet() == AudioChannelSet::mono() || l.getMainOutputChannelSet() == AudioChannelSet::stereo()); }

void MorphosProcessor::processBlock (AudioBuffer<float>& audio, MidiBuffer& midi) {
    ScopedNoDenormals nd; const int n = audio.getNumSamples(); AudioProcessLoadMeasurer::ScopedTimer timing (load, n); if (n == 0 || audio.getNumChannels() == 0) return;
    keyboard.processNextMidiBuffer (midi, 0, n, true);
    int count = 0;
    for (const auto m : midi) {
        if (m.numBytes < 1 || m.numBytes > 3 || count == (int) events.size()) continue;
        const uint8_t s = m.data[0], a = m.numBytes > 1 ? m.data[1] : 0, b = m.numBytes > 2 ? m.data[2] : 0;
        if ((s & 0xF0) == 0xB0 && a < 120) {
            const int want = learning.load (std::memory_order_relaxed);
            if (want >= 0 && a != 64) { for (auto& c : cc) if (c.load (std::memory_order_relaxed) == want) c.store (-1, std::memory_order_relaxed); cc[a].store (want, std::memory_order_relaxed); learning.store (-1); }
            if (const int p = cc[a].load (std::memory_order_relaxed); p >= 0) {                     // DSP hears it now, the host is told from the message thread
                const auto& r = *params[(size_t) p]; const float v = r.convertFrom0to1 ((float) b / 127.0f); raw[(size_t) p]->store (v, std::memory_order_relaxed); ccValue[a].store ((float) b / 127.0f, std::memory_order_relaxed);
            }
        }
        events[(size_t) count++] = { m.samplePosition, s, a, b };
    }
    midi.clear(); morphos::Transport tr;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) { if (auto b = pos->getBpm()) tr.bpm = *b; if (auto q = pos->getPpqPosition()) { tr.beat = *q; tr.playing = pos->getIsPlaying(); } }
    for (int i = 0; i < NumParams; ++i) values[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);
    for (int c = 2; c < audio.getNumChannels(); ++c) audio.clear (c, 0, n);
    engine.process (values.data(), events.data(), count, tr, audio.getWritePointer (0), audio.getNumChannels() > 1 ? audio.getWritePointer (1) : nullptr, n);
}

void MorphosProcessor::timerCallback() {
    for (int i = 0; i < 128; ++i) if (const float v = ccValue[(size_t) i].exchange (-1.0f); v >= 0) if (const int p = cc[(size_t) i].load(); p >= 0) { auto& r = param (p); r.beginChangeGesture(); r.setValueNotifyingHost (v); r.endChangeGesture(); }
    if (fadeTicks > 0 && --fadeTicks == 0) engine.setMuted (false);
}

void MorphosProcessor::setValue (int i, float plain, bool gesture) { auto& p = param (i); if (gesture) p.beginChangeGesture(); p.setValueNotifyingHost (p.convertTo0to1 (plain)); if (gesture) p.endChangeGesture(); }
int  MorphosProcessor::ccFor (int p) const { for (int i = 0; i < 128; ++i) if (cc[(size_t) i].load() == p) return i; return -1; }
void MorphosProcessor::forgetCc (int p) { for (auto& c : cc) if (c.load() == p) c.store (-1); }

// ---------------------------------------------------------------- memories
void MorphosProcessor::storeMemory (int s) { for (int i = 0; i < NumParams; ++i) engine.setMemory (s, i, value (i)); }
void MorphosProcessor::recallMemory (int s) { for (int i = 0; i < NumParams; ++i) if (paramDefs()[(size_t) i].memory) setValue (i, engine.getMemory (s, i)); }

// ---------------------------------------------------------------- presets
File MorphosProcessor::userPresetFolder() { return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile (SystemStats::getOperatingSystemType() & SystemStats::MacOSX ? "Audio/Presets/MORPHOS" : "MORPHOS/Presets"); }

void MorphosProcessor::loadPreset (const morphos::Preset& p) {
    engine.setMuted (true); fadeTicks = 3;                                         // brief fade hides the jump of 400+ parameters
    static const std::set<String> keep { "master_vol", "int_bpm", "quality", "bend_range", "mpe_on", "mpe_zone", "mpe_chans", "mpe_bend", "voice_max" };   // the player's setup, not the sound
    for (int i = 0; i < NumParams; ++i) if (! keep.count (paramDefs()[(size_t) i].id)) if (std::abs (value (i) - p.values[(size_t) i]) > 1e-6f) setValue (i, p.values[(size_t) i], false);
    for (int m = 0; m < 4; ++m) for (int i = 0; i < NumParams; ++i) engine.setMemory (m, i, p.memory[(size_t) m][(size_t) i]);
    presetName = p.name; presetCategory = p.category; presetInfo = p.description;
}

static var toObject (const std::function<float (int)>& get) { auto* o = new DynamicObject(); for (int i = 0; i < NumParams; ++i) o->setProperty (Identifier (paramDefs()[(size_t) i].id), get (i)); return var (o); }
static std::vector<float> fromObject (const var& v) { std::vector<float> r; for (auto& d : paramDefs()) { const var x = v.getProperty (Identifier (d.id), var (d.def)); r.push_back (d.clamp ((float) (double) x)); } return r; }

bool MorphosProcessor::writePresetFile (const File& f, const String& name, const String& cat, const String& desc, const String& author) const {
    auto* o = new DynamicObject(); var root (o); o->setProperty ("format", "morphos-preset"); o->setProperty ("version", morphos::kPresetVersion); o->setProperty ("name", name); o->setProperty ("category", cat); o->setProperty ("description", desc); o->setProperty ("author", author); o->setProperty ("type", "user");
    o->setProperty ("params", toObject ([this] (int i) { return value (i); })); Array<var> m; for (int s = 0; s < 4; ++s) m.add (toObject ([this, s] (int i) { return engine.getMemory (s, i); })); o->setProperty ("memory", m);
    return f.getParentDirectory().createDirectory().wasOk() && f.replaceWithText (JSON::toString (root));
}
bool MorphosProcessor::saveUserPreset (const String& name, const String& cat, const String& desc, const String& author) {
    const auto clean = File::createLegalFileName (name.trim()); if (clean.isEmpty()) return false;
    if (! writePresetFile (userPresetFolder().getChildFile (clean + ".morphos"), name.trim(), cat, desc, author)) return false;
    presetName = name.trim(); presetCategory = cat; presetInfo = desc; return true;
}
std::optional<morphos::Preset> MorphosProcessor::readPreset (const File& f) {
    if (f.getSize() > 4 * 1024 * 1024) return {};
    const var v = JSON::parse (f); if (v.getProperty ("format", "").toString() != "morphos-preset" || ! v.getProperty ("params", {}).isObject()) return {};
    morphos::Preset p; p.factory = false; p.version = v.getProperty ("version", 1); p.name = v.getProperty ("name", f.getFileNameWithoutExtension()).toString().toStdString(); p.category = v.getProperty ("category", "User").toString().toStdString(); p.description = v.getProperty ("description", "").toString().toStdString(); p.author = v.getProperty ("author", "").toString().toStdString();
    p.values = fromObject (v["params"]); const var m = v["memory"]; for (int s = 0; s < 4; ++s) p.memory[(size_t) s] = m.isArray() && s < m.size() ? fromObject (m[s]) : p.values; return p;      // missing IDs take defaults, so older files keep loading
}
bool MorphosProcessor::loadPresetFile (const File& f) { if (auto p = readPreset (f)) { loadPreset (*p); return true; } return false; }

// ---------------------------------------------------------------- state
void MorphosProcessor::getStateInformation (MemoryBlock& mb) {
    auto t = apvts.copyState(); t.setProperty ("stateVersion", 1, nullptr); t.setProperty ("presetName", presetName, nullptr); t.setProperty ("presetCategory", presetCategory, nullptr); t.setProperty ("presetInfo", presetInfo, nullptr); t.setProperty ("uiScale", uiScale, nullptr);
    for (auto name : { "MEMORIES", "MIDIMAP" }) t.removeChild (t.getChildWithName (name), nullptr);
    ValueTree mem ("MEMORIES"); for (int s = 0; s < 4; ++s) { ValueTree m ("MEM"); for (int i = 0; i < NumParams; ++i) if (paramDefs()[(size_t) i].memory) m.setProperty (Identifier (paramDefs()[(size_t) i].id), engine.getMemory (s, i), nullptr); mem.addChild (m, -1, nullptr); } t.addChild (mem, -1, nullptr);
    ValueTree map ("MIDIMAP"); for (int i = 0; i < 128; ++i) if (const int p = cc[(size_t) i].load(); p >= 0) { ValueTree c ("CC"); c.setProperty ("n", i, nullptr); c.setProperty ("id", String (paramDefs()[(size_t) p].id), nullptr); map.addChild (c, -1, nullptr); } t.addChild (map, -1, nullptr);
    if (auto x = t.createXml()) copyXmlToBinary (*x, mb);
}
void MorphosProcessor::setStateInformation (const void* data, int size) {
    auto x = getXmlFromBinary (data, size); if (! x || ! x->hasTagName (apvts.state.getType())) return; auto t = ValueTree::fromXml (*x);
    presetName = t.getProperty ("presetName", "Init").toString(); presetCategory = t.getProperty ("presetCategory", "").toString(); presetInfo = t.getProperty ("presetInfo", "").toString(); uiScale = jlimit (0.75f, 1.5f, (float) t.getProperty ("uiScale", 1.0f));
    if (auto mem = t.getChildWithName ("MEMORIES"); mem.isValid()) for (int s = 0; s < jmin (4, mem.getNumChildren()); ++s) for (int i = 0; i < NumParams; ++i) { const auto& d = paramDefs()[(size_t) i]; if (mem.getChild (s).hasProperty (Identifier (d.id))) engine.setMemory (s, i, d.clamp ((float) mem.getChild (s)[Identifier (d.id)])); }
    if (auto map = t.getChildWithName ("MIDIMAP"); map.isValid()) { for (auto& c : cc) c = -1; for (auto c : map) { const int n = c["n"], p = morphos::paramIndex (c["id"].toString().toStdString()); if (n >= 0 && n < 128 && p >= 0) cc[(size_t) n] = p; } }
    apvts.replaceState (t);
}
AudioProcessorEditor* MorphosProcessor::createEditor() { return new MorphosEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MorphosProcessor(); }
