#pragma once
#include "Theme.h"
#include "../Plugin/PluginProcessor.h"

namespace ui {
using namespace juce;
// One control for one parameter. The parameter table decides what it is: knob, menu or switch.
class Control : public Component, public SettableTooltipClient, private Timer {
public:
    Control (MorphosProcessor&, int param, Colour accent, String label = {}, bool linear = false);
    void resized() override; void paint (Graphics&) override; void mouseDown (const MouseEvent&) override;
    const int index;
private:
    void timerCallback() override; void menu();
    MorphosProcessor& proc; String label; bool linear, learning = false; float shown = -1e9f; Colour accent;
    struct Knob : Slider { std::function<void()> popup; void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) popup(); else Slider::mouseDown (e); } };
    std::unique_ptr<Knob> knob; std::unique_ptr<ComboBox> box; std::unique_ptr<ToggleButton> toggle;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> sa; std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> ca; std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> ba;
};

// Titled panel with a grid of controls. The first parameter may be an on/off switch for the title bar.
class Section : public Component {
public:
    Section (MorphosProcessor&, String title, Colour accent, int columns, std::vector<std::pair<int, const char*>> params, int onSwitch = -1);
    void paint (Graphics& g) override { drawPanel (g, getLocalBounds(), title, accent); }
    void resized() override;
private:
    String title; Colour accent; int columns; OwnedArray<Control> items; std::unique_ptr<Control> sw;
};

class MorphPad : public Component, public SettableTooltipClient, private Timer {      // drag = position, wheel = depth
public:
    explicit MorphPad (MorphosProcessor&); void paint (Graphics&) override; void resized() override; void mouseDown (const MouseEvent&) override; void mouseDrag (const MouseEvent&) override; void mouseUp (const MouseEvent&) override; void mouseDoubleClick (const MouseEvent&) override; void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
private:
    void timerCallback() override; Point<float> toScreen (float x, float y) const; void drag (const MouseEvent&);
    MorphosProcessor& proc; Rectangle<float> area; std::array<Point<float>, 40> trail; int head = 0; float level[4] {}; bool dragging = false;
};

class MemoryPanel : public Component, private Timer {
public:
    explicit MemoryPanel (MorphosProcessor&); void paint (Graphics& g) override { drawPanel (g, getLocalBounds(), "MORPH MEMORY", amber); } void resized() override;
private:
    void timerCallback() override; MorphosProcessor& proc; OwnedArray<TextButton> slots; Control pos, blend; TextButton store { "STORE" };
};

class StepGrid : public Component, private Timer {
public:
    explicit StepGrid (MorphosProcessor&); void paint (Graphics&) override; void mouseDown (const MouseEvent&) override; void mouseDrag (const MouseEvent&) override; void mouseUp (const MouseEvent&) override; void mouseDoubleClick (const MouseEvent&) override;
    void randomise(); void clear();
private:
    static constexpr int left = 92; int laneTop (int) const; int laneH (int) const; void edit (const MouseEvent&, bool first); void timerCallback() override;
    MorphosProcessor& proc; int lane = -1, active = -1, last = -2; float paintValue = 0; uint32 hash = 0;
};

class EnvelopeView : public Component, private Timer {
public: EnvelopeView (MorphosProcessor& p, int first, Colour c) : proc (p), a (first), col (c) { startTimerHz (15); setInterceptsMouseClicks (false, false); } void paint (Graphics&) override;
private: void timerCallback() override { repaint(); } MorphosProcessor& proc; int a; Colour col;
};
}
