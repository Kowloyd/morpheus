#pragma once
#include "Controls.h"

class MorphosEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    static constexpr int W = 1100, H = 760;
    explicit MorphosEditor (MorphosProcessor&);
    ~MorphosEditor() override;
    void paint (juce::Graphics&) override; void resized() override;
    void showPage (int);                                   // 0 Main .. 6 Presets
    void setScale (float);
private:
    struct Canvas; struct PresetPage;
    void timerCallback() override; void stepPreset (int);
    MorphosProcessor& proc; ui::Look look; std::unique_ptr<Canvas> canvas; juce::TooltipWindow tips { this, 700 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphosEditor)
};
