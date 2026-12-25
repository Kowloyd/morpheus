// Host-side tests: state, presets, automation, MIDI Learn, buses, every GUI page, and the built VST3 itself.
//   MorphosPluginTests                      all tests
//   MorphosPluginTests --vst3 path          also load the built .vst3 through a real VST3 host
//   MorphosPluginTests --shots dir          write a PNG of every page
#include "../Source/GUI/Editor.h"
#include <iostream>
using namespace juce; static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { ++fails; std::cout << "FAIL " << #c << "  " << String (msg) << std::endl; } } while (0)
static float render (AudioProcessor& p, MidiBuffer m, int blocks, int ch = 2) { float pk = 0; AudioBuffer<float> b (ch, 512); for (int i = 0; i < blocks; ++i) { b.clear(); p.processBlock (b, m); m.clear(); pk = jmax (pk, b.getMagnitude (0, 512)); } return pk; }
static MidiBuffer note (int n) { MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, n, 0.8f), 0); return m; }
int main (int argc, char** argv) {
    ScopedJuceInitialiser_GUI init; const StringArray args (argv + 1, argc - 1); MorphosProcessor a; a.enableAllBuses(); a.prepareToPlay (48000, 512);
    CHECK (a.getParameters().size() == morphos::NumParams, a.getParameters().size()); CHECK (render (a, note (60), 40) > 0.01f, "silent");
    // State: every parameter to a random value, save, restore into a fresh instance
    Random r (42); for (auto* p : a.getParameters()) p->setValueNotifyingHost (r.nextFloat()); a.storeMemory (2); a.uiScale = 1.25f; for (auto* p : a.getParameters()) p->setValueNotifyingHost (r.nextFloat());
    a.learn (morphos::OscCut); { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 21, 127), 0); render (a, m, 1); } CHECK (a.ccFor (morphos::OscCut) == 21, a.ccFor (morphos::OscCut)); CHECK (std::abs (a.value (morphos::OscCut) - 20000) < 1, a.value (morphos::OscCut)); MessageManager::getInstance()->runDispatchLoopUntil (60); a.setValue (morphos::OscCut, 777);
    MemoryBlock st; a.getStateInformation (st); MorphosProcessor b; b.setStateInformation (st.getData(), (int) st.getSize()); int bad = 0; for (int i = 0; i < morphos::NumParams; ++i) { const auto& d = morphos::paramDefs()[(size_t) i]; if (std::abs (a.value (i) - b.value (i)) > 1e-3f * jmax (1.0f, std::abs (a.value (i)))) ++bad; if (d.memory && std::abs (a.engine.getMemory (2, i) - b.engine.getMemory (2, i)) > 1e-3f * jmax (1.0f, std::abs (a.engine.getMemory (2, i)))) ++bad; }
    CHECK (bad == 0, bad); CHECK (b.ccFor (morphos::OscCut) == 21, "cc map"); CHECK (b.uiScale == 1.25f, b.uiScale); b.setStateInformation ("garbage", 7);
    // Text entry round trip
    for (int i = 0; i < morphos::NumParams; ++i) { auto& p = a.param (i); const float v = p.getDefaultValue(), w = p.getValueForText (p.getText (v, 64)); CHECK (std::abs (v - w) < 0.02f, String (morphos::paramDefs()[(size_t) i].id) + " " + p.getText (v, 64)); }
    // Preset file round trip, broken files, factory loading
    const auto f = File::createTempFile (".morphos"); a.loadPreset (morphos::factoryPresets()[17]); CHECK (a.writePresetFile (f, "T", "Morph Pads", "d", "me"), "write"); const auto q = MorphosProcessor::readPreset (f); CHECK (q && std::abs (q->values[morphos::ResDecay] - a.value (morphos::ResDecay)) < 1e-3f && q->name == "T" && ! q->factory, "read"); f.replaceWithText ("{\"format\":\"morphos-preset\",\"version\":1,\"params\":{\"osc_cut\":99999}}"); const auto old = MorphosProcessor::readPreset (f); CHECK (old && old->values[morphos::OscCut] == 20000 && old->values[morphos::ResDecay] == 3, "partial preset"); f.replaceWithText ("nonsense"); CHECK (! MorphosProcessor::readPreset (f), "nonsense accepted"); f.deleteFile();
    MorphosProcessor c; c.prepareToPlay (44100, 512); for (size_t i = 0; i < morphos::factoryPresets().size(); i += 9) { c.loadPreset (morphos::factoryPresets()[i]); CHECK (render (c, note (55), 30) < 1.01f, morphos::factoryPresets()[i].name); }
    { MorphosProcessor m; AudioProcessor::BusesLayout l; l.outputBuses.add (AudioChannelSet::mono()); CHECK (m.setBusesLayout (l), "mono"); m.prepareToPlay (96000, 512); CHECK (render (m, note (60), 40, 1) > 0.005f, "mono silent"); }
    // GUI: open every page at every scale
    a.loadPreset (morphos::factoryPresets()[1]); a.setValue (morphos::MasterVol, -6); a.setValue (morphos::Quality, 1); const int shots = args.indexOf ("--shots"); const File dir (shots >= 0 ? File::getCurrentWorkingDirectory().getChildFile (args[shots + 1]) : File());
    { MidiBuffer m = note (48); m.addEvent (MidiMessage::noteOn (1, 55, 0.8f), 0); m.addEvent (MidiMessage::noteOn (1, 64, 0.7f), 0); render (a, m, 60); }
    for (float s : { 0.75f, 1.0f, 1.25f, 1.5f }) { a.uiScale = s; std::unique_ptr<AudioProcessorEditor> e (a.createEditor()); auto* me = dynamic_cast<MorphosEditor*> (e.get()); CHECK (e->getWidth() == roundToInt (1100 * s) && e->getHeight() == roundToInt (760 * s), s); for (int pg = 0; pg < 7; ++pg) { me->showPage (pg); for (int k = 0; k < 14; ++k) { render (a, {}, 3); MessageManager::getInstance()->runDispatchLoopUntil (shots >= 0 ? 34 : 4); } const auto img = e->createComponentSnapshot (e->getLocalBounds()); CHECK (img.isValid(), pg); if (shots >= 0 && s == 1.0f) { dir.createDirectory(); FileOutputStream o (dir.getChildFile ("page" + String (pg) + ".png")); o.setPosition (0); o.truncate(); PNGImageFormat().writeImageToStream (img, o); } } }
    if (const int v = args.indexOf ("--vst3"); v >= 0) {
        VST3PluginFormat fmt; OwnedArray<PluginDescription> found; fmt.findAllTypesForFile (found, File::getCurrentWorkingDirectory().getChildFile (args[v + 1]).getFullPathName()); CHECK (found.size() == 1, found.size());
        if (found.size()) { String err; auto inst = fmt.createInstanceFromDescription (*found[0], 48000, 512, err); CHECK (inst != nullptr, err); if (inst) { inst->enableAllBuses(); inst->prepareToPlay (48000, 512); const float pk = render (*inst, note (60), 60); CHECK (pk > 0.01f && pk < 1.01f, pk); MemoryBlock ms; inst->getStateInformation (ms); inst->setStateInformation (ms.getData(), (int) ms.getSize()); { std::unique_ptr<AudioProcessorEditor> ed (inst->createEditorIfNeeded()); CHECK (ed != nullptr, "vst3 editor"); MessageManager::getInstance()->runDispatchLoopUntil (300); } std::cout << "VST3 loaded: " << inst->getName() << ", " << inst->getParameters().size() << " parameters, peak " << pk << std::endl; inst->releaseResources(); } } }
    std::cout << (fails ? "FAILED " : "all plugin tests passed ") << fails << std::endl; return fails ? 1 : 0;
}
