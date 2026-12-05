#include "StationEditor.h"

juce::PropertiesFile& stationSettings()
{
    static juce::PropertiesFile::Options o = []
    {
        juce::PropertiesFile::Options op;
        op.applicationName = "CYBORG STATION"; op.filenameSuffix = ".settings";
        op.folderName = "CYBORG"; op.osxLibrarySubFolder = "Application Support";
        return op;
    }();
    static juce::PropertiesFile pf (o);
    return pf;
}

// ---------------- keyboard ----------------
void KeyboardView::paint (juce::Graphics& g)
{
    const int lo = 24, hi = 108;   // C1 .. C8
    int whites = 0; for (int n = lo; n <= hi; ++n) if (! juce::MidiMessage::isMidiNoteBlack (n)) ++whites;
    const float w = (float) getWidth() / (float) whites, h = (float) getHeight();
    int wi = 0;
    for (int n = lo; n <= hi; ++n)
    {
        if (juce::MidiMessage::isMidiNoteBlack (n)) continue;
        const int st = proc.keyState[(size_t) n].load();
        auto r = juce::Rectangle<float> ((float) wi * w + 0.5f, 0, w - 1, h);
        g.setColour (st == 1 ? th.primary : st == 2 ? th.secondary : juce::Colour (0xffe8e4dc)); g.fillRoundedRectangle (r, 2);
        if (n % 12 == 0) { g.setColour (juce::Colours::black.withAlpha (0.45f)); g.setFont (juce::FontOptions (h * 0.13f)); g.drawText (daw::note (n), r.removeFromBottom (h * 0.2f), juce::Justification::centred); }
        ++wi;
    }
    wi = 0;
    for (int n = lo; n <= hi; ++n)
    {
        if (! juce::MidiMessage::isMidiNoteBlack (n)) { ++wi; continue; }
        const int st = proc.keyState[(size_t) n].load();
        auto r = juce::Rectangle<float> ((float) wi * w - w * 0.32f, 0, w * 0.64f, h * 0.6f);
        g.setColour (st == 1 ? th.primary.darker (0.2f) : st == 2 ? th.secondary.darker (0.2f) : juce::Colour (0xff15151a)); g.fillRoundedRectangle (r, 2);
    }
}

// ---------------- editor ----------------
void StationEditor::knob (Knob& k, const juce::String& id, const juce::String& label, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
    k.l.setText (label, juce::dontSendNotification); k.l.setJustificationType (juce::Justification::centred);
    k.l.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
    k.a = std::make_unique<SA> (proc.apvts, id, k.s);
    k.s.setTooltip (tip); paramOf[&k.s] = id;
}
void StationEditor::combo (juce::ComboBox& c, std::unique_ptr<CA>& a, const juce::String& id, const juce::StringArray& items, const juce::String& tip)
{
    c.addItemList (items, 1); addAndMakeVisible (c); a = std::make_unique<CA> (proc.apvts, id, c); c.setTooltip (tip); paramOf[&c] = id;
}
void StationEditor::toggle (juce::Button& b, std::unique_ptr<BA>& a, const juce::String& id, const juce::String& tip)
{
    b.setClickingTogglesState (true); addAndMakeVisible (b); a = std::make_unique<BA> (proc.apvts, id, b); b.setTooltip (tip); paramOf[&b] = id;
}

