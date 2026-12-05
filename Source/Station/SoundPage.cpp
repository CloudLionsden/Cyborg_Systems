#include "SoundPage.h"

juce::PropertiesFile& stationSettings();   // StationEditor.cpp

namespace
{
    constexpr int numTabs = 12;   // favourites + 11 categories
    juce::Rectangle<float> tabRect (int i) { const float w = (1240.0f - 12.0f) / numTabs; return { 26.0f + (float) i * w, 80.0f, w - 4.0f, 30.0f }; }
    juce::String tabName (int i) { return i == 0 ? juce::String ("FAVES") : station::soundCategories()[i - 1].toUpperCase(); }
}

void SoundPage::setupKnob (Knob& k, int size, juce::Colour c)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 16);
    k.s.setColour (juce::Slider::rotarySliderFillColourId, c);
    k.s.setSize (size, size + 18);
    k.l.setJustificationType (juce::Justification::centred);
    k.l.setFont (juce::FontOptions (size > 80 ? 15.0f : 12.0f, juce::Font::bold));
    k.l.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
}

SoundPage::SoundPage (StationProcessor& p, CyborgLook& lf) : proc (p), look (lf), th (lf.theme)
{
    setSize (W, H);
    // ---- header ----
    for (auto* b : { &chordsBtn, &melodyBtn }) { b->setClickingTogglesState (true); b->setRadioGroupId (31); addAndMakeVisible (b); }
    chordsBtn.setToggleState (true, juce::dontSendNotification);
    chordsBtn.onClick = [this] { setTarget (false); };
    melodyBtn.onClick = [this] { setTarget (true); };
    chordsBtn.setTooltip ("Edit the CHORD sound (the progression)");
    melodyBtn.setTooltip ("Edit the MELODY sound (turn MELODY on in the PROGRESSION tab)");
    playBtn.setClickingTogglesState (true); addAndMakeVisible (playBtn);
    playAtt = std::make_unique<BA> (proc.apvts, "play", playBtn);
    playBtn.setTooltip ("PLAY: runs the progression so you can hear sounds while you browse");
    for (auto* b : { &prevBtn, &nextBtn, &starBtn }) { b->setButtonText ({}); addAndMakeVisible (b); }
    prevBtn.onClick = [this] { step (-1); }; nextBtn.onClick = [this] { step (1); };
    prevBtn.setTooltip ("Previous sound in this category"); nextBtn.setTooltip ("Next sound in this category");
    starBtn.onClick = [this] { toggleFavourite(); }; starBtn.setTooltip ("Add this sound to FAVES (or take it out)");
    gain.setSliderStyle (juce::Slider::LinearHorizontal); gain.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (gain); gainAtt = std::make_unique<SA> (proc.apvts, "master", gain);
    gain.setTooltip ("OUTPUT GAIN: STATION's final level");

    // ---- screen overlay ----
    for (auto* b : { &octDown, &octUp }) addAndMakeVisible (b);
    octDown.onClick = [this] { const auto id = melTarget ? "mel_soct" : "sound_oct"; setPrm (id, juce::jmax (-2.0f, prm (id) - 1)); };
    octUp.onClick   = [this] { const auto id = melTarget ? "mel_soct" : "sound_oct"; setPrm (id, juce::jmin (2.0f, prm (id) + 1)); };
    octDown.setTooltip ("Sound octave down"); octUp.setTooltip ("Sound octave up");
    addAndMakeVisible (auditionBtn);
    auditionBtn.setTooltip ("Hold to hear chord 1 with this sound");
    auditionBtn.onStateChange = [this]
    {
        static bool wasDown = false;
        const bool down = auditionBtn.isDown();
        if (down != wasDown) { wasDown = down; proc.auditionChord (down ? 0 : -1, down); }
    };

    // ---- knobs ----
    for (auto* k : { &attackK, &releaseK, &toneK, &charK }) setupKnob (*k, 104, th.primary);
    for (auto* k : { &driveK, &widthK, &glideK, &strumK, &filterK, &mixK }) setupKnob (*k, 62, th.primary);
    for (auto& k : fxK) setupKnob (k, 54, th.secondary);
    attackK.s.setTooltip ("ATTACK: how fast the sound fades in (MELODY: its level)");
    releaseK.s.setTooltip ("RELEASE: how long the sound rings after the chord ends");
    toneK.s.setTooltip ("TONE: dark to bright");
    charK.s.setTooltip ("CHARACTER: changes with the engine (shown under the knob)");
    driveK.s.setTooltip ("DRIVE: warm saturation, more = grittier");
    widthK.s.setTooltip ("WIDTH: stereo spread of the chord notes");
    glideK.s.setTooltip ("GLIDE: notes slide into each other (great on 808s and leads)");
    strumK.s.setTooltip ("STRUM: roll the chord notes like a guitar or harp");
    filterK.s.setTooltip ("FILTER: left = darker (low-pass), right = thinner (high-pass)");
    mixK.s.setTooltip ("FX MIX: how much of the CYBORG FX you hear");
    for (int i = 0; i < 3; ++i) fxK[(size_t) i].s.setTooltip ("Amount of this sound's FX " + juce::String (i + 1) + " (full controls in the CYBORG FX tab)");
    strumK.a = std::make_unique<SA> (proc.apvts, "strum", strumK.s);
    filterK.a = std::make_unique<SA> (proc.fx.apvts, "filter", filterK.s);
    mixK.a = std::make_unique<SA> (proc.fx.apvts, "mix", mixK.s);
    for (int i = 0; i < 3; ++i) fxK[(size_t) i].a = std::make_unique<SA> (proc.fx.apvts, CyborgProcessor::slotId (i, "amt"), fxK[(size_t) i].s);
    strumK.l.setText ("STRUM", juce::dontSendNotification); filterK.l.setText ("FILTER", juce::dontSendNotification); mixK.l.setText ("FX MIX", juce::dontSendNotification);

    fxOnBtn.setClickingTogglesState (true); addAndMakeVisible (fxOnBtn); fxOnAtt = std::make_unique<BA> (proc.apvts, "fx_on", fxOnBtn);
    fxOnBtn.setTooltip ("Run the sound through the built-in CYBORG FX rack");
    fxLockBtn.setClickingTogglesState (true); addAndMakeVisible (fxLockBtn); fxLockAtt = std::make_unique<BA> (proc.apvts, "fx_lock", fxLockBtn);
    fxLockBtn.setTooltip ("FX LOCK: keep your CYBORG FX when you change sounds (off = each sound brings its own FX)");

    // ---- motion strip ----
    arpBtn.setClickingTogglesState (true); addAndMakeVisible (arpBtn);
    arpBtn.setTooltip ("ARP: play the chord one note at a time (pick the mode in the PROGRESSION tab)");
    arpBtn.onClick = [this]
    {
        static int lastMode = 1;
        const int cur = (int) prm ("arp");
        if (cur > 0) { lastMode = cur; setPrm ("arp", 0); } else setPrm ("arp", (float) lastMode);
    };
    for (int i = 0; i < 5; ++i)
    {
        auto& b = rateBtn[(size_t) i];
        b.setButtonText (StationProcessor::arpRates[i]); b.setClickingTogglesState (true); b.setRadioGroupId (32); addAndMakeVisible (b);
        b.onClick = [this, i] { setPrm ("arp_rate", (float) i); };
        b.setTooltip ("Arp / pulse speed");
    }
    gateSl.setSliderStyle (juce::Slider::LinearHorizontal); gateSl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (gateSl); gateAtt = std::make_unique<SA> (proc.apvts, "gate", gateSl);
    gateSl.setTooltip ("GATE: how long notes hold (short = stabs)");

    applyColours();

    // ---- placement (page coordinates) ----
    chordsBtn.setBounds (336, 20, 92, 32); melodyBtn.setBounds (430, 20, 92, 32);
    playBtn.setBounds (534, 20, 84, 32);
    starBtn.setBounds (952, 24, 30, 28); prevBtn.setBounds (986, 24, 30, 28); nextBtn.setBounds (1018, 24, 30, 28);
    gain.setBounds (1066, 40, 194, 22);
    octDown.setBounds (1046, 142, 30, 28); octUp.setBounds (1110, 142, 30, 28); auditionBtn.setBounds (1150, 142, 98, 28);
    const int ky = 370;
    for (int i = 0; i < 4; ++i)
    {
        auto* k = std::array<Knob*, 4> { &attackK, &releaseK, &toneK, &charK }[(size_t) i];
        const int cx = 100 + i * 168;
        k->s.setBounds (cx - 60, ky, 120, 140);
        k->l.setBounds (cx - 80, ky + 140, 160, 18);
    }
    arpBtn.setBounds (156, 588, 64, 30);
    for (int i = 0; i < 5; ++i) rateBtn[(size_t) i].setBounds (232 + i * 62, 588, 58, 30);
    gateSl.setBounds (596, 592, 58, 22);

    auto modKnob = [] (Knob& k, int cx, int cy, int size)
    {
        k.s.setBounds (cx - size / 2 - 14, cy, size + 28, size + 20);
        k.l.setBounds (cx - 60, cy + size + 20, 120, 16);
    };
    const int my = 700;
    modKnob (driveK, 20 + 80, my, 62);   modKnob (widthK, 20 + 212, my, 62);
    modKnob (glideK, 336 + 80, my, 62);  modKnob (strumK, 336 + 212, my, 62);
    modKnob (filterK, 652 + 70, my, 62); modKnob (mixK, 652 + 222, my, 62); fxOnBtn.setBounds (652 + 132, my + 12, 28, 50); fxOnBtn.setButtonText ({});
    for (int i = 0; i < 3; ++i) modKnob (fxK[(size_t) i], 968 + 54 + i * 92, my + 4, 54);
    fxLockBtn.setBounds (968 + 190, 654, 82, 24);

    bind();
    if (const int cp = proc.chordPreset.load(); cp >= 0) category = station::soundCategories().indexOf (station::soundLibrary()[(size_t) cp].category) + 1;
    else category = 1;
    startTimerHz (30);
}

