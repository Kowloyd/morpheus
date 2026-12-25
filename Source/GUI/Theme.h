// Colours, type and the look of every control: anthracite, brushed aluminium, terracotta, amber.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"

namespace ui {
using juce::Colour;
const Colour bg { 0xff17181a }, panel { 0xff222427 }, panelHi { 0xff2b2e32 }, edge { 0xff3a3e43 }, well { 0xff101113 }, alu { 0xffb8bcc0 }, text { 0xffe4e1da }, dim { 0xff989a9c }, terracotta { 0xffa84e32 }, amber { 0xfff2a43a };
const Colour engine[4] = { Colour (0xfff2a43a), Colour (0xffa9c0cc), Colour (0xffd2643f), Colour (0xffb7ae8e) };   // osc, resonator, granular, noise

inline juce::Font font (float h, bool bold = false) {
    static const auto m = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize), b = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
    return juce::Font (juce::FontOptions (bold ? b : m)).withHeight (h);
}

inline juce::Font titleFont (float h) {
    static const auto t = juce::Typeface::createSystemTypefaceFor (BinaryData::BigShouldersBold_ttf, BinaryData::BigShouldersBold_ttfSize);
    return juce::Font (juce::FontOptions (t)).withHeight (h).withExtraKerningFactor (0.05f);
}

class Look : public juce::LookAndFeel_V4 {
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (6, 0, b.getWidth() - 20, b.getHeight()); l.setFont (getComboBoxFont (b)); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.5f); }
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (12.5f, true); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const Colour&, bool, bool) override;
private: juce::Image cap;       // brushed aluminium knob face, rendered once
};
void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, Colour accent);
}
