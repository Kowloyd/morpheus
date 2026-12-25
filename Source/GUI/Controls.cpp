#include "Controls.h"
using namespace morphos;
namespace ui {
Control::Control (MorphosProcessor& p, int i, Colour c, String l, bool lin) : index (i), proc (p), label (l == " " ? String() : l.isNotEmpty() ? l : String (paramDefs()[(size_t) i].name)), linear (lin), accent (c) {
    const auto& d = paramDefs()[(size_t) i]; const String id (d.id);
    if (d.kind == Kind::Choice) { box = std::make_unique<ComboBox>(); StringArray s; for (auto& x : d.choices) s.add (x); box->addItemList (s, 1); addAndMakeVisible (*box); ca = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, id, *box); }
    else if (d.kind == Kind::Bool) { toggle = std::make_unique<ToggleButton> (label); toggle->setColour (ToggleButton::tickColourId, c); addAndMakeVisible (*toggle); ba = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, id, *toggle); toggle->addMouseListener (this, false); }
    else {
        knob = std::make_unique<Knob>(); knob->setSliderStyle (linear ? Slider::LinearHorizontal : Slider::RotaryHorizontalVerticalDrag); knob->setTextBoxStyle (Slider::NoTextBox, true, 0, 0); knob->setColour (Slider::rotarySliderFillColourId, c); addAndMakeVisible (*knob);
        sa = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, *knob); knob->setDoubleClickReturnValue (true, d.def); knob->popup = [this] { menu(); };
        knob->onValueChange = [this] { repaint(); }; knob->setMouseDragSensitivity (180);
    }
    setTitle (d.name); if (auto* ch = getChildComponent (0)) ch->setTitle (String (d.group) + " " + d.name);
    startTimerHz (8);
}
void Control::timerCallback() { const bool l = proc.learningParam() == index; const float v = proc.value (index); if (l != learning || v != shown) { learning = l; shown = v; repaint(); } }
void Control::menu() {
    PopupMenu m; const int cc = proc.ccFor (index); m.addSectionHeader (paramDefs()[(size_t) index].name); m.addItem (1, proc.learningParam() == index ? "Cancel MIDI Learn" : "MIDI Learn (move a controller)"); if (cc >= 0) m.addItem (2, "Forget CC " + String (cc)); m.addItem (3, "Reset to default");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [s = SafePointer<Control> (this)] (int r) { if (! s) return; auto& p = s->proc; if (r == 1) p.learn (p.learningParam() == s->index ? -1 : s->index); else if (r == 2) p.forgetCc (s->index); else if (r == 3) p.setValue (s->index, paramDefs()[(size_t) s->index].def); });
}
void Control::mouseDown (const MouseEvent& e) { if (e.mods.isPopupMenu()) menu(); }
void Control::resized() {
    auto r = getLocalBounds();
    if (toggle) toggle->setBounds (r.withSizeKeepingCentre (jmin (r.getWidth(), 120), jmin (24, r.getHeight())));
    else if (box) { auto b = r.withSizeKeepingCentre (r.getWidth() - 2, jmin (41, r.getHeight())); box->setBounds (b.removeFromTop (24)); }
    else if (linear) knob->setBounds (label.isEmpty() ? r.withTrimmedRight (42).withHeight (24) : r.withTrimmedBottom (15));
    else { auto b = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 62 + 27)); b.removeFromBottom (27); knob->setBounds (b); }
}
void Control::paint (Graphics& g) {
    if (toggle) { if (learning) { g.setColour (amber); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 3, 1); } return; }
    auto r = getLocalBounds(); g.setFont (font (11.5f)); const auto name = learning ? String ("move a CC") : label;
    if (linear && label.isEmpty()) { g.setColour (text); g.drawText (String (paramText (index, proc.value (index))), r.removeFromRight (40).withHeight (24), Justification::centredRight); return; }
    if (box) { if (label.isNotEmpty()) { g.setColour (learning ? amber : dim); g.drawFittedText (name, r.withSizeKeepingCentre (r.getWidth(), jmin (41, r.getHeight())).removeFromBottom (15), Justification::centred, 1, 0.75f); } return; }
    if (linear) { g.setColour (learning ? amber : dim); auto b = r.removeFromBottom (15); g.drawText (name, b, Justification::centredLeft); g.setColour (text); g.drawText (String (paramText (index, proc.value (index))), b, Justification::centredRight); return; }
    r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 62 + 27)); auto b = r.removeFromBottom (27); g.setColour (learning ? amber : dim); g.drawFittedText (name, b.removeFromTop (13), Justification::centred, 1, 0.75f); g.setColour (text); g.drawFittedText (String (paramText (index, proc.value (index))), b, Justification::centred, 1, 0.75f);
}