void SoundPage::applyColours()
{
    for (auto* b : { &chordsBtn, &melodyBtn, &playBtn, &prevBtn, &nextBtn, &starBtn, &octDown, &octUp, &auditionBtn, &fxOnBtn, &fxLockBtn, &arpBtn })
        b->setColour (juce::TextButton::buttonOnColourId, th.primary);
    for (auto& b : rateBtn) b.setColour (juce::TextButton::buttonOnColourId, th.primary);
    for (auto* k : { &attackK, &releaseK, &toneK, &charK, &driveK, &widthK, &glideK, &strumK, &filterK, &mixK }) k->s.setColour (juce::Slider::rotarySliderFillColourId, th.primary);
    for (auto& k : fxK) k.s.setColour (juce::Slider::rotarySliderFillColourId, th.secondary);
    gain.setColour (juce::Slider::trackColourId, th.primary); gateSl.setColour (juce::Slider::trackColourId, th.primary);
    repaint();
}

SoundPage::~SoundPage() { proc.auditionChord (-1, false); }

void SoundPage::setPrm (const juce::String& id, float v)
{
    if (auto* r = proc.apvts.getParameter (id)) { r->beginChangeGesture(); r->setValueNotifyingHost (r->convertTo0to1 (v)); r->endChangeGesture(); }
}

