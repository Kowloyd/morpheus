#include "Editor.h"
using namespace juce; using namespace morphos; using namespace ui;

namespace {
struct Page : Component {                                  // fixed layout; sections are placed on creation
    OwnedArray<Component> kids; template <class T> T* put (T* c, int x, int y, int w, int h) { kids.add (c); addAndMakeVisible (c); c->setBounds (x, y, w, h); return c; }
};
using L = std::vector<std::pair<int, const char*>>;
struct Backing : Component { String t; Colour c; Backing (String s, Colour k) : t (s), c (k) { setInterceptsMouseClicks (false, false); } void paint (Graphics& g) override { drawPanel (g, getLocalBounds(), t, c); } };

std::unique_ptr<Page> mainPage (MorphosProcessor& p) {     // each engine panel sits at the pad corner it owns
    auto g = std::make_unique<Page>(); const int sw = 282, h1 = 296;
    g->put (new Section (p, "OSCILLATOR", engine[0], 3, L { { OscWave, "Waveform" }, { OscShape, "Shape" }, { OscHarm, "Harmonics" }, { OscCut, "Cutoff" }, { OscFM, "FM" }, { OscDetune, "Detune" }, { OscEnv, "Tone Env" }, { OscSub, "Sub" }, { OscVol, "Volume" } }, OscOn), 0, 0, sw, h1);
    g->put (new Section (p, "NOISE", engine[3], 3, L { { NseType, "Type" }, { NseColor, "Color" }, { NseDens, "Density" }, { NseCut, "Filter" }, { NseRes, "Resonance" }, { NseTurb, "Turbulence" }, { NseMod, "Modulation" }, { NseInst, "Instability" }, { NseVol, "Volume" } }, NseOn), 0, h1 + 8, sw, h1);
    const int rx = 1080 - sw; g->put (new Section (p, "RESONATOR", engine[1], 3, L { { ResMat, "Material" }, { ResMode, "Mode" }, { ResExc, "Excitation" }, { ResDecay, "Decay" }, { ResBright, "Brightness" }, { ResDamp, "Damping" }, { ResInh, "Inharmonic" }, { ResSize, "Body Size" }, { ResVol, "Volume" } }, ResOn), rx, 0, sw, h1);
    g->put (new Section (p, "GRANULAR", engine[2], 3, L { { GrnMode, "Mode" }, { GrnSrc, "Source" }, { GrnPitch, "Pitch" }, { GrnSize, "Size" }, { GrnDens, "Density" }, { GrnPos, "Position" }, { GrnRand, "Random" }, { GrnTex, "Texture" }, { GrnVol, "Volume" } }, GrnOn), rx, h1 + 8, sw, h1);
    const int cx = sw + 8, cw = rx - 8 - cx; g->put (new MorphPad (p), cx, 0, cw, 352);
    g->put (new Backing ("", amber), cx, 360, cw, 84); auto row = [&] (std::vector<std::pair<int, const char*>> v, int y, int h) { const int w = (cw - 12) / (int) v.size(); int x = cx + 6; for (auto& i : v) { g->put (new Control (p, i.first, i.first >= Timbre ? terracotta : amber, i.second), x + 2, y, w - 4, h); x += w; } };
    row ({ { MorphDepth, "Depth" }, { MorphSpeed, "Speed" }, { MorphChar, "Character" }, { MorphCplx, "Complexity" }, { MorphSmooth, "Smoothing" }, { Timbre, "Timbre" }, { Texture, "Texture" }, { Dynamics, "Dynamics" } }, 365, 75);
    g->put (new MemoryPanel (p), cx, 452, cw, 70);
    g->put (new Backing ("", amber), cx, 530, cw, 70); int x = cx + 8; auto cell = [&] (int i, const char* n, int w, int y = 536, int h = 60) { g->put (new Control (p, i, amber, n), x, y, w, h); x += w + 4; };
    cell (M1Mode, "Motion Mode", 86, 546, 44); cell (M1Dest, "Moves", 88, 546, 44); cell (M1Speed, "Speed", 54); cell (M1Depth, "Depth", 50); cell (VoiceMode, "Voice Mode", 76, 546, 44); cell (Glide, "Glide", 48); cell (AmpA, "Attack", 48);
    return g;
}
std::unique_ptr<Page> enginePage (MorphosProcessor& p) {
    auto g = std::make_unique<Page>(); const int w = 536, r = 544;
    g->put (new Section (p, "OSCILLATOR", engine[0], 7, L { { OscWave, 0 }, { OscFreq, 0 }, { OscOct, 0 }, { OscTune, 0 }, { OscFine, 0 }, { OscPW, 0 }, { OscShape, 0 }, { OscHarm, 0 }, { OscFM, "FM Amt" }, { OscRatio, 0 }, { OscPM, "PM Amt" }, { OscAM, "AM Amt" }, { OscUni, "Unison" }, { OscSpread, "Spread" }, { OscDetune, 0 }, { OscSub, 0 }, { OscCut, "Cutoff" }, { OscRes, "Resonance" }, { OscEnv, 0 }, { -1, 0 }, { OscVol, "Volume" } }, OscOn), 0, 0, w, 290);
    g->put (new Section (p, "GRANULAR", engine[2], 7, L { { GrnMode, "Mode" }, { GrnSrc, "Source" }, { GrnSize, "Size" }, { GrnDens, "Density" }, { GrnPitch, "Pitch" }, { GrnPos, "Position" }, { GrnDir, "Direction" }, { GrnJit, "Jitter" }, { GrnRand, "Random" }, { GrnSpread, "Spread" }, { GrnWin, "Window" }, { GrnTex, "Texture" }, { GrnFb, "Feedback" }, { GrnVol, "Volume" }, { GrnSeed, "Seed" } }, GrnOn), 0, 298, w, 302);
    g->put (new Section (p, "RESONATOR", engine[1], 7, L { { ResMat, 0 }, { ResMode, "Mode" }, { ResTune, "Tune" }, { ResExc, 0 }, { ResPos, "Strike Pos" }, { ResBright, 0 }, { ResSize, 0 }, { ResReso, 0 }, { ResInh, "Inharmonic" }, { ResDamp, 0 }, { ResDecay, "Decay" }, { ResDens, 0 }, { ResSpread, 0 }, { ResVol, "Volume" } }, ResOn), r, 0, w, 196);
    g->put (new Section (p, "NOISE", engine[3], 7, L { { NseType, "Type" }, { NseColor, "Color" }, { NseDens, "Density" }, { NseCut, "Filter" }, { NseRes, "Resonance" }, { NseMod, "Modulation" }, { -1, 0 }, { NseRate, 0 }, { NseShape, 0 }, { NseTurb, 0 }, { NseInst, 0 }, { -1, 0 }, { -1, 0 }, { NseVol, "Volume" } }, NseOn), r, 204, w, 196);
    g->put (new Backing ("ENGINE MIXER", alu), r, 408, w - 208, 192); const char* n[4] = { "Osc", "Res", "Grain", "Noise" };
    for (int e = 0; e < 4; ++e) { const int y = 438 + e * 39; auto* l = g->put (new Label ({}, n[e]), r + 12, y + 6, 44, 24); l->setFont (font (12.5f, true)); l->setColour (Label::textColourId, engine[e]); g->put (new Control (p, chanParam (e, ChPan), engine[e], "Pan", true), r + 62, y + 2, 76, 35); g->put (new Control (p, chanParam (e, ChSend), engine[e], "Send", true), r + 152, y + 2, 76, 35); g->put (new Control (p, chanParam (e, ChMute), terracotta, "M"), r + 240, y + 6, 38, 24); g->put (new Control (p, chanParam (e, ChSolo), amber, "S"), r + 282, y + 6, 38, 24); }
    g->put (new Section (p, "AMP ENVELOPE", alu, 3, L { { AmpA, "Attack" }, { AmpD, "Decay" }, { AmpS, "Sustain" }, { AmpR, "Release" }, { AmpVel, "Velocity" }, { -1, 0 } }), r + w - 200, 408, 200, 192);
    return g;
}
std::unique_ptr<Page> morphPage (MorphosProcessor& p) {
    auto g = std::make_unique<Page>(); g->put (new MorphPad (p), 0, 0, 392, 296);
    g->put (new Section (p, "SOURCE MORPH", amber, 6, L { { MorphX, "X" }, { MorphY, "Y" }, { MorphSrc, "Amount" }, { MorphCouple, "Coupling" }, { MorphDepth, "Depth" }, { MorphChar, "Character" }, { MorphCplx, "Complexity" }, { MorphSmooth, "Smoothing" }, { MorphSpeed, "Speed" } }), 0, 304, 392, 188);
    g->put (new MemoryPanel (p), 0, 500, 392, 100);
    g->put (new Section (p, "TIMBRE MORPH", engine[0], 9, L { { Timbre, "Position" }, { TWave, 0 }, { THarm, 0 }, { TBright, 0 }, { TReso, 0 }, { TInh, "Inharmonic" }, { TDens, "Density" }, { TEmph, "Emphasis" }, { TMove, "Movement" } }), 400, 0, 680, 106);
    g->put (new Section (p, "TEXTURE MORPH", engine[2], 8, L { { Texture, "Position" }, { XDens, "Grain Dens" }, { XSize, "Grain Size" }, { XNoise, "Noise" }, { XRand, "Random" }, { XCplx, "Complexity" }, { XIrr, "Irregular" }, { XMicro, "Micro Mod" } }), 400, 114, 680, 106);
    g->put (new Section (p, "DYNAMICS MORPH", engine[1], 9, L { { Dynamics, "Position" }, { DAtt, 0 }, { DDec, 0 }, { DSus, 0 }, { DRel, 0 }, { DTrans, 0 }, { DExc, 0 }, { DDamp, 0 }, { DEnergy, "Energy" } }), 400, 228, 680, 106);
    auto mot = [&] (int b, const char* t, int x) { auto o = [b] (int e) { return b + e - M1Dest; }; g->put (new Section (p, t, terracotta, 4, L { { o (M1Mode), "Mode" }, { o (M1Dest), "Moves" }, { o (M1Dir), "Direction" }, { o (M1Rate), "Sync Rate" }, { o (M1Speed), "Speed" }, { o (M1Depth), "Depth" }, { o (M1Phase), "Phase" }, { o (M1Sync), "Sync" }, { o (M1Shape), "Shape" }, { o (M1Smooth), "Smoothing" }, { o (M1Rand), "Random" } }), x, 342, 336, 258); };
    mot (M1Dest, "MOTION 1", 400); mot (M2Dest, "MOTION 2", 744); return g;
}
std::unique_ptr<Page> modPage (MorphosProcessor& p) {
    auto g = std::make_unique<Page>(); auto lfo = [&] (int b, const char* t, int y) { auto o = [b] (int e) { return b + e - L1Wave; }; g->put (new Section (p, t, amber, 6, L { { o (L1Wave), "Wave" }, { o (L1Rate), "Rate" }, { o (L1Sync), "Sync" }, { o (L1Div), "Division" }, { o (L1Phase), "Phase" }, { o (L1Depth), "Depth" } }), 0, y, 440, 106); }; lfo (L1Wave, "LFO 1", 0); lfo (L2Wave, "LFO 2", 114);
    auto env = [&] (int b, const char* t, int x) { g->put (new Section (p, t, terracotta, 4, L { { b, "Attack" }, { b + 1, "Decay" }, { b + 2, "Sustain" }, { b + 3, "Release" } }), x, 228, 216, 106); auto* v = g->put (new EnvelopeView (p, b, terracotta), x + 84, 233, 122, 22); (void) v; }; env (E1A, "ENV 1", 0); env (E2A, "ENV 2", 224);
    g->put (new Section (p, "RANDOM / S&H", engine[1], 5, L { { RndRate, "Rnd Rate" }, { RndSmooth, "Smooth" }, { SHRate, "S&H Rate" }, { SHSync, "Sync" }, { SHDiv, "S&H Div" } }), 0, 342, 440, 106);
    g->put (new Section (p, "VOICE", alu, 9, L { { VoiceMode, "Mode" }, { VoiceMax, "Voices" }, { VoiceUni, "Uni Count" }, { VoiceUniDet, "Uni Detune" }, { Glide, "Glide" }, { Porta, "Porta" }, { Priority, "Priority" }, { Legato, "Legato" }, { BendRange, "Bend" } }), 0, 456, 632, 144);
    g->put (new Section (p, "MPE", alu, 3, L { { MpeZone, "Zone" }, { MpeChans, "Channels" }, { MpeBend, "Bend" } }, MpeOn), 640, 456, 212, 144); g->put (new Section (p, "GLOBAL", alu, 3, L { { Quality, "Quality" }, { MasterWidth, "Width" }, { ClipOn, "Protect" } }), 860, 456, 220, 144);
    g->put (new Backing ("MODULATION MATRIX", amber), 448, 0, 632, 448); const int xs[5] = { 486, 612, 748, 868, 974 }, ws[5] = { 122, 132, 112, 102, 98 }; const char* hd[5] = { "Source", "Destination", "Amount", "Polarity", "Curve" };
    for (int f = 0; f < 5; ++f) { auto* l = g->put (new Label ({}, hd[f]), xs[f], 28, ws[f], 16); l->setFont (font (12)); l->setColour (Label::textColourId, dim); }
    for (int s = 0; s < 12; ++s) { const int y = 49 + s * 33; auto* l = g->put (new Label ({}, String (s + 1)), 456, y, 28, 24); l->setFont (font (12.5f, true)); l->setColour (Label::textColourId, dim); for (int f = 0; f < 5; ++f) g->put (new Control (p, mtxParam (s, f), amber, " ", f == MxAmt), xs[f], y, ws[f], 24); }
    return g;
}
std::unique_ptr<Page> seqPage (MorphosProcessor& p) {
    auto g = std::make_unique<Page>(); g->put (new Backing ("16-STEP SEQUENCER", amber), 0, 0, 1080, 380); auto* grid = new StepGrid (p); g->put (grid, 14, 32, 1054, 340);
    auto btn = [&] (const char* t, int x, std::function<void()> f) { auto* b = g->put (new TextButton (t), x, 5, 92, 22); b->onClick = std::move (f); }; btn ("Randomize", 876, [grid] { grid->randomise(); }); btn ("Clear", 974, [grid] { grid->clear(); });
    g->put (new Section (p, "SEQUENCER", amber, 5, L { { SeqOn, "Notes" }, { SeqMorph, "Morph" }, { SeqFree, "Free Run" }, { SeqReset, "Reset" }, { SeqRate, "Step Rate" }, { SeqDir, "Direction" }, { SeqLen, "Length" }, { SeqSwing, "Swing" }, { SeqRand, "Random" }, { Bpm, "Tempo" } }), 0, 388, 480, 212);
    g->put (new Section (p, "ARPEGGIATOR", terracotta, 6, L { { ArpMode, "Mode" }, { ArpDiv, "Division" }, { ArpSync, "Sync" }, { ArpRate, "Free Rate" }, { ArpOct, "Octaves" }, { ArpGate, "Gate" }, { ArpSwing, "Swing" }, { ArpVel, "Fixed Vel" }, { ArpHold, "Hold" }, { ArpRetrig, "Retrigger" } }, ArpOn), 488, 388, 592, 212); return g;
}
std::unique_ptr<Page> fxPage (MorphosProcessor& p) {       // signal order, left to right, top to bottom
    auto g = std::make_unique<Page>(); const int w = 354, h = 230, y2 = 238;
    g->put (new Section (p, "1  MULTIMODE FILTER", amber, 3, L { { FltMode, "Mode" }, { FltCut, 0 }, { FltRes, 0 }, { FltDrive, 0 }, { FltMorph, "Morph" }, { FltMix, 0 } }, FltOn), 0, 0, w, h); g->put (new Section (p, "2  SATURATION", terracotta, 3, L { { SatMode, "Mode" }, { SatDrive, 0 }, { SatMix, 0 } }, SatOn), 363, 0, w, h); g->put (new Section (p, "3  DIMENSION / CHORUS", engine[1], 3, L { { ChoRate, 0 }, { ChoDepth, 0 }, { ChoWidth, 0 }, { ChoFb, 0 }, { ChoMix, 0 } }, ChoOn), 726, 0, w, h);
    g->put (new Section (p, "4  SPECTRAL DELAY", amber, 5, L { { DlySync, "Sync" }, { DlyDiv, "Division" }, { DlyTime, "Time" }, { DlyFb, 0 }, { DlyShift, "Spec Shift" }, { DlyFilter, 0 }, { DlyDiff, 0 }, { DlyMix, 0 } }, DlyOn), 0, y2, w, h); g->put (new Section (p, "5  SHIMMER", terracotta, 3, L { { ShmPitch, 0 }, { ShmFb, 0 }, { ShmDiff, 0 }, { ShmDecay, 0 }, { ShmMix, 0 } }, ShmOn), 363, y2, w, h); g->put (new Section (p, "6  MORPH REVERB", engine[1], 4, L { { RevSize, 0 }, { RevDecay, 0 }, { RevPre, 0 }, { RevDamp, 0 }, { RevDiff, 0 }, { RevWidth, 0 }, { RevMix, 0 } }, RevOn), 726, y2, w, h);
    g->put (new Section (p, "MASTER", alu, 8, L { { chanParam (0, ChSend), "Osc Send" }, { chanParam (1, ChSend), "Res Send" }, { chanParam (2, ChSend), "Grain Send" }, { chanParam (3, ChSend), "Noise Send" }, { PatchGain, 0 }, { MasterVol, "Volume" }, { MasterWidth, "Width" }, { ClipOn, "Protect" } }), 0, 476, 1080, 124); return g;
}
struct Meter : Component, private Timer {
    MorphosProcessor& p; explicit Meter (MorphosProcessor& q) : p (q) { startTimerHz (30); setInterceptsMouseClicks (false, false); } void timerCallback() override { repaint(); }
    void paint (Graphics& g) override { auto r = getLocalBounds().toFloat(); const float v[2] = { p.engine.peakL(), p.engine.peakR() }; for (int c = 0; c < 2; ++c) { auto b = r.removeFromTop (r.getHeight() / (float) (2 - c)).reduced (0, 1.5f); g.setColour (well); g.fillRect (b); const float n = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (v[c], -60.0f) + 60) / 60); g.setColour (n > 0.95f ? terracotta.brighter (0.3f) : amber); g.fillRect (b.withWidth (b.getWidth() * n)); g.setColour (bg); for (int i = 1; i < 12; ++i) g.fillRect (b.getX() + b.getWidth() * (float) i / 12, b.getY(), 1.0f, b.getHeight()); } }
};
}