Section::Section (MorphosProcessor& p, String t, Colour a, int cols, std::vector<std::pair<int, const char*>> ps, int sws) : title (t), accent (a), columns (cols) {
    for (auto& x : ps) if (x.first < 0) items.add (nullptr); else addAndMakeVisible (items.add (new Control (p, x.first, a, x.second ? x.second : "")));
    if (sws >= 0) addAndMakeVisible (*(sw = std::make_unique<Control> (p, sws, a, "On")));
}
void Section::resized() {
    if (sw) sw->setBounds (getWidth() - 52, 4, 48, 22);
    auto r = getLocalBounds().reduced (6, 5).withTrimmedTop (24); const int rows = (items.size() + columns - 1) / columns; const float cw = (float) r.getWidth() / (float) columns, ch = (float) r.getHeight() / (float) jmax (1, rows);
    for (int i = 0; i < items.size(); ++i) if (items[i]) items[i]->setBounds (Rectangle<float> ((float) r.getX() + cw * (float) (i % columns), (float) r.getY() + ch * (float) (i / columns), cw, ch).reduced (2, 3).toNearestInt());
}

// ------------------------------------------------------------------ Morph Pad
MorphPad::MorphPad (MorphosProcessor& p) : proc (p) { setTooltip ("Drag to morph. Mouse wheel changes Morph Depth. Double-click returns to the centre."); setTitle ("Morph Pad"); startTimerHz (30); }
void MorphPad::resized() { area = getLocalBounds().toFloat().reduced (12); trail.fill (toScreen (proc.value (MorphX), proc.value (MorphY))); }
Point<float> MorphPad::toScreen (float x, float y) const { return { area.getX() + x * area.getWidth(), area.getBottom() - y * area.getHeight() }; }
void MorphPad::timerCallback() {
    const auto& t = proc.engine.tele; head = (head + 1) % (int) trail.size(); trail[(size_t) head] = toScreen (t.x.load(), t.y.load());
    for (int e = 0; e < 4; ++e) level[e] = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (t.engine[e].load(), -60.0f) + 60) / 55); repaint();
}
void MorphPad::drag (const MouseEvent& e) { proc.setValue (MorphX, jlimit (0.0f, 1.0f, (e.position.x - area.getX()) / area.getWidth()), false); proc.setValue (MorphY, jlimit (0.0f, 1.0f, (area.getBottom() - e.position.y) / area.getHeight()), false); }
void MorphPad::mouseDown (const MouseEvent& e) { dragging = true; proc.param (MorphX).beginChangeGesture(); proc.param (MorphY).beginChangeGesture(); drag (e); }
void MorphPad::mouseDrag (const MouseEvent& e) { drag (e); }
void MorphPad::mouseUp (const MouseEvent&) { if (dragging) { proc.param (MorphX).endChangeGesture(); proc.param (MorphY).endChangeGesture(); } dragging = false; }
void MorphPad::mouseDoubleClick (const MouseEvent&) { proc.setValue (MorphX, 0.5f); proc.setValue (MorphY, 0.5f); }
void MorphPad::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { proc.setValue (MorphDepth, jlimit (0.0f, 1.0f, proc.value (MorphDepth) + w.deltaY * 0.25f)); }
void MorphPad::paint (Graphics& g) {
    const auto full = getLocalBounds().toFloat(); g.setColour (well); g.fillRoundedRectangle (full, 6);
    const auto& t = proc.engine.tele; const auto cur = trail[(size_t) head]; const float chr = proc.value (MorphChar), depth = t.depth.load(); const float cx[4] = { 0, 1, 1, 0 }, cy[4] = { 1, 1, 0, 0 };
    // The field: every stroke shows which engines own that spot (colour, angle) and rides the live output waveform
    const int nx = (int) (area.getWidth() / 16), ny = (int) (area.getHeight() / 16);
    for (int j = 0; j <= ny; ++j) for (int i = 0; i <= nx; ++i) {
        const float u = (float) i / (float) nx, v = 1 - (float) j / (float) ny; float w[4]; sourceWeights (u, v, chr, w); const auto p = toScreen (u, v); const float dist = p.getDistanceFrom (cur) / area.getWidth();
        float r = 0, gr = 0, b = 0, ang = 0, lv = 0; for (int e = 0; e < 4; ++e) { const float q = w[e] * w[e]; r += engine[e].getFloatRed() * q; gr += engine[e].getFloatGreen() * q; b += engine[e].getFloatBlue() * q; ang += q * (float) e * 0.785f; lv += q * level[e]; }
        const float wv = t.wave[(size_t) jlimit (0, 127, (int) (dist * 170))].load() * std::exp (-dist * 3.0f), near = std::exp (-dist * dist * 22) * depth, len = 2.2f + 4.5f * near + 3.0f * lv; ang += wv * 5.0f + near * 1.2f;
        const float a = jlimit (0.0f, 1.0f, 0.16f + 0.75f * near + 0.35f * lv); g.setColour (Colour::fromFloatRGBA (r, gr, b, a)); g.drawLine (p.x - std::cos (ang) * len, p.y - std::sin (ang) * len, p.x + std::cos (ang) * len, p.y + std::sin (ang) * len, 1.5f);
    }
    // Corners: name, live weight, measured output level
    const char* names[4] = { "OSCILLATOR", "RESONATOR", "GRANULAR", "NOISE" };
    for (int e = 0; e < 4; ++e) { const bool right = cx[e] > 0.5f, top = cy[e] > 0.5f; Rectangle<float> r (right ? area.getRight() - 132 : area.getX(), top ? area.getY() : area.getBottom() - 34, 132, 34); g.setColour (well.withAlpha (0.88f)); g.fillRoundedRectangle (r, 4); auto k = r.reduced (8, 5); g.setColour (engine[e]); g.setFont (font (12.5f, true)); auto row = k.removeFromTop (14); g.drawText (names[e], row, Justification::centredLeft); g.setColour (text); g.setFont (font (12)); g.drawText (String (roundToInt (100 * t.weight[e].load() * t.weight[e].load())) + "%", row, Justification::centredRight); auto bar = k.removeFromBottom (4); g.setColour (edge); g.fillRect (bar); g.setColour (engine[e]); g.fillRect (bar.withWidth (bar.getWidth() * level[e])); }
    // Trail, set position, effective position
    for (int i = 1; i < (int) trail.size(); ++i) { const auto a = trail[(size_t) ((head + i) % 40)], b = trail[(size_t) ((head + i + 1) % 40)]; if (i < 39) { g.setColour (amber.withAlpha ((float) i / 60.0f)); g.drawLine ({ a, b }, 1.0f + (float) i * 0.05f); } }
    if (proc.value (MemBlend) > 0.01f) for (int m = 0; m < 4; ++m) { const auto p = toScreen (proc.engine.getMemory (m, MorphX), proc.engine.getMemory (m, MorphY)); g.setColour (alu); g.setFont (font (13, true)); g.drawText (String::charToString ((juce_wchar) ('A' + m)), Rectangle<float> (18, 18).withCentre (p.translated ((float) (m - 1.5f) * 9, 0)), Justification::centred); }
    const auto set = toScreen (proc.value (MorphX), proc.value (MorphY)); g.setColour (alu); g.drawEllipse (Rectangle<float> (26, 26).withCentre (set), 1.6f); for (int k = 0; k < 4; ++k) { const float an = (float) k * MathConstants<float>::halfPi; g.drawLine (set.x + std::cos (an) * 13, set.y + std::sin (an) * 13, set.x + std::cos (an) * 18, set.y + std::sin (an) * 18, 1.6f); }
    g.setColour (amber.withAlpha (0.25f)); g.fillEllipse (Rectangle<float> (20, 20).withCentre (cur)); g.setColour (amber); g.fillEllipse (Rectangle<float> (10, 10).withCentre (cur)); g.setColour (edge); g.drawRoundedRectangle (full.reduced (0.5f), 6, 1);
}