StationEditor::StationEditor (StationProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    look.applyTheme (Theme::get (stationSettings().getIntValue ("theme", 12)));

    // tabs
    for (auto* b : { &tabSound, &tabStation, &tabFx }) { b->setClickingTogglesState (true); b->setRadioGroupId (11); addAndMakeVisible (b); }
    tabSound.onClick = [this] { showPage (0); };
    tabStation.onClick = [this] { showPage (1); };
    tabFx.onClick = [this] { showPage (2); };
    tabSound.setTooltip ("SOUND: browse 160 sounds and shape them");
    tabStation.setTooltip ("PROGRESSION: chords, rhythm, arp and melody");
    tabFx.setTooltip ("The full CYBORG multi-FX rack that STATION plays through");

    // header
    toggle (playBtn, playAtt, "play", "PLAY: runs the progression (follows your DAW when it plays, or its own clock when stopped). Holding any MIDI key also plays it");
    combo (modeBox, modeAtt, "mode", { "Progression", "Chord Keys" }, "Progression: plays your 8 chords in time.  Chord Keys: each key you play becomes the in-key chord for that note");
    themeBox.addItemList (Theme::names(), 1); themeBox.setTooltip ("Colour skin");
    themeBox.setSelectedId (stationSettings().getIntValue ("theme", 12) + 1, juce::dontSendNotification);
    themeBox.onChange = [this] { const int i = themeBox.getSelectedId() - 1; if (i == 6) return; stationSettings().setValue ("theme", i); stationSettings().saveIfNeeded(); look.applyTheme (Theme::get (i)); applyTheme(); };
    addAndMakeVisible (themeBox);
    dawBox.addItemList (daw::names(), 1); dawBox.setSelectedId (daw::current() + 1, juce::dontSendNotification);
    dawBox.setTooltip ("Your DAW: note names match its piano roll (FL Studio calls middle C 'C5', Ableton 'C3')");
    dawBox.onChange = [this] { daw::set (dawBox.getSelectedId() - 1); repaint(); };
    addAndMakeVisible (dawBox);

    // progression
    combo (keyBox, keyAtt, "key", station::noteNames(), "Key of the song");
    combo (scaleBox, scaleAtt, "scale", station::scaleNames(), "Scale. Minor and Harmonic Minor = dark (drill/trap). Phrygian = extra dark. Dorian = G-funk. Major = R&B/Afro/pop");
    combo (genreBox, genreAtt, "genre", station::genres(), "Genre for GENERATE");
    juce::StringArray presets; for (auto& b : station::bank()) presets.add (b.name);
    presetBox.addItemList (presets, 1); presetBox.setTextWhenNothingSelected ("Progressions..."); presetBox.setTooltip ("Classic progressions by genre");
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.loadProgression (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (generateBtn); generateBtn.setTooltip ("Write a new progression in the chosen genre's style");
    generateBtn.onClick = [this] { proc.generateProgression(); presetBox.setSelectedId (0, juce::dontSendNotification); };
    combo (lenBox, lenAtt, "prog_len", { "4 chords", "8 chords" }, "How many chords in the loop");
    combo (chordLenBox, chordLenAtt, "chord_len", StationProcessor::chordLengths, "How long each chord lasts");
    combo (extBox, extAtt, "ext", station::extNames(), "Chord type: triads, 7ths (smoother, R&B), 9ths (lush), add9, power (rage), sus4");
    combo (voicingBox, voicingAtt, "voicing", station::voicingNames(), "Close = tight, Open = spread (drop-2), Wide = big and cinematic");
    toggle (smoothBtn, smoothAtt, "smooth", "Smooth voice leading: each chord picks the inversion closest to the last one, like a real keyboard player");
    toggle (bassBtn, bassAtt, "bass", "Adds the root note an octave below");
    knob (octaveK, "octave", "OCTAVE", "Move the chords up or down");
    for (int i = 0; i < StationProcessor::maxChords; ++i)
    {
        combo (degBox[(size_t) i], degAtt[(size_t) i], StationProcessor::slotParam ("deg", i), { "I", "II", "III", "IV", "V", "VI", "VII" }, "Which chord of the scale (I = home)");
        combo (qualBox[(size_t) i], qualAtt[(size_t) i], StationProcessor::slotParam ("qual", i), station::qualityNames(), "Auto = the chord that fits the scale. Or force Major / Minor / Dim / Sus / Power");
    }

    // play
    knob (strumK, "strum", "STRUM", "Roll the chord notes like a guitar or harpist");
    knob (gateK, "gate", "GATE", "How long notes hold (short = stabs)");
    knob (swingK, "swing", "SWING", "Push every other 16th late for groove");
    knob (humanK, "humanize", "HUMANIZE", "Small changes in timing and velocity so it sounds played");
    knob (arpOctK, "arp_oct", "ARP OCT", "Arp range in octaves");
    combo (rhythmBox, rhythmAtt, "rhythm", StationProcessor::rhythmNames, "Chord rhythm when the arp is off");
    combo (arpBox, arpAtt, "arp", StationProcessor::arpNames, "Arpeggiator: plays the chord one note at a time");
    combo (arpRateBox, arpRateAtt, "arp_rate", StationProcessor::arpRates, "Arp speed (T = triplets)");

    // sound
    combo (soundBox, soundAtt, "sound", station::soundNames(), "Chord sound (all synthesized inside STATION)");
    knob (toneK, "tone", "TONE", "Dark to bright");
    knob (charK, "character", "CHARACTER", "Changes with the sound");
    knob (attackK, "attack", "ATTACK", "Fade-in time");
    knob (releaseK, "release", "RELEASE", "Fade-out time after a chord ends");
    knob (widthK, "width", "WIDTH", "Stereo spread of the chord notes");
    knob (volumeK, "volume", "VOLUME", "Chord level");

    // melody
    toggle (melOnBtn, melOnAtt, "mel_on", "Adds a melody that follows the chords (Progression mode)");
    addAndMakeVisible (newMelBtn); newMelBtn.setTooltip ("Write a new melody"); newMelBtn.onClick = [this] { proc.newMelody(); };
    combo (melSoundBox, melSoundAtt, "mel_sound", station::soundNames(), "Melody sound (Bells or Dark Piano are classic for drill)");
    knob (densityK, "mel_density", "DENSITY", "Few notes to busy");
    knob (melOctK, "mel_octave", "OCTAVE", "Melody octave");
    knob (melVolK, "mel_volume", "VOLUME", "Melody level");

    // output
    toggle (fxOnBtn, fxOnAtt, "fx_on", "Run STATION's sound through its built-in CYBORG FX rack");
    juce::StringArray fxp = CyborgProcessor::factoryPresetNames();
    fxPresetBox.addItemList (fxp, 1); fxPresetBox.setTextWhenNothingSelected ("CYBORG FX preset..."); fxPresetBox.setTooltip ("Load a CYBORG preset into the built-in rack");
    fxPresetBox.onChange = [this] { if (fxPresetBox.getSelectedId() > 0) proc.fx.loadFactoryPreset (fxPresetBox.getSelectedId() - 1); };
    addAndMakeVisible (fxPresetBox);
    addAndMakeVisible (openFxBtn); openFxBtn.setTooltip ("Open the full CYBORG FX rack"); openFxBtn.onClick = [this] { showFxTab (true); };
    toggle (midiOutBtn, midiOutAtt, "midi_out", "Also send the chords (ch 1) and melody (ch 2) as MIDI to other instruments");
    knob (masterK, "master", "MASTER", "Output level");
    addAndMakeVisible (exportBtn); exportBtn.setTooltip ("Write the progression (+ melody) as a MIDI file, then drag the tile into your DAW's piano roll");
    exportBtn.onClick = [this] { dragTile.file = proc.exportMidi(); dragTile.repaint(); };
    dragTile.emptyText = "MAKE MIDI, then drag"; dragTile.label = "DRAG MIDI TO DAW";
    dragTile.setTooltip ("Drag this MIDI file into FL Studio's piano roll or playlist (click to show the file)");
    addAndMakeVisible (dragTile);
    addAndMakeVisible (keyboard);

    // the CYBORG rack editor lives in the second tab
    fxEditor.reset (proc.fx.createEditor());
    addChildComponent (*fxEditor);
    soundPage = std::make_unique<SoundPage> (proc, look);
    addChildComponent (*soundPage);

    applyTheme();
    setResizable (true, true);
    setResizeLimits (baseW * 3 / 5, baseH * 3 / 5, baseW * 2, baseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    setSize (baseW, baseH);
    showPage (juce::jlimit (0, 2, stationSettings().getIntValue ("page", 0)));
    startTimerHz (30);
}

StationEditor::~StationEditor() { proc.auditionChord (-1, false); soundPage.reset(); fxEditor.reset(); setLookAndFeel (nullptr); }

void StationEditor::showFxTab (bool fx) { showPage (fx ? 2 : 1); }

void StationEditor::showPage (int pg)
{
    page = pg; fxTab = pg == 2;
    tabSound.setToggleState (pg == 0, juce::dontSendNotification);
    tabStation.setToggleState (pg == 1, juce::dontSendNotification);
    tabFx.setToggleState (pg == 2, juce::dontSendNotification);
    for (auto* c : getChildren())
        if (c != &tabSound && c != &tabStation && c != &tabFx && c != fxEditor.get() && c != soundPage.get()) c->setVisible (pg == 1);
    fxEditor->setVisible (pg == 2);
    soundPage->setVisible (pg == 0);
    if (pg == 1) for (int i = 0; i < StationProcessor::maxChords; ++i) { degBox[(size_t) i].setVisible (i < proc.numChords()); qualBox[(size_t) i].setVisible (i < proc.numChords()); }
    stationSettings().setValue ("page", pg);
    repaint();
}

void StationEditor::applyTheme()
{
    for (auto* b : { &playBtn, &generateBtn, &exportBtn, &melOnBtn, &newMelBtn, &fxOnBtn, &openFxBtn, &midiOutBtn, &smoothBtn, &bassBtn, &tabStation, &tabFx })
        b->setColour (juce::TextButton::buttonOnColourId, th.primary);
    tabSound.setColour (juce::TextButton::buttonOnColourId, th.primary);
    if (soundPage) soundPage->applyColours();
    for (auto* k : { &strumK, &gateK, &swingK, &humanK, &arpOctK }) k->s.setColour (juce::Slider::rotarySliderFillColourId, th.secondary);
    for (auto* k : { &toneK, &charK, &attackK, &releaseK, &widthK, &volumeK, &octaveK }) k->s.setColour (juce::Slider::rotarySliderFillColourId, th.primary);
    for (auto* k : { &densityK, &melOctK, &melVolK }) k->s.setColour (juce::Slider::rotarySliderFillColourId, th.tertiary);
    masterK.s.setColour (juce::Slider::rotarySliderFillColourId, th.text);
    for (auto* c : getChildren()) { c->sendLookAndFeelChange(); c->repaint(); }
    repaint();
}

juce::String StationEditor::hintFor (juce::Component* c) const
{
    for (auto* x = c; x != nullptr && x != this; x = x->getParentComponent())
    {
        if (x == fxEditor.get()) return {};
        auto* tc = dynamic_cast<juce::TooltipClient*> (x);
        const auto tip = tc ? tc->getTooltip() : juce::String();
        if (tip.isEmpty()) continue;
        juce::String head, value;
        if (auto it = paramOf.find (x); it != paramOf.end()) if (auto* prm = proc.apvts.getParameter (it->second)) head = prm->getName (40);
        if (auto* s = dynamic_cast<juce::Slider*> (x)) value = s->getTextFromValue (s->getValue());
        else if (auto* cb = dynamic_cast<juce::ComboBox*> (x)) value = cb->getText();
        else if (auto* b = dynamic_cast<juce::Button*> (x); b && b->getClickingTogglesState()) value = b->getToggleState() ? "ON" : "OFF";
        juce::String out; if (head.isNotEmpty()) out << head; if (value.isNotEmpty()) out << (out.isNotEmpty() ? ": " : "") << value;
        out << (out.isNotEmpty() ? "   |   " : "") << tip;
        return out;
    }
    return {};
}

int StationEditor::cardAt (juce::Point<int> pt) const
{
    const float sc = (float) getWidth() / (float) baseW;
    const float x = (float) pt.x / sc, y = (float) pt.y / sc - tabH;
    for (int i = 0; i < proc.numChords(); ++i)
    {
        const juce::Rectangle<float> r (40.0f + (float) i * 152.0f, 190.0f, 146.0f, 86.0f);   // name/roman area of the card
        if (r.contains (x, y)) return i;
    }
    return -1;
}
void StationEditor::mouseDown (const juce::MouseEvent& e) { if (page != 1) return; audition = cardAt (e.getPosition()); if (audition >= 0) proc.auditionChord (audition, true); }
void StationEditor::mouseUp (const juce::MouseEvent&) { if (audition >= 0) proc.auditionChord (-1, false); audition = -1; }

void StationEditor::timerCallback()
{
    glow = std::fmod (glow + 0.03f, juce::MathConstants<float>::twoPi);
    if (page == 0)
    {
        auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
        soundPage->hint = (under != nullptr && soundPage->isParentOf (under)) ? hintFor (under) : (under == soundPage.get() ? soundPage->getTooltip() : juce::String());
        return;
    }
    if (fxTab) return;
    keyboard.repaint();
    for (int i = 0; i < StationProcessor::maxChords; ++i)
    {
        const bool v = i < proc.numChords();
        if (degBox[(size_t) i].isVisible() != v) { degBox[(size_t) i].setVisible (v); qualBox[(size_t) i].setVisible (v); }
    }
    if (const int s = (int) proc.apvts.getRawParameterValue ("sound")->load(); s != lastSound) { lastSound = s; charK.l.setText (station::soundCharacter()[s], juce::dontSendNotification); }
    auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    hintText = (under != nullptr && isParentOf (under)) ? hintFor (under) : juce::String();
    const float sc = (float) getWidth() / (float) baseW;
    repaint (0, 0, getWidth(), juce::roundToInt ((tabH + 400) * sc));
}

void StationEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / (float) baseW;
    g.addTransform (juce::AffineTransform::scale (sc));
    g.fillAll (th.bg);
    // tab bar
    if (th.metal) metal::plate (g, { 0, 0, (float) baseW, (float) tabH }, 0, juce::Colour (0xff1e2024));
    else { g.setColour (th.panel); g.fillRect (0, 0, baseW, tabH); }
    g.setColour (th.metal ? juce::Colours::black : th.line); g.fillRect (0, tabH - 1, baseW, 1);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold)); g.setColour (th.dim.brighter (0.3f));
    static const char* titles[] { "CYBORG STATION  >  SOUND  (160 sounds, 16 engines)", "CYBORG STATION  >  PROGRESSION  (chords, rhythm, melody)",
                                  "CYBORG STATION  >  CYBORG FX RACK (everything STATION plays runs through this)" };
    g.drawText (titles[juce::jlimit (0, 2, page)], 20, 0, 700, tabH, juce::Justification::centredLeft);
    if (page != 1) return;

    g.addTransform (juce::AffineTransform::translation (0.0f, (float) tabH));
    if (th.metal) metal::plate (g, { 0, 0, (float) baseW, (float) pageH }, 0, juce::Colour (0xff2b2e33));
    else
    {
        g.setColour (th.line.withAlpha (0.4f));
        juce::Random rnd (7);
        for (int i = 0; i < 40; ++i)
        { float x = rnd.nextFloat() * baseW, y = rnd.nextFloat() * pageH, len = 30 + rnd.nextFloat() * 90; juce::Path p; p.startNewSubPath (x, y); p.lineTo (x + len, y); p.lineTo (x + len + 14, y + 14); g.strokePath (p, juce::PathStrokeType (1.0f)); }
    }

    // logo: chrome "STATION" with a small CYBORG tag
    {
        juce::GlyphArrangement ga; ga.addLineOfText (juce::FontOptions (40.0f, juce::Font::bold), "STATION", 0, 0);
        juce::Path w; ga.createPath (w);
        const auto b = w.getBounds();
        w.applyTransform (juce::AffineTransform::scale (1.08f, 1.0f).followedBy (juce::AffineTransform::shear (-0.18f, 0)).translated (22.0f - b.getX(), 50.0f - b.getBottom()));
        const auto wb = w.getBounds();
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillPath (w, juce::AffineTransform::translation (3, 3));
        juce::ColourGradient cg (th.text.brighter (0.4f), 0, wb.getY(), th.primary.withMultipliedBrightness (0.8f), 0, wb.getBottom(), false);
        cg.addColour (0.5, th.text.withMultipliedBrightness (0.7f)); cg.addColour (0.53, th.bg.brighter (0.15f)); cg.addColour (0.72, th.primary.withMultipliedBrightness (0.6f));
        g.setGradientFill (cg); g.fillPath (w);
        g.setColour (th.bg.darker (0.5f)); g.strokePath (w, juce::PathStrokeType (1.4f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold)); g.setColour (th.primary);
        g.drawText ("CYBORG", 24, 4, 100, 12, juce::Justification::left);
        g.setColour (th.dim.brighter (0.2f)); g.setFont (juce::FontOptions (11.0f));
        g.drawText ("CHORDS  //  MELODY  //  160 SOUNDS  //  v2.0", 24, 54, 300, 14, juce::Justification::left);
    }
    // hint bar
    {
        const juce::Rectangle<float> bar (380, 60, 880, 19);
        g.setColour (th.bg.withAlpha (0.8f)); g.fillRoundedRectangle (bar, 4);
        g.setColour (th.line.brighter (0.15f)); g.drawRoundedRectangle (bar, 4, 1.0f);
        g.setColour (hintText.isNotEmpty() ? th.text : th.dim); g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (hintText.isNotEmpty() ? hintText : juce::String ("Press PLAY (or hold a MIDI key) to hear the progression. Click a chord name to hear that chord. Hover anything for help."),
                          bar.reduced (10, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
    }

    auto panel = [&] (juce::Rectangle<int> r, juce::String title, juce::Colour c)
    {
        if (th.metal)
        {
            if (title == "NOW PLAYING") metal::screen (g, r.toFloat(), th.primary, true, 0.6f);
            else metal::module (g, r.toFloat(), {}, th.primary, false);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold)); g.setColour (title == "NOW PLAYING" ? th.primary : th.text);
            g.drawText (title, r.getX() + 14, r.getY() + 8, 400, 14, juce::Justification::left);
            return;
        }
        g.setColour (th.panel); g.fillRoundedRectangle (r.toFloat(), 10);
        g.setColour (c.withAlpha (0.6f)); g.drawRoundedRectangle (r.toFloat(), 10, 1.4f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold)); g.setColour (c);
        g.drawText (title, r.getX() + 12, r.getY() + 6, 400, 14, juce::Justification::left);
    };
    panel ({ 20, 90, 1240, 300 }, "PROGRESSION", th.primary);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold)); g.setColour (th.secondary);
    g.drawText (proc.progressionName.isNotEmpty() ? proc.progressionName : juce::String ("Custom progression"), 380, 158, 600, 20, juce::Justification::left);
    panel ({ 20, 402, 400, 250 }, "PLAY  //  RHYTHM + ARP", th.secondary);
    panel ({ 432, 402, 420, 250 }, "SOUND", th.primary);
    panel ({ 864, 402, 396, 250 }, "MELODY", th.tertiary);
    panel ({ 20, 664, 1240, 140 }, "NOW PLAYING", th.primary);
    panel ({ 20, 816, 1240, 72 }, "OUTPUT", th.secondary);

    g.setFont (juce::FontOptions (10.0f, juce::Font::bold)); g.setColour (th.dim.brighter (0.2f));
    const char* labels[] { "KEY", "SCALE", "GENRE", "PROGRESSIONS", "", "CHORDS", "LENGTH", "TYPE", "VOICING" };
    const int lx[] { 40, 114, 268, 402, 706, 820, 924, 1028, 1132 };
    for (int i = 0; i < 9; ++i) g.drawText (labels[i], lx[i], 110, 140, 12, juce::Justification::left);

    // chord cards
    const int playing = proc.playingChord.load();
    for (int i = 0; i < StationProcessor::maxChords; ++i)
    {
        const bool used = i < proc.numChords();
        const auto r = juce::Rectangle<float> (40.0f + (float) i * 152.0f, 188.0f, 146.0f, 194.0f);
        const bool now = used && i == playing;
        g.setColour (now ? th.primary.withAlpha (0.22f) : th.bg.withAlpha (used ? 0.6f : 0.3f)); g.fillRoundedRectangle (r, 8);
        g.setColour (now ? th.primary : th.line.withAlpha (used ? 1.0f : 0.4f)); g.drawRoundedRectangle (r, 8, now ? 2.2f : 1.0f);
        g.setColour (th.dim); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1), (int) r.getX() + 8, (int) r.getY() + 6, 20, 14, juce::Justification::left);
        if (! used) continue;
        g.setColour (now ? th.primary : th.text); g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
        g.drawFittedText (proc.chordName (i), (int) r.getX() + 4, (int) r.getY() + 18, (int) r.getWidth() - 8, 34, juce::Justification::centred, 1);
        g.setColour (th.secondary); g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (proc.chordRoman (i), (int) r.getX(), (int) r.getY() + 54, (int) r.getWidth(), 18, juce::Justification::centred);
        juce::StringArray notes;
        for (int k = 0; k < 8; ++k) { const int nn = proc.chordView[(size_t) i][(size_t) k].load(); if (nn >= 0) notes.add (daw::note (nn)); }
        g.setColour (th.dim.brighter (0.2f)); g.setFont (juce::FontOptions (10.0f));
        g.drawFittedText (notes.joinIntoString (" "), (int) r.getX() + 4, (int) r.getBottom() - 22, (int) r.getWidth() - 8, 16, juce::Justification::centred, 1);
    }

    // now playing: big chord name next to the keyboard
    g.setColour (th.text); g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    const juce::String nowName = playing >= 0 ? proc.chordName (playing) : juce::String ("-");
    g.drawFittedText (nowName, 30, 696, 190, 44, juce::Justification::centred, 1);
    g.setColour (th.secondary); g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (playing >= 0 ? proc.chordRoman (playing) : juce::String ("stopped"), 30, 742, 190, 20, juce::Justification::centred);
    g.setColour (th.dim); g.setFont (juce::FontOptions (10.0f));
    g.drawText ("gold = chord   |   light = melody", 30, 772, 190, 14, juce::Justification::centred);
}