// ------------------------------------------------------------------ Preset browser
struct MorphosEditor::PresetPage : Component, private ListBoxModel {
    MorphosProcessor& p; ListBox cats, list; TextEditor search, name, desc, author; ComboBox cat; TextButton save { "Save preset" }, import { "Import..." }, exportB { "Export..." }, del { "Delete" }; Label status; std::vector<Preset> user; std::vector<File> files; std::vector<int> shown; int category = 0; std::unique_ptr<FileChooser> chooser; String confirm;
    struct Cats : ListBoxModel { PresetPage& o; explicit Cats (PresetPage& x) : o (x) {} int getNumRows() override { return 10; } static String title (int r) { return r == 0 ? "All presets" : r == 9 ? "User" : kCategories[r - 1]; } String getNameForRow (int r) override { return title (r); } void paintListBoxItem (int r, Graphics& g, int w, int h, bool sel) override { if (sel) { g.setColour (terracotta); g.fillRect (0, 0, w, h); } g.setColour (sel ? Colours::white : text); g.setFont (font (13.5f)); g.drawText (title (r), 12, 0, w - 50, h, Justification::centredLeft); int n = r == 9 ? (int) o.user.size() : 0; if (r < 9) for (auto& x : factoryPresets()) n += r == 0 || x.category == kCategories[r - 1]; g.setColour (sel ? Colours::white : dim); g.setFont (font (12)); g.drawText (String (n), 0, 0, w - 10, h, Justification::centredRight); } void selectedRowsChanged (int r) override { if (r >= 0) { o.category = r; o.filter(); } } } catModel { *this };
    explicit PresetPage (MorphosProcessor& q) : p (q) {
        for (auto* c : std::initializer_list<Component*> { &cats, &list, &search, &name, &desc, &author, &cat, &save, &import, &exportB, &del, &status }) addAndMakeVisible (c);
        cats.setModel (&catModel); cats.setRowHeight (30); list.setModel (this); list.setRowHeight (28); for (auto* e : { &search, &name, &desc, &author }) { e->setFont (font (14)); e->setIndents (8, 6); } desc.setMultiLine (true); search.setTextToShowWhenEmpty ("Search name, category or description", dim); name.setTextToShowWhenEmpty ("Preset name", dim); desc.setTextToShowWhenEmpty ("Description", dim); author.setTextToShowWhenEmpty ("Author", dim); search.onTextChange = [this] { filter(); };
        for (int i = 0; i < 8; ++i) cat.addItem (kCategories[i], i + 1); cat.setSelectedId (1); status.setFont (font (13)); status.setColour (Label::textColourId, amber);
        save.onClick = [this] { const auto target = MorphosProcessor::userPresetFolder().getChildFile (File::createLegalFileName (name.getText().trim()) + ".morphos"); if (name.getText().trim().isNotEmpty() && target.existsAsFile() && confirm != name.getText()) { confirm = name.getText(); status.setText ("That name exists. Save again to replace it.", dontSendNotification); return; } confirm.clear();
            if (p.saveUserPreset (name.getText(), cat.getText(), desc.getText(), author.getText())) { status.setText ("Saved \"" + name.getText().trim() + "\"", dontSendNotification); refresh(); } else status.setText (name.isEmpty() ? "Give the preset a name first" : "The preset folder is not writable", dontSendNotification); };
        import.onClick = [this] { chooser = std::make_unique<FileChooser> ("Import a MORPHOS preset", File(), "*.morphos"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { const auto f = c.getResult(); if (f == File()) return; if (p.loadPresetFile (f)) { status.setText ("Loaded " + f.getFileNameWithoutExtension(), dontSendNotification); sync(); } else status.setText ("That file is not a MORPHOS preset", dontSendNotification); }); };
        exportB.onClick = [this] { chooser = std::make_unique<FileChooser> ("Export preset", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (File::createLegalFileName (p.presetName) + ".morphos"), "*.morphos"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { const auto f = c.getResult(); if (f != File()) status.setText (p.writePresetFile (f, p.presetName, p.presetCategory, p.presetInfo, author.getText()) ? "Exported " + f.getFileName() : "Could not write that file", dontSendNotification); }); };
        del.onClick = [this] { const int r = list.getSelectedRow(); if (r < 0 || shown[(size_t) r] < factoryCount()) { status.setText ("Factory presets cannot be deleted", dontSendNotification); return; } files[(size_t) (shown[(size_t) r] - factoryCount())].moveToTrash(); status.setText ("Moved to the system trash", dontSendNotification); refresh(); };
        refresh(); cats.selectRow (0); sync();
    }
    ~PresetPage() override { list.setModel (nullptr); cats.setModel (nullptr); }
    static int factoryCount() { return (int) factoryPresets().size(); }
    const Preset& at (int i) const { return i < factoryCount() ? factoryPresets()[(size_t) i] : user[(size_t) (i - factoryCount())]; }
    void refresh() { user.clear(); files.clear(); for (auto& f : MorphosProcessor::userPresetFolder().findChildFiles (File::findFiles, false, "*.morphos")) if (auto x = MorphosProcessor::readPreset (f)) { user.push_back (*x); files.push_back (f); } cats.repaint(); filter(); }
    void filter() { shown.clear(); const auto s = search.getText().trim(); for (int i = 0; i < factoryCount() + (int) user.size(); ++i) { const auto& x = at (i); if (category == 9 ? x.factory : category > 0 && (! x.factory || x.category != kCategories[category - 1])) continue; if (s.isNotEmpty() && ! String (x.name + " " + x.category + " " + x.description).containsIgnoreCase (s)) continue; shown.push_back (i); } list.updateContent(); list.repaint(); }
    void sync() { name.setText (p.presetName, false); desc.setText (p.presetInfo, false); for (int i = 0; i < 8; ++i) if (p.presetCategory == kCategories[i]) cat.setSelectedId (i + 1, dontSendNotification); list.repaint(); }
    int getNumRows() override { return (int) shown.size(); }
    String getNameForRow (int r) override { return r < (int) shown.size() ? String (at (shown[(size_t) r]).name) : String(); }
    void paintListBoxItem (int r, Graphics& g, int w, int h, bool sel) override { if (r >= (int) shown.size()) return; const auto& x = at (shown[(size_t) r]); const bool cur = p.presetName == String (x.name); if (sel) { g.setColour (panelHi.brighter (0.1f)); g.fillRect (0, 0, w, h); } g.setColour (cur ? amber : text); g.setFont (font (14, cur)); g.drawText (x.name, 12, 0, 230, h, Justification::centredLeft); g.setColour (dim); g.setFont (font (12.5f)); g.drawText (x.factory ? String (x.category) : "User - " + String (x.category), 246, 0, w - 256, h, Justification::centredLeft); }
    void selectedRowsChanged (int r) override { if (r >= 0 && r < (int) shown.size()) { p.loadPreset (at (shown[(size_t) r])); status.setText ({}, dontSendNotification); sync(); } }
    void step (int d) { int cur = -1; for (int i = 0; i < (int) shown.size(); ++i) if (p.presetName == String (at (shown[(size_t) i]).name)) cur = i; if (shown.empty()) return; const int n = cur < 0 ? 0 : (cur + d + (int) shown.size()) % (int) shown.size(); if (n == list.getSelectedRow()) selectedRowsChanged (n); else list.selectRow (n); }
    void paint (Graphics& g) override { drawPanel (g, { 0, 0, 210, 600 }, "CATEGORIES", amber); drawPanel (g, { 218, 0, 520, 600 }, "PRESETS", amber); drawPanel (g, { 746, 0, 334, 600 }, "CURRENT PRESET", terracotta); g.setColour (dim); g.setFont (font (12)); int y = 38; for (auto* s : { "Name", "Category", "Author", "Description" }) { g.drawText (s, 762, y, 200, 16, Justification::centredLeft); y += 60; } }
    void resized() override { cats.setBounds (8, 34, 194, 320); search.setBounds (320, 4, 410, 26); list.setBounds (226, 36, 504, 556); name.setBounds (762, 56, 302, 30); cat.setBounds (762, 116, 302, 30); author.setBounds (762, 176, 302, 30); desc.setBounds (762, 236, 302, 120); save.setBounds (762, 370, 302, 34); import.setBounds (762, 414, 96, 28); exportB.setBounds (865, 414, 96, 28); del.setBounds (968, 414, 96, 28); status.setBounds (758, 452, 310, 40); }
};