// ------------------------------------------------------------------ Memory
MemoryPanel::MemoryPanel (MorphosProcessor& p) : proc (p), pos (p, MemPos, amber, "Position A > D", true), blend (p, MemBlend, amber, "Blend", true) {
    for (int i = 0; i < 4; ++i) { auto* b = slots.add (new TextButton (String::charToString ((juce_wchar) ('A' + i)))); addAndMakeVisible (b); b->setTooltip ("Glide to memory " + b->getButtonText() + ". With STORE lit: save the current sound here. Alt-click copies it back to the panel."); b->onClick = [this, i] { if (store.getToggleState()) { proc.storeMemory (i); store.setToggleState (false, dontSendNotification); } else if (ModifierKeys::currentModifiers.isAltDown()) proc.recallMemory (i); else { proc.setValue (MemPos, (float) i); if (proc.value (MemBlend) < 0.01f) proc.setValue (MemBlend, 1); } }; }
    store.setClickingTogglesState (true); store.setTooltip ("Then choose A, B, C or D"); addAndMakeVisible (store); addAndMakeVisible (pos); addAndMakeVisible (blend); startTimerHz (10);
}
void MemoryPanel::timerCallback() { for (int i = 0; i < 4; ++i) slots[i]->setToggleState (proc.value (MemBlend) > 0.01f && std::abs (proc.value (MemPos) - (float) i) < 0.05f, dontSendNotification); }
void MemoryPanel::resized() {
    auto r = getLocalBounds().reduced (10, 6); auto top = r.removeFromTop (r.getHeight() > 90 ? 24 : 22); store.setBounds (top.removeFromRight (64)); r.removeFromTop (5);
    if (getWidth() > 400) { auto b = r.removeFromLeft (190); for (int i = 0; i < 4; ++i) slots[i]->setBounds (b.removeFromLeft (47).reduced (2, 1)); r.removeFromLeft (12); auto bl = r.removeFromRight (100); r.removeFromRight (12); pos.setBounds (r); blend.setBounds (bl); }
    else { auto b = r.removeFromTop (24); for (int i = 0; i < 4; ++i) slots[i]->setBounds (b.removeFromLeft ((getWidth() - 20) / 4).reduced (2, 0)); r.removeFromTop (5); blend.setBounds (r.removeFromRight (120).withTrimmedRight (6)); r.removeFromRight (16); pos.setBounds (r.withTrimmedLeft (6)); }
}

