#include "Theme.h"
#include "../Utilities/Math.h"
using namespace juce;
namespace ui {
Look::Look() {
    setDefaultSansSerifTypeface (font (12).getTypefacePtr());
    setColour (PopupMenu::backgroundColourId, panel); setColour (PopupMenu::textColourId, text); setColour (PopupMenu::headerTextColourId, amber); setColour (PopupMenu::highlightedBackgroundColourId, terracotta); setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, text); setColour (TextButton::textColourOffId, text); setColour (TextButton::textColourOnId, bg); setColour (TextEditor::backgroundColourId, well); setColour (TextEditor::textColourId, text); setColour (TextEditor::outlineColourId, edge); setColour (TextEditor::focusedOutlineColourId, amber); setColour (TextEditor::highlightColourId, terracotta); setColour (CaretComponent::caretColourId, amber);
    setColour (ListBox::backgroundColourId, well); setColour (ScrollBar::thumbColourId, edge.brighter (0.3f)); setColour (Label::textColourId, text); setColour (TooltipWindow::backgroundColourId, panelHi); setColour (TooltipWindow::textColourId, text); setColour (TooltipWindow::outlineColourId, edge);
    // Turned-metal face: brightness depends on the angle, as on a lathe-cut knob, with fine radial grain
    const int S = 160; cap = Image (Image::ARGB, S, S, true); Image::BitmapData d (cap, Image::BitmapData::writeOnly); morphos::Rng rng; rng.seed (3); std::vector<float> grain (720); for (auto& g : grain) g = rng.bi();
    for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) { const float dx = (float) x - 79.5f, dy = (float) y - 79.5f, r = std::sqrt (dx * dx + dy * dy); if (r > 80) continue; const float a = std::atan2 (dy, dx); const float v = 0.40f + 0.14f * std::pow (std::cos (a * 1.0f + 0.9f), 2.0f) + 0.10f * std::cos (a * 2 - 2.2f) + 0.035f * grain[(size_t) ((a + 3.1416f) * 114.5f) % 720] - 0.10f * (dy / 80.0f); const auto c = (uint8) jlimit (0, 255, (int) (v * 255)); d.setPixelColour (x, y, Colour (c, (uint8) jmin (255, c + 1), (uint8) jmin (255, c + 3)).withAlpha (jlimit (0.0f, 1.0f, 80 - r))); }
}

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) {
    const float size = (float) jmin (w, h) - 2; const auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre(); const float r = size * 0.5f, ang = a0 + pos * (a1 - a0); const bool on = s.isEnabled(); const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const auto stroke = PathStrokeType (jmax (2.4f, r * 0.11f), PathStrokeType::curved, PathStrokeType::butt); Path back, arc; back.addCentredArc (c.x, c.y, r - 2, r - 2, 0, a0, a1, true); g.setColour (well); g.strokePath (back, stroke);
    const bool bi = std::abs (s.getMinimum() + s.getMaximum()) < 1e-6; const float from = bi ? a0 + (float) s.valueToProportionOfLength (0) * (a1 - a0) : a0; arc.addCentredArc (c.x, c.y, r - 2, r - 2, 0, jmin (from, ang), jmax (from, ang), true); g.setColour (on ? accent : edge); g.strokePath (arc, stroke);
    const float k = r * 0.70f; g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (c.x - k - 1, c.y - k + 1.5f, 2 * k + 2, 2 * k + 2); g.setColour (Colour (0xff0c0d0e)); g.fillEllipse (c.x - k - 1, c.y - k - 1, 2 * k + 2, 2 * k + 2);
    g.setOpacity (s.isMouseOverOrDragging() ? 1.0f : 0.86f); g.drawImage (cap, Rectangle<float> (c.x - k, c.y - k, 2 * k, 2 * k));
    Path p; p.addRoundedRectangle (-1.4f, -k + 1.5f, 2.8f, k * 0.62f, 1.2f); g.setColour (Colour (0xff141516)); g.fillPath (p, AffineTransform::rotation (ang).translated (c));
}
void Look::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s) {
    const float cy = (float) y + (float) h * 0.5f; g.setColour (well); g.fillRoundedRectangle ((float) x - 4, cy - 3, (float) w + 8, 6, 3); g.setColour (s.findColour (Slider::rotarySliderFillColourId)); if (std::abs (s.getMinimum() + s.getMaximum()) < 1e-6) { const float m = (float) x + (float) w * 0.5f; g.fillRect (jmin (m, pos), cy - 2, std::abs (pos - m), 4.0f); } else g.fillRoundedRectangle ((float) x - 4, cy - 3, pos - (float) x + 4, 6, 3);
    const Rectangle<float> t (pos - 6, cy - 9, 12, 18); g.setGradientFill ({ alu, 0, t.getY(), alu.darker (0.6f), 0, t.getBottom(), false }); g.fillRoundedRectangle (t, 2.5f); g.setColour (bg); g.fillRect (pos - 0.75f, cy - 7, 1.5f, 14.0f);
}
void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& b) {
    const auto r = Rectangle<int> (w, h).toFloat().reduced (0.5f); g.setColour (well); g.fillRoundedRectangle (r, 3); g.setColour (b.isMouseOver (true) || b.hasKeyboardFocus (true) ? alu.withAlpha (0.6f) : edge); g.drawRoundedRectangle (r, 3, 1); Path p; const float cx = (float) w - 11, cy = (float) h * 0.5f; p.addTriangle (cx - 3.5f, cy - 2, cx + 3.5f, cy - 2, cx, cy + 2.5f); g.setColour (amber); g.fillPath (p);
}
void Look::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool) {
    auto r = b.getLocalBounds().toFloat(); const float d = 9; const bool on = b.getToggleState(); const auto accent = b.findColour (ToggleButton::tickColourId); const Rectangle<float> led (r.getX() + 3, r.getCentreY() - d / 2, d, d);
    if (on) { g.setColour (accent.withAlpha (0.25f)); g.fillEllipse (led.expanded (3)); } g.setColour (on ? accent : well); g.fillEllipse (led); g.setColour (over ? alu : edge.brighter (0.2f)); g.drawEllipse (led, 1.2f);
    g.setColour (on ? text : dim); g.setFont (font (12.0f)); g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (18).toNearestInt(), Justification::centredLeft, 2, 0.8f);
}
void Look::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) {
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f); const bool on = b.getToggleState(); g.setColour (on ? amber : down ? terracotta : over ? panelHi.brighter (0.12f) : panelHi); g.fillRoundedRectangle (r, 3); g.setColour (on ? amber : edge.brighter (over ? 0.3f : 0)); g.drawRoundedRectangle (r, 3, 1);
}
void drawPanel (Graphics& g, Rectangle<int> r, const String& title, Colour accent) {
    const auto f = r.toFloat(); g.setGradientFill ({ panelHi, 0, f.getY(), panel, 0, f.getY() + 60, false }); g.fillRoundedRectangle (f, 5); g.setColour (edge); g.drawRoundedRectangle (f.reduced (0.5f), 5, 1);
    if (title.isNotEmpty()) { g.setColour (accent); g.fillRect (f.getX() + 10, f.getY() + 9, 3.0f, 11.0f); g.setColour (text); g.setFont (titleFont (18.0f)); g.drawText (title, r.withTrimmedLeft (19).withHeight (29), Justification::centredLeft); }
}
}