void SoundPage::bind()
{
    for (auto* k : { &attackK, &releaseK, &toneK, &charK, &driveK, &widthK, &glideK }) k->a.reset();
    auto at = [this] (Knob& k, const char* id, const char* label) { k.a = std::make_unique<SA> (proc.apvts, id, k.s); k.l.setText (label, juce::dontSendNotification); k.s.setEnabled (true); k.s.setAlpha (1.0f); };
    if (! melTarget)
    {
        at (attackK, "attack", "ATTACK"); at (releaseK, "release", "RELEASE"); at (toneK, "tone", "TONE"); at (charK, "character", "CHARACTER");
        at (driveK, "drive", "DRIVE"); at (widthK, "width", "WIDTH"); at (glideK, "glide", "GLIDE");
    }
    else
    {
        at (attackK, "mel_volume", "LEVEL"); at (releaseK, "mel_release", "RELEASE"); at (toneK, "mel_tone", "TONE"); at (charK, "mel_char", "CHARACTER");
        at (driveK, "mel_drive", "DRIVE"); at (widthK, "width", "WIDTH"); at (glideK, "mel_glide", "GLIDE");
        widthK.s.setEnabled (false); widthK.s.setAlpha (0.35f);   // width is a chord setting
    }
    lastEngine = -1;
    repaint();
}