// ------------------------------------------------------------------ Canvas: header, tabs, page, keyboard
struct MorphosEditor::Canvas : Component {
    MorphosEditor& ed; MorphosProcessor& p; std::unique_ptr<Component> page; int current = -1; OwnedArray<TextButton> tabs; TextButton prev { "<" }, next { ">" }, preset, panic { "Panic" }, scale { "100%" }; Meter meter; Control vol; MidiKeyboardComponent keys; String info; Image brushed;
    Canvas (MorphosEditor& e, MorphosProcessor& q) : ed (e), p (q), meter (q), vol (q, MasterVol, amber, "Master", true), keys (q.keyboard, MidiKeyboardComponent::horizontalKeyboard) {
        const char* n[7] = { "MAIN", "ENGINES", "MORPH", "MODULATION", "SEQUENCER", "EFFECTS", "PRESETS" }; for (int i = 0; i < 7; ++i) { auto* b = tabs.add (new TextButton (n[i])); addAndMakeVisible (b); b->onClick = [this, i] { show (i); }; }
        for (auto* c : std::initializer_list<Component*> { &prev, &next, &preset, &panic, &scale, &meter, &vol, &keys }) addAndMakeVisible (c);
        prev.setTitle ("Previous preset"); next.setTitle ("Next preset"); prev.onClick = [this] { ed.stepPreset (-1); }; next.onClick = [this] { ed.stepPreset (1); }; preset.onClick = [this] { show (current == 6 ? 0 : 6); }; preset.setTooltip ("Open the preset browser"); panic.setTooltip ("Stop every note"); panic.onClick = [this] { p.keyboard.allNotesOff (0); p.engine.requestPanic(); };
        scale.onClick = [this] { PopupMenu m; for (int s : { 75, 100, 125, 150 }) m.addItem (s, String (s) + "%", true, roundToInt (p.uiScale * 100) == s); m.showMenuAsync (PopupMenu::Options().withTargetComponent (scale), [c = SafePointer<Canvas> (this)] (int r) { if (c && r) c->ed.setScale ((float) r / 100.0f); }); };
        keys.setAvailableRange (24, 107); keys.setKeyWidth (22); keys.setScrollButtonsVisible (false); keys.setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffc9c8c4)); keys.setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff1c1d1f)); keys.setColour (MidiKeyboardComponent::keyDownOverlayColourId, amber.withAlpha (0.8f)); keys.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, amber.withAlpha (0.25f)); keys.setColour (MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);
        // Brushed aluminium header strip
        brushed = Image (Image::RGB, W, 54, false); Rng r; r.seed (8); for (int y = 0; y < 54; ++y) { const float row = r.bi() * 0.018f; float z = 0; for (int x = 0; x < W; ++x) { z = z * 0.97f + r.bi() * 0.006f; const float v = 0.215f - 0.05f * (float) y / 54 + row + z; brushed.setPixelAt (x, y, Colour::fromFloatRGBA (v, v * 1.01f, v * 1.035f, 1)); } }
        setSize (W, H);
    }
    void show (int i) {
        if (i == current) return; current = i; page.reset();
        switch (i) { case 0: page = mainPage (p); break; case 1: page = enginePage (p); break; case 2: page = morphPage (p); break; case 3: page = modPage (p); break; case 4: page = seqPage (p); break; case 5: page = fxPage (p); break; default: page = std::make_unique<PresetPage> (p); }
        addAndMakeVisible (*page); page->setBounds (10, 88, 1080, 602); for (int k = 0; k < 7; ++k) tabs[k]->setToggleState (k == i, dontSendNotification);
    }
    void resized() override {
        prev.setBounds (232, 13, 28, 28); preset.setBounds (264, 13, 268, 28); next.setBounds (536, 13, 28, 28); meter.setBounds (838, 14, 90, 13); vol.setBounds (706, 8, 118, 38); panic.setBounds (980, 13, 54, 28); scale.setBounds (1038, 13, 52, 28);
        for (int i = 0; i < 7; ++i) tabs[i]->setBounds (10 + i * 110, 59, 106, 23); keys.setBounds (10, 698, 1080, 56);
    }
    void paint (Graphics& g) override {
        g.fillAll (bg); g.drawImageAt (brushed, 0, 0); g.setColour (terracotta); g.fillRect (0, 53, W, 2); g.setColour (text); g.setFont (titleFont (34)); g.drawText ("MORPHOS", 14, 6, 150, 42, Justification::centredLeft); g.setColour (dim.brighter (0.2f)); g.setFont (font (10.5f)); g.drawMultiLineText ("The Transformative\nSound Engine", 134, 25, 100);
        g.setColour (dim.brighter (0.15f)); g.setFont (font (11.5f)); g.drawText (info, 838, 29, 140, 16, Justification::centredLeft); if (current >= 0) { g.setColour (dim); g.setFont (font (12)); g.drawText (p.presetInfo, 784, 59, 306, 23, Justification::centredRight, true); }
    }
};

