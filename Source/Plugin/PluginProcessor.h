#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include <optional>
#include <set>
#include "../DSP/Voice/Engine.h"
#include "../Presets/Factory.h"

// Bridges the host and the JUCE-free MorphosEngine: parameters, MIDI, transport, state.
class MorphosProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    MorphosProcessor();
    ~MorphosProcessor() override { stopTimer(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MORPHOS"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presetName; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::RangedAudioParameter& param (int index) const { return *params[(size_t) index]; }
    float value (int index) const { return raw[(size_t) index]->load (std::memory_order_relaxed); }
    void setValue (int index, float plain, bool gesture = true);

    // Presets. User presets are versioned JSON files, one per preset.
    void loadPreset (const morphos::Preset&);
    bool saveUserPreset (const juce::String& name, const juce::String& category, const juce::String& description, const juce::String& author);
    bool loadPresetFile (const juce::File&); bool writePresetFile (const juce::File&, const juce::String& name, const juce::String& cat, const juce::String& desc, const juce::String& author) const;
    static std::optional<morphos::Preset> readPreset (const juce::File&);
    static juce::File userPresetFolder();
    juce::String presetName { "Init" }, presetCategory, presetInfo;

    // Morph memories
    void storeMemory (int slot); void recallMemory (int slot);

    // MIDI Learn: one CC per parameter, 128 entries, -1 = free
    void learn (int paramIndex) { learning.store (paramIndex); }
    int  learningParam() const { return learning.load(); }
    int  ccFor (int paramIndex) const; void forgetCc (int paramIndex);

    juce::AudioProcessorValueTreeState apvts; morphos::MorphosEngine engine; juce::MidiKeyboardState keyboard; juce::AudioProcessLoadMeasurer load;
    float uiScale = 1.0f;
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;
    std::array<std::atomic<float>*, morphos::NumParams> raw {}; std::array<juce::RangedAudioParameter*, morphos::NumParams> params {}; std::array<float, morphos::NumParams> values {};
    std::array<morphos::MidiEvent, 2048> events; std::array<std::atomic<int>, 128> cc; std::array<std::atomic<float>, 128> ccValue; std::atomic<int> learning { -1 }; int fadeTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphosProcessor)
};