void SoundPage::setTarget (bool melody)
{
    melTarget = melody;
    chordsBtn.setToggleState (! melody, juce::dontSendNotification); melodyBtn.setToggleState (melody, juce::dontSendNotification);
    const int cur = currentPreset();
    if (cur >= 0 && category != 0) category = station::soundCategories().indexOf (station::soundLibrary()[(size_t) cur].category) + 1;
    bind();
}

int SoundPage::currentPreset() const { return melTarget ? proc.melPreset.load() : proc.chordPreset.load(); }

juce::Array<int> SoundPage::presetsIn (int cat) const
{
    juce::Array<int> out;
    const auto& lib = station::soundLibrary();
    for (int i = 0; i < (int) lib.size(); ++i)
        if (cat == 0 ? isFavourite (i) : station::soundCategories()[cat - 1] == lib[(size_t) i].category) out.add (i);
    return out;
}

bool SoundPage::isFavourite (int preset) const
{
    if (preset < 0) return false;
    return juce::StringArray::fromTokens (stationSettings().getValue ("favSounds"), "|", "").contains (station::soundLibrary()[(size_t) preset].name);
}

void SoundPage::toggleFavourite()
{
    const int cur = currentPreset(); if (cur < 0) return;
    auto favs = juce::StringArray::fromTokens (stationSettings().getValue ("favSounds"), "|", "");
    favs.removeEmptyStrings();
    const juce::String nm = station::soundLibrary()[(size_t) cur].name;
    if (favs.contains (nm)) favs.removeString (nm); else favs.add (nm);
    stationSettings().setValue ("favSounds", favs.joinIntoString ("|")); stationSettings().saveIfNeeded();
    repaint();
}

void SoundPage::step (int dir)
{
    auto list = presetsIn (category);
    if (list.isEmpty()) { category = 1; list = presetsIn (1); }
    const int at = list.indexOf (currentPreset());
    const int next = at < 0 ? (dir > 0 ? 0 : list.size() - 1) : (at + dir + list.size()) % list.size();
    proc.loadSoundPreset (list[next], melTarget);
    repaint();
}

void SoundPage::selectCategory (int cat)
{
    category = juce::jlimit (0, numTabs - 1, cat);
    const auto list = presetsIn (category);
    if (! list.isEmpty() && ! list.contains (currentPreset())) proc.loadSoundPreset (list[0], melTarget);
    repaint();
}

void SoundPage::showPresetMenu()
{
    juce::PopupMenu m;
    const auto& lib = station::soundLibrary();
    const int cur = currentPreset();
    for (int c = 0; c < station::soundCategories().size(); ++c)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) lib.size(); ++i)
            if (station::soundCategories()[c] == lib[(size_t) i].category)
                sub.addItem (i + 1, juce::String (lib[(size_t) i].name) + (isFavourite (i) ? "  *" : ""), true, i == cur);
        m.addSubMenu (station::soundCategories()[c], sub, true, nullptr, cur >= 0 && station::soundCategories()[c] == lib[(size_t) cur].category);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (nameArea.toNearestInt())),
                     [safe = juce::Component::SafePointer<SoundPage> (this)] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         safe->proc.loadSoundPreset (r - 1, safe->melTarget);
                         safe->category = station::soundCategories().indexOf (station::soundLibrary()[(size_t) (r - 1)].category) + 1;
                         safe->repaint();
                     });
}

juce::Point<float> SoundPage::envPoint (int i) const
{
    const auto a = envArea().reduced (18, 22);
    auto norm = [this] (const char* id) { auto* r = proc.apvts.getParameter (id); return r ? r->convertTo0to1 (prm (id)) : 0.0f; };
    const float att = melTarget ? 0.02f : norm ("attack");
    const float gate = norm ("gate"), rel = norm (melTarget ? "mel_release" : "release");
    const float x1 = a.getX() + a.getWidth() * 0.24f * juce::jmax (0.02f, att);
    const float x2 = x1 + a.getWidth() * 0.36f * juce::jmax (0.05f, gate);
    const float x3 = x2 + a.getWidth() * 0.38f * juce::jmax (0.03f, rel);
    const float sus = a.getY() + a.getHeight() * 0.38f;
    switch (i)
    {
        case 0: return { a.getX(), a.getBottom() };
        case 1: return { x1, a.getY() };
        case 2: return { x2, sus };
        default: return { x3, a.getBottom() };
    }
}