void StationEditor::resized()
{
    const float sc = (float) getWidth() / (float) baseW;
    auto R = [sc] (int x, int y, int w, int h) { return juce::Rectangle<int> (juce::roundToInt ((float) x * sc), juce::roundToInt ((float) (y + tabH) * sc), juce::roundToInt ((float) w * sc), juce::roundToInt ((float) h * sc)); };
    auto place = [&] (Knob& k, int x, int y, int size)
    {
        k.l.setBounds (R (x - 16, y, size + 32, 14)); k.l.setFont (juce::FontOptions (10.0f * sc, juce::Font::bold));
        k.s.setBounds (R (x, y + 14, size, size + 18));
        k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::roundToInt (60 * sc), juce::roundToInt (16 * sc));
    };
    tabSound.setBounds (juce::Rectangle<int> (juce::roundToInt (836 * sc), juce::roundToInt (6 * sc), juce::roundToInt (136 * sc), juce::roundToInt (28 * sc)));
    tabStation.setBounds (juce::Rectangle<int> (juce::roundToInt (980 * sc), juce::roundToInt (6 * sc), juce::roundToInt (136 * sc), juce::roundToInt (28 * sc)));
    if (soundPage) { soundPage->setTransform ({}); soundPage->setBounds (0, tabH, SoundPage::W, SoundPage::H); soundPage->setTransform (juce::AffineTransform::scale (sc)); }
    tabFx.setBounds (juce::Rectangle<int> (juce::roundToInt (1124 * sc), juce::roundToInt (6 * sc), juce::roundToInt (136 * sc), juce::roundToInt (28 * sc)));
    if (fxEditor) fxEditor->setBounds (0, juce::roundToInt (tabH * sc), getWidth(), getHeight() - juce::roundToInt (tabH * sc));

    playBtn.setBounds (R (380, 14, 110, 38));
    modeBox.setBounds (R (500, 20, 150, 28));
    themeBox.setBounds (R (660, 20, 150, 28));
    dawBox.setBounds (R (820, 20, 150, 28));

    keyBox.setBounds (R (40, 124, 70, 26)); scaleBox.setBounds (R (114, 124, 150, 26)); genreBox.setBounds (R (268, 124, 130, 26));
    presetBox.setBounds (R (402, 124, 300, 26)); generateBtn.setBounds (R (706, 124, 110, 26));
    lenBox.setBounds (R (820, 124, 100, 26)); chordLenBox.setBounds (R (924, 124, 100, 26)); extBox.setBounds (R (1028, 124, 100, 26)); voicingBox.setBounds (R (1132, 124, 110, 26));
    smoothBtn.setBounds (R (40, 156, 90, 24)); bassBtn.setBounds (R (134, 156, 70, 24));
    octaveK.l.setBounds (R (212, 160, 54, 14)); octaveK.l.setFont (juce::FontOptions (10.0f * sc, juce::Font::bold));
    octaveK.s.setSliderStyle (juce::Slider::IncDecButtons); octaveK.s.setTextBoxStyle (juce::Slider::TextBoxLeft, false, juce::roundToInt (34 * sc), juce::roundToInt (22 * sc));
    octaveK.s.setBounds (R (268, 156, 90, 24));
    for (int i = 0; i < StationProcessor::maxChords; ++i)
    {
        const int x = 40 + i * 152;
        degBox[(size_t) i].setBounds (R (x + 8, 286, 130, 24));
        qualBox[(size_t) i].setBounds (R (x + 8, 316, 130, 24));
        degBox[(size_t) i].setVisible (page == 1 && i < proc.numChords()); qualBox[(size_t) i].setVisible (page == 1 && i < proc.numChords());
    }

    place (strumK, 40, 426, 50); place (gateK, 132, 426, 50); place (swingK, 224, 426, 50); place (humanK, 316, 426, 50);
    rhythmBox.setBounds (R (40, 524, 170, 26)); arpBox.setBounds (R (220, 524, 180, 26));
    arpRateBox.setBounds (R (40, 562, 120, 26)); place (arpOctK, 236, 548, 44);

    soundBox.setBounds (R (450, 426, 240, 28));
    place (toneK, 452, 468, 46); place (charK, 518, 468, 46); place (attackK, 584, 468, 46); place (releaseK, 650, 468, 46); place (widthK, 716, 468, 46); place (volumeK, 782, 468, 46);

    melOnBtn.setBounds (R (880, 426, 90, 28)); newMelBtn.setBounds (R (976, 426, 64, 28)); melSoundBox.setBounds (R (1046, 426, 196, 28));
    place (densityK, 890, 468, 46); place (melOctK, 990, 468, 46); place (melVolK, 1090, 468, 46);

    keyboard.setBounds (R (230, 686, 1016, 108));

    fxOnBtn.setBounds (R (40, 840, 180, 30)); fxPresetBox.setBounds (R (228, 840, 280, 30)); openFxBtn.setBounds (R (516, 840, 150, 30));
    midiOutBtn.setBounds (R (676, 840, 100, 30));
    masterK.l.setBounds (R (786, 820, 70, 14)); masterK.l.setFont (juce::FontOptions (10.0f * sc, juce::Font::bold));
    masterK.s.setSliderStyle (juce::Slider::LinearHorizontal); masterK.s.setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::roundToInt (60 * sc), juce::roundToInt (20 * sc));
    masterK.s.setBounds (R (786, 840, 200, 30));
    exportBtn.setBounds (R (996, 840, 100, 30)); dragTile.setBounds (R (1102, 836, 150, 38));
}