// ------------------------------------------------------------------ Step grid
static const int laneHeights[9] = { 22, 66, 44, 36, 36, 26, 36, 36, 36 };
static const char* laneNames[9] = { "Active", "Note", "Velocity", "Gate", "Probability", "Ratchet", "Morph X", "Morph Y", "Morph Depth" };
StepGrid::StepGrid (MorphosProcessor& p) : proc (p) { setTitle ("Step grid"); startTimerHz (30); }
int StepGrid::laneH (int l) const { return laneHeights[l] * getHeight() / 338; }
int StepGrid::laneTop (int l) const { int y = 0; for (int i = 0; i < l; ++i) y += laneH (i); return y; }
void StepGrid::timerCallback() { const int s = proc.engine.tele.step.load(); uint32 h = 17; for (int i = SeqFirst; i < NumParams; ++i) h = h * 31u + (uint32) (int) (proc.value (i) * 1000); h = h * 31u + (uint32) proc.value (SeqLen); if (s != last || h != hash) { last = s; hash = h; repaint(); } }
void StepGrid::paint (Graphics& g) {
    const float cw = (float) (getWidth() - left) / 16.0f; const int len = (int) proc.value (SeqLen);
    for (int l = 0; l < 9; ++l) {
        const int y = laneTop (l), h = laneH (l); const auto col = l < 6 ? amber : l == 6 ? engine[1] : l == 7 ? terracotta : alu; g.setColour (dim); g.setFont (font (12)); g.drawText (laneNames[l], 0, y, left - 8, h, Justification::centredLeft);
        for (int s = 0; s < 16; ++s) {
            const Rectangle<float> c ((float) left + cw * (float) s + 1.5f, (float) y + 1.5f, cw - 3, (float) h - 3); const float al = s < len ? 1.0f : 0.3f; const bool on = proc.value (stepParam (s, StOn)) > 0.5f; g.setColour (well.withAlpha (al)); g.fillRoundedRectangle (c, 2); if (s % 4 == 0 && s < len) { g.setColour (edge); g.drawRoundedRectangle (c, 2, 1); }
            const auto& d = paramDefs()[(size_t) stepParam (s, l)]; const float v = proc.value (stepParam (s, l)), n = (v - d.min) / (d.max - d.min); g.setColour (col.withMultipliedAlpha (al * (on || l >= 6 ? 0.92f : 0.35f)));
            if (l == StOn) { if (v > 0.5f) g.fillRoundedRectangle (c.reduced (3), 2); g.setColour ((v > 0.5f ? bg : dim).withMultipliedAlpha (al)); g.setFont (font (11.5f, true)); g.drawText (String (s + 1), c, Justification::centred); }
            else if (l == StNote) { const float m = c.getCentreY(), e = c.getBottom() - n * c.getHeight(); g.fillRect (c.getX() + 3, jmin (m, e) - 1, c.getWidth() - 6, std::abs (m - e) + 2); g.setColour (text.withMultipliedAlpha (al)); g.setFont (font (11.5f)); g.drawText ((v > 0 ? "+" : "") + String ((int) v), c.withTrimmedTop (v > 0 ? c.getHeight() - 15 : 0).withHeight (14), Justification::centred); }
            else if (l == StRatchet) { const int k = (int) v; const float w = (c.getWidth() - 6) / (float) k; for (int i = 0; i < k; ++i) g.fillRect (c.getX() + 3 + w * (float) i, c.getY() + 5, w - 2, c.getHeight() - 10); }
            else g.fillRect (c.withTrimmedTop (c.getHeight() * (1 - n)).reduced (3, 0));
        }
    }
    if (last >= 0) { g.setColour (amber.withAlpha (0.16f)); g.fillRect ((float) left + cw * (float) last, 0.0f, cw, (float) laneTop (9)); g.setColour (amber); g.fillRect ((float) left + cw * (float) last, 0.0f, cw, 2.0f); }
}
void StepGrid::edit (const MouseEvent& e, bool first) {
    const float cw = (float) (getWidth() - left) / 16.0f; if (first) { lane = -1; if (e.x < left) return; for (int l = 0; l < 9; ++l) if (e.y >= laneTop (l) && e.y < laneTop (l) + laneH (l)) lane = l; } if (lane < 0) return;
    const int s = jlimit (0, 15, (int) (((float) e.x - (float) left) / cw)), i = stepParam (s, lane); const auto& d = paramDefs()[(size_t) i]; if (active != i) { if (active >= 0) proc.param (active).endChangeGesture(); active = i; proc.param (i).beginChangeGesture(); }
    float v; if (lane == StOn) { if (first) paintValue = proc.value (i) > 0.5f ? 0.0f : 1.0f; v = paintValue; } else { const float n = jlimit (0.0f, 1.0f, 1 - ((float) (e.y - laneTop (lane)) - 2) / (float) (laneH (lane) - 4)); v = lane == StRatchet ? (float) (1 + (int) (3.99f * ((float) e.x - (float) left - cw * (float) s) / cw)) : d.min + n * (d.max - d.min); }
    proc.setValue (i, d.clamp (v), false); repaint();
}
void StepGrid::mouseDown (const MouseEvent& e) { edit (e, true); }
void StepGrid::mouseDrag (const MouseEvent& e) { edit (e, false); }
void StepGrid::mouseUp (const MouseEvent&) { if (active >= 0) proc.param (active).endChangeGesture(); active = lane = -1; }
void StepGrid::mouseDoubleClick (const MouseEvent& e) { if (e.x >= left && lane != StOn) for (int l = 1; l < 9; ++l) if (e.y >= laneTop (l) && e.y < laneTop (l) + laneH (l)) { const int i = stepParam (jlimit (0, 15, (int) ((float) (e.x - left) / ((float) (getWidth() - left) / 16.0f))), l); proc.setValue (i, paramDefs()[(size_t) i].def, false); } }
void StepGrid::randomise() {
    auto& r = Random::getSystemRandom(); static const int scale[8] = { 0, 0, 3, 5, 7, 10, 12, -5 }; for (int s = 0; s < 16; ++s) { proc.setValue (stepParam (s, StOn), s == 0 || r.nextFloat() < 0.68f); proc.setValue (stepParam (s, StNote), (float) scale[r.nextInt (8)]); proc.setValue (stepParam (s, StVel), 0.45f + 0.55f * r.nextFloat()); proc.setValue (stepParam (s, StGate), 0.2f + 0.6f * r.nextFloat()); proc.setValue (stepParam (s, StProb), r.nextFloat() < 0.75f ? 1.0f : 0.6f); proc.setValue (stepParam (s, StRatchet), r.nextFloat() < 0.88f ? 1.0f : (float) (2 + r.nextInt (2))); proc.setValue (stepParam (s, StX), r.nextFloat()); proc.setValue (stepParam (s, StY), r.nextFloat()); }
}
void StepGrid::clear() { for (int i = SeqFirst; i < NumParams; ++i) proc.setValue (i, paramDefs()[(size_t) i].def); }

void EnvelopeView::paint (Graphics& g) {
    auto r = getLocalBounds().toFloat(); g.setColour (well); g.fillRoundedRectangle (r, 3); r = r.reduced (5, 5); const auto w = [] (float t) { return std::log (1 + t * 12) / std::log (121.0f); };
    const float A = w (proc.value (a)), D = w (proc.value (a + 1)), S = proc.value (a + 2), R = w (proc.value (a + 3)), tot = jmax (0.6f, A + D + R) + 0.25f; Path p; float x = r.getX(); const float k = r.getWidth() / tot, b = r.getBottom(), h = r.getHeight();
    p.startNewSubPath (x, b); p.lineTo (x += A * k, b - h); p.quadraticTo (x + D * k * 0.25f, b - S * h, x + D * k, b - S * h); x += D * k; p.lineTo (x += 0.25f * k, b - S * h); p.quadraticTo (x + R * k * 0.25f, b, x + R * k, b); g.setColour (col.withAlpha (0.15f)); g.fillPath (p); g.setColour (col); g.strokePath (p, PathStrokeType (1.6f));
}
}