void SoundPage::mouseMove (const juce::MouseEvent& e)
{
    int h = -2;
    for (int i = 0; i < numTabs; ++i) if (tabRect (i).contains (e.position)) h = i;
    if (h != hoverCat) { hoverCat = h; repaint (20, 76, 1240, 40); }
    setMouseCursor (nameArea.contains (e.position) || h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    juce::String tip;
    if (h >= 0) tip = h == 0 ? "FAVES: sounds you starred" : "Browse " + station::soundCategories()[h - 1] + " sounds";
    else if (nameArea.contains (e.position)) tip = "Click to pick any of the 160 sounds";
    else if (envArea().contains (e.position)) tip = "Drag the dots: ATTACK (fade in), GATE (how long notes hold) and RELEASE (ring-out)";
    setTooltip (tip);
}

void SoundPage::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < numTabs; ++i) if (tabRect (i).contains (e.position)) { selectCategory (i); return; }
    if (nameArea.contains (e.position)) { showPresetMenu(); return; }
    dragHandle = -1;
    if (envArea().contains (e.position))
    {
        float best = 22;
        for (int i = melTarget ? 2 : 1; i <= 3; ++i) if (const float d = envPoint (i).getDistanceFrom (e.position); d < best) { best = d; dragHandle = i; }
        if (dragHandle >= 0)
        {
            const char* id = dragHandle == 1 ? "attack" : dragHandle == 2 ? "gate" : (melTarget ? "mel_release" : "release");
            if (auto* r = proc.apvts.getParameter (id)) r->beginChangeGesture();
        }
    }
}

void SoundPage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragHandle < 0) return;
    const auto a = envArea().reduced (18, 22);
    const char* id = dragHandle == 1 ? "attack" : dragHandle == 2 ? "gate" : (melTarget ? "mel_release" : "release");
    const float from = envPoint (dragHandle - 1).x;
    const float span = a.getWidth() * (dragHandle == 1 ? 0.24f : dragHandle == 2 ? 0.36f : 0.38f);
    const float v = juce::jlimit (0.0f, 1.0f, (e.position.x - from) / span);
    if (auto* r = proc.apvts.getParameter (id)) r->setValueNotifyingHost (v);
    repaint (envArea().expanded (4).toNearestInt());
}

void SoundPage::mouseUp (const juce::MouseEvent&)
{
    if (dragHandle >= 0)
    {
        const char* id = dragHandle == 1 ? "attack" : dragHandle == 2 ? "gate" : (melTarget ? "mel_release" : "release");
        if (auto* r = proc.apvts.getParameter (id)) r->endChangeGesture();
    }
    dragHandle = -1;
}

void SoundPage::timerCallback()
{
    glow = std::fmod (glow + 0.05f, juce::MathConstants<float>::twoPi);
    if (! isVisible()) return;
    // waveform bars: newest on the right
    const int w = proc.peakWrite.load (std::memory_order_acquire);
    const int n = (int) bars.size();
    for (int i = 0; i < n; ++i)
    {
        const int idx = w - n + i;
        bars[(size_t) i] = idx >= 0 ? proc.peakRing[(size_t) (idx % StationProcessor::peakSize)].load (std::memory_order_relaxed) : 0.0f;
    }
    const int engine = (int) prm (melTarget ? "mel_sound" : "sound");
    if (engine != lastEngine) { lastEngine = engine; charK.l.setText (station::soundCharacter()[engine], juce::dontSendNotification); }
    const int rate = (int) prm ("arp_rate");
    for (int i = 0; i < 5; ++i) if (rateBtn[(size_t) i].getToggleState() != (i == rate)) rateBtn[(size_t) i].setToggleState (i == rate, juce::dontSendNotification);
    const bool arpOn = prm ("arp") > 0.5f;
    if (arpBtn.getToggleState() != arpOn) arpBtn.setToggleState (arpOn, juce::dontSendNotification);
    starBtn.setToggleState (isFavourite (currentPreset()), juce::dontSendNotification);
    repaint();
}