MorphosEditor::MorphosEditor (MorphosProcessor& p) : AudioProcessorEditor (p), proc (p) { setLookAndFeel (&look); canvas = std::make_unique<Canvas> (*this, p); addAndMakeVisible (*canvas); canvas->show (0); setScale (p.uiScale); startTimerHz (10); }
MorphosEditor::~MorphosEditor() { stopTimer(); canvas.reset(); setLookAndFeel (nullptr); }
void MorphosEditor::showPage (int i) { canvas->show (i); }
void MorphosEditor::setScale (float s) { proc.uiScale = s; canvas->scale.setButtonText (String (roundToInt (s * 100)) + "%"); setSize (roundToInt (W * s), roundToInt (H * s)); resized(); }
void MorphosEditor::resized() { if (canvas) canvas->setTransform (AffineTransform::scale (proc.uiScale)); }
void MorphosEditor::paint (Graphics& g) { g.fillAll (bg); }
void MorphosEditor::timerCallback() {
    const auto& t = proc.engine.tele; const auto s = String (t.voices.load()) + " voices   CPU " + String (roundToInt (proc.load.getLoadAsPercentage())) + "%"; if (s != canvas->info) { canvas->info = s; canvas->repaint (836, 28, 142, 18); }
    if (canvas->preset.getButtonText() != proc.presetName) { canvas->preset.setButtonText (proc.presetName); canvas->repaint (780, 58, 312, 26); }
}
void MorphosEditor::stepPreset (int d) {
    if (auto* pg = dynamic_cast<PresetPage*> (canvas->page.get())) { pg->step (d); return; }
    const auto& f = factoryPresets(); int cur = -1; for (int i = 0; i < (int) f.size(); ++i) if (proc.presetName == String (f[(size_t) i].name)) cur = i; proc.loadPreset (f[(size_t) (cur < 0 ? 0 : (cur + d + (int) f.size()) % (int) f.size())]);
}