void SoundPage::paintOverChildren (juce::Graphics& g)
{
    const auto c = starBtn.getBounds().toFloat().getCentre();
    juce::Path star; star.addStar (c, 5, 4.5f, 10.0f, 0.0f);
    const bool on = starBtn.getToggleState();
    if (on) { g.setColour (th.primary.withAlpha (0.35f)); g.strokePath (star, juce::PathStrokeType (4.0f)); g.setColour (th.primary); g.fillPath (star); }
    else { g.setColour (juce::Colour (0xffb5b9be)); g.strokePath (star, juce::PathStrokeType (1.4f)); }
    // chevrons on the arrow buttons
    for (auto* b : { &prevBtn, &nextBtn })
    {
        const auto r = b->getBounds().toFloat().getCentre(); const float d = b == &prevBtn ? -1.0f : 1.0f;
        juce::Path ch; ch.startNewSubPath (r.x - 3 * d, r.y - 6); ch.lineTo (r.x + 3 * d, r.y); ch.lineTo (r.x - 3 * d, r.y + 6);
        g.setColour (juce::Colour (0xffeef0f3)); g.strokePath (ch, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void SoundPage::paint (juce::Graphics& g)
{
    const auto accent = th.primary;
    const bool metalLook = th.metal;
    const auto& lib = station::soundLibrary();
    const int cur = currentPreset();

    // ---- body ----
    if (metalLook) metal::plate (g, getLocalBounds().toFloat(), 0, juce::Colour (0xff2b2e33));
    else { g.fillAll (th.bg); }
    g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRect (0, 630, W, H - 630);
    g.setColour (juce::Colours::black.withAlpha (0.65f)); g.fillRect (0, 629, W, 1);
    g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (0, 630, W, 1);

    // ---- logo: our own chrome "STATION" lettering ----
    {
        juce::GlyphArrangement ga; ga.addLineOfText (juce::FontOptions (46.0f, juce::Font::bold), "STATION", 0, 0);
        juce::Path wp; ga.createPath (wp);
        const auto b = wp.getBounds();
        wp.applyTransform (juce::AffineTransform::scale (1.06f, 1.0f).translated (24.0f - b.getX(), 54.0f - b.getBottom()));
        const auto wb = wp.getBounds();
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillPath (wp, juce::AffineTransform::translation (2, 3));
        juce::ColourGradient cg (juce::Colour (0xfff4f5f7), 0, wb.getY(), juce::Colour (0xff8d9198), 0, wb.getBottom(), false);
        cg.addColour (0.48, juce::Colour (0xffd0d3d8)); cg.addColour (0.52, juce::Colour (0xff70747b)); cg.addColour (0.8, juce::Colour (0xffb9bdc3));
        g.setGradientFill (cg); g.fillPath (wp);
        g.setColour (juce::Colours::white.withAlpha (0.3f)); g.strokePath (wp, juce::PathStrokeType (0.8f));
        g.setColour (accent); g.fillRoundedRectangle (wb.getRight() + 6, wb.getY() + 4, 5, wb.getHeight() - 8, 2);
        g.setFont (juce::FontOptions (12.0f)); g.setColour (juce::Colour (0xffa9adb3));
        g.drawText ("by CYBORG  //  160 sounds  //  16 engines", 26, 60, 300, 14, juce::Justification::left);
    }

    // ---- active sound + gain ----
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold)); g.setColour (juce::Colour (0xffa9adb3));
    g.drawText (melTarget ? "MELODY SOUND" : "CHORD SOUND", 640, 10, 200, 12, juce::Justification::left);
    presetName = cur >= 0 ? juce::String (lib[(size_t) cur].name) : juce::String ("Custom");
    engineName = station::soundNames()[(int) prm (melTarget ? "mel_sound" : "sound")];
    g.setFont (juce::FontOptions (21.0f, juce::Font::bold)); g.setColour (juce::Colour (0xfff2f3f5));
    g.drawFittedText (presetName, nameArea.toNearestInt().withTrimmedTop (6), juce::Justification::centredLeft, 1, 0.8f);

    g.setFont (juce::FontOptions (12.5f, juce::Font::bold)); g.setColour (juce::Colour (0xffeef0f3));
    g.drawText ("OUTPUT GAIN", 1066, 14, 120, 16, juce::Justification::left);
    g.setColour (accent); g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText (juce::String (prm ("master"), 1) + " dB", 1150, 10, 110, 24, juce::Justification::right);

    // ---- category tray ----
    {
        const juce::Rectangle<float> tray (20, 76, 1240, 38);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (tray, 9);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (tray.translated (0, 1), 9, 1.0f);
        for (int i = 0; i < numTabs; ++i)
        {
            const auto r = tabRect (i);
            const bool on = i == category;
            if (on) metal::pill (g, r, true, false, accent, 6);
            else if (i == hoverCat) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 6); }
            g.setColour (on ? juce::Colour (0xff1a0d02) : juce::Colour (0xffc4c8cd));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawFittedText (tabName (i), r.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.75f);
        }
    }

    // ---- glowing screen: the live output, or a preview of the envelope when silent ----
    {
        const juce::Rectangle<float> scr (20, 128, 1240, 214);
        metal::screen (g, scr, accent, false, 0.75f);
        const auto area = scr.reduced (14, 18);
        const int n = (int) bars.size();
        float loud = 0; for (auto b : bars) loud = juce::jmax (loud, b);
        const bool live = loud > 0.003f;
        const float bw = area.getWidth() / (float) n;
        juce::Random rnd (cur + 7);
        const float att = melTarget ? 0.005f : prm ("attack"), rel = prm (melTarget ? "mel_release" : "release");
        for (int i = 0; i < n; ++i)
        {
            float v;
            if (live) v = juce::jlimit (0.0f, 1.0f, std::pow (bars[(size_t) i] / juce::jmax (0.25f, loud), 0.8f));
            else
            {   // envelope preview, like a sample's outline
                const float t = (float) i / (float) n * 3.0f;
                const float env = t < att ? t / juce::jmax (0.001f, att) : std::exp (-(t - att) * 2.2f / juce::jmax (0.15f, rel + 0.3f));
                v = env * (0.72f + 0.28f * rnd.nextFloat());
            }
            const float h = juce::jmax (1.5f, v * area.getHeight() * 0.92f);
            const juce::Rectangle<float> bar (area.getX() + (float) i * bw, area.getCentreY() - h * 0.5f, juce::jmax (1.0f, bw - 1.4f), h);
            g.setColour (accent.withAlpha (0.18f)); g.fillRect (bar.expanded (1.2f, 2));
            g.setGradientFill (juce::ColourGradient (accent.brighter (0.35f), 0, bar.getY(), accent.darker (0.15f), 0, bar.getBottom(), false));
            g.fillRect (bar);
        }
        // overlay controls box + caption
        const juce::Rectangle<float> box (1036, 136, 216, 42);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (box, 7);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (box, 7, 1.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold)); g.setColour (juce::Colour (0xffb5b9be));
        g.drawText ("OCT", 1000, 142, 40, 28, juce::Justification::centred);
        g.setColour (accent); g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        const int oct = (int) prm (melTarget ? "mel_soct" : "sound_oct");
        g.drawText ((oct > 0 ? "+" : "") + juce::String (oct), 1076, 142, 34, 28, juce::Justification::centred);
        g.setFont (juce::FontOptions (11.5f)); g.setColour (accent.withAlpha (0.8f));
        const juce::String cat = cur >= 0 ? juce::String (lib[(size_t) cur].category).toUpperCase() : juce::String ("CUSTOM");
        g.drawText (cat + "  /  " + engineName.toUpperCase() + " ENGINE" + (live ? "" : "  /  PREVIEW"), 34, 316, 600, 16, juce::Justification::left);
        g.drawText ("SYNTHESIZED  /  " + juce::String (proc.getSr() / 1000.0, 1) + " KHZ", 900, 316, 346, 16, juce::Justification::right);
    }

    // ---- envelope map ----
    {
        const auto ea = envArea();
        metal::screen (g, ea, accent, true, 0.6f);
        juce::Path fillP, line;
        const auto p0 = envPoint (0), p1 = envPoint (1), p2 = envPoint (2), p3 = envPoint (3);
        line.startNewSubPath (p0); line.lineTo (p1); line.lineTo (p2); line.lineTo (p3);
        fillP = line; fillP.closeSubPath();
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.35f), 0, ea.getY(), accent.withAlpha (0.03f), 0, ea.getBottom(), false));
        g.fillPath (fillP);
        g.setColour (accent.withAlpha (0.3f)); g.strokePath (line, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent); g.strokePath (line, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (int i = melTarget ? 2 : 1; i <= 3; ++i)
        {
            const auto pt = envPoint (i);
            g.setColour (accent.withAlpha (0.4f)); g.fillEllipse (pt.x - 9, pt.y - 9, 18, 18);
            g.setColour (juce::Colour (0xfffff3e6)); g.fillEllipse (pt.x - 5.5f, pt.y - 5.5f, 11, 11);
            g.setColour (accent); g.drawEllipse (pt.x - 5.5f, pt.y - 5.5f, 11, 11, 2.0f);
        }
        g.setFont (juce::FontOptions (10.5f)); g.setColour (accent.withAlpha (0.75f));
        g.drawText ("ENVELOPE MAP  /  drag the dots", (int) ea.getX() + 14, (int) ea.getBottom() - 20, 260, 14, juce::Justification::left);
        g.setColour (juce::Colour (0xffb5b9be)); g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (melTarget ? "" : "ATTACK", (int) p1.x - 30, (int) ea.getY() + 4, 60, 12, juce::Justification::centred);
        g.drawText ("GATE", (int) p2.x - 30, (int) p2.y - 20, 60, 12, juce::Justification::centred);
        g.drawText ("RELEASE", (int) p3.x - 50, (int) ea.getBottom() - 20, 100, 12, juce::Justification::centred);
    }

    // ---- motion strip ----
    {
        const juce::Rectangle<float> strip (20, 578, 680, 50);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (strip, 9);
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (strip.translated (0, 1), 9, 1.0f);
        g.setColour (juce::Colour (0xffc4c8cd));
        for (int i = 0; i < 6; ++i) { const float h = 6.0f + 10.0f * std::abs (std::sin ((float) i * 1.3f)); g.fillRoundedRectangle (36.0f + (float) i * 4.0f, 603.0f - h * 0.5f, 2.2f, h, 1); }
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold)); g.setColour (juce::Colour (0xffeef0f3));
        g.drawText ("MOTION", 66, 590, 90, 26, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold)); g.setColour (juce::Colour (0xffb5b9be));
        g.drawText ("GATE", 540, 592, 50, 22, juce::Justification::centredRight);
        g.setColour (accent); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String (juce::roundToInt (prm ("gate") * 100)) + "%", 654, 592, 42, 22, juce::Justification::centredRight);
    }

    // ---- lower deck modules ----
    {
        const float my = 646, mh = 230;
        const bool drv = prm (melTarget ? "mel_drive" : "drive") > 0.01f;
        const bool gl = prm (melTarget ? "mel_glide" : "glide") > 0.001f;
        const bool flt = std::abs (proc.fx.apvts.getRawParameterValue ("filter")->load()) > 0.02f;
        metal::module (g, { 20, my, 292, mh }, "DRIVE / WIDTH", accent, drv, 0);
        metal::module (g, { 336, my, 292, mh }, "GLIDE / STRUM", accent, gl, 1);
        metal::module (g, { 652, my, 292, mh }, "FILTER", accent, flt, 3);
        metal::module (g, { 968, my, 292, mh }, "SOUND FX", accent, prm ("fx_on") > 0.5f, 2);
        // labels for the sound's own FX chain
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        for (int i = 0; i < 3; ++i)
        {
            const int type = (int) proc.fx.apvts.getRawParameterValue (CyborgProcessor::slotId (i, "type"))->load();
            fxK[(size_t) i].l.setText (type > 0 ? cyfx::names()[type].toUpperCase() : juce::String ("EMPTY"), juce::dontSendNotification);
            fxK[(size_t) i].s.setAlpha (type > 0 ? 1.0f : 0.35f);
        }
        g.setColour (juce::Colour (0xff8f949a)); g.setFont (juce::FontOptions (10.0f));
        g.drawText ("ON", 652 + 130, 774, 32, 12, juce::Justification::centred);
    }

    // ---- hint line ----
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (hint.isNotEmpty() ? juce::Colour (0xffeef0f3) : juce::Colour (0xff8f949a));
    g.drawFittedText (hint.isNotEmpty() ? hint : juce::String ("Pick a category, step through sounds with < >, star your favourites. Hold HOLD TO HEAR or press PLAY to listen."),
                      30, 884, 1220, 14, juce::Justification::centredLeft, 1, 0.85f);
}
