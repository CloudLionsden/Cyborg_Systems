#include "TitanEditor.h"

juce::PropertiesFile& titanSettings()
{
    static juce::PropertiesFile::Options o = []
    {
        juce::PropertiesFile::Options op;
        op.applicationName = "CYBORG TITAN"; op.filenameSuffix = ".settings";
        op.folderName = "CYBORG"; op.osxLibrarySubFolder = "Application Support";
        return op;
    }();
    static juce::PropertiesFile pf (o);
    return pf;
}

namespace
{
    constexpr int numTabs = 17;   // FAVES + 16 categories
    juce::Rectangle<float> tabRect (int i) { const float w = (1240.0f - 12.0f) / numTabs; return { 26.0f + (float) i * w, 80.0f, w - 4.0f, 30.0f }; }
    juce::String tabName (int i) { return i == 0 ? juce::String ("FAVES") : getPresetCategories()[i - 1].toUpperCase(); }
    const juce::Colour light (0xffeef0f3), soft (0xffb5b9be), faint (0xff8f949a);

    juce::String titanGuide (int daw)
    {
        switch (daw)
        {
            case 0: return "FL STUDIO 24\n  Add CYBORG TITAN in the Channel Rack (it's an instrument). Play it from the piano roll or your keyboard.\n"
                           "  Knobs: move a TITAN knob, then Tools > Last tweaked > Link to controller and turn your hardware knob.\n"
                           "  Or right-click a MACRO knob on the SOUND page, choose Learn, and turn a knob on your controller.\n"
                           "  Note names: FL calls middle C 'C5'.\n\n";
            case 1: return "ABLETON LIVE\n  Drop CYBORG TITAN on a MIDI track. Push and other controllers show page 1 as MACRO SIZE, GROWL, WOBBLE, BRIGHT, MASTER, CYBORG FX.\n"
                           "  Map more knobs: click Configure on the plugin, move TITAN knobs, then Ctrl/Cmd+M.\n"
                           "  Note names: Live calls middle C 'C3'.\n\n";
            case 2: return "REASON\n  Reason 12.5 or later runs VST3 instruments in the Reason app. Create CYBORG TITAN as an instrument.\n"
                           "  Knobs: Remote Override, or right-click a MACRO knob and Learn if your keyboard's MIDI reaches TITAN.\n\n";
            case 3: return "MASCHINE\n  Load CYBORG TITAN as an instrument plugin on a Sound. Update Maschine first (VST3 support).\n"
                           "  The hardware knobs show TITAN's parameters in pages of 8: page 1 = SIZE, GROWL, WOBBLE, BRIGHT, MASTER, CYBORG FX, then layer 1.\n"
                           "  The host preset list holds all 2,888 sounds.\n\n";
            default: return "SETUP\n  CYBORG TITAN is an instrument: put it on a MIDI / instrument track and play it.\n\n";
        }
    }
}

// =====================================================================================
//                                   SOUND PAGE
// =====================================================================================
void TitanSoundPage::setupKnob (Knob& k, int size, const juce::String& label, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 16);
    k.l.setText (label, juce::dontSendNotification);
    k.l.setJustificationType (juce::Justification::centred);
    k.l.setFont (juce::FontOptions (size > 80 ? 15.0f : 12.0f, juce::Font::bold));
    k.l.setInterceptsMouseClicks (false, false);
    k.s.setTooltip (tip);
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
}

TitanSoundPage::TitanSoundPage (TitanProcessor& p, CyborgLook& lf) : midiTile (lf.theme), proc (p), look (lf), th (lf.theme)
{
    setSize (W, H);
    // header
    addAndMakeVisible (recBtn); recBtn.setClickingTogglesState (true);
    recBtn.setTooltip ("REC MIDI: records what you play. Press again to stop, then drag the tile into your DAW");
    recBtn.onClick = [this]
    {
        if (recBtn.getToggleState()) proc.startCapture();
        else { midiTile.file = proc.stopCapture(); midiTile.repaint(); }
    };
    midiTile.emptyText = "REC, then drag"; midiTile.label = "DRAG MIDI TO DAW";
    midiTile.setTooltip ("Drag your recorded MIDI into the DAW's piano roll (click to show the file)");
    addAndMakeVisible (midiTile);
    for (auto* b : { &prevBtn, &nextBtn, &starBtn }) addAndMakeVisible (b);
    prevBtn.onClick = [this] { step (-1); }; nextBtn.onClick = [this] { step (1); };
    starBtn.onClick = [this] { toggleFavourite(); };
    prevBtn.setTooltip ("Previous sound in this category"); nextBtn.setTooltip ("Next sound in this category");
    starBtn.setTooltip ("Add this sound to FAVES (or take it out)");
    gain.setSliderStyle (juce::Slider::LinearHorizontal); gain.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (gain); gainAtt = std::make_unique<SA> (proc.apvts, "master_vol", gain);
    gain.setTooltip ("OUTPUT GAIN: TITAN's final level");

    // screen overlay
    for (auto* b : { &trDown, &trUp, &randBtn, &hearBtn }) addAndMakeVisible (b);
    trDown.onClick = [this] { proc.setParam (pre() + "transpose", juce::jmax (-24.0f, proc.rawValue (pre() + "transpose") - 12)); };
    trUp.onClick   = [this] { proc.setParam (pre() + "transpose", juce::jmin (24.0f, proc.rawValue (pre() + "transpose") + 12)); };
    trDown.setTooltip ("Selected layer one octave down"); trUp.setTooltip ("Selected layer one octave up");
    randBtn.setTooltip ("RANDOM: a surprise sound from this category");
    randBtn.onClick = [this]
    {
        const auto list = presetsIn (category); if (list.isEmpty()) return;
        const int idx = list[juce::Random::getSystemRandom().nextInt (list.size())];
        if (getFactoryPresets()[(size_t) idx].isMulti) proc.setCurrentProgram (idx); else proc.loadPresetIntoLayer (idx, layer);
        repaint();
    };
    hearBtn.setTooltip ("Hold to hear a chord with this sound");
    hearBtn.onStateChange = [this]
    {
        static bool was = false;
        const bool down = hearBtn.isDown();
        if (down == was) return;
        was = down;
        for (int n : { 48, 60, 63, 67 }) { if (down) proc.keyboardState.noteOn (1, n, 0.8f); else proc.keyboardState.noteOff (1, n, 0.0f); }
    };

    // layer cards
    for (int l = 0; l < 4; ++l)
    {
        auto& pw = powerBtn[(size_t) l]; pw.setButtonText ("ON"); pw.setClickingTogglesState (true); addAndMakeVisible (pw);
        powerAtt[(size_t) l] = std::make_unique<BA> (proc.apvts, Params::layerPrefix (l) + "on", pw);
        pw.setTooltip ("Layer " + juce::String (l + 1) + " on/off");
        auto& v = volSl[(size_t) l]; v.setSliderStyle (juce::Slider::LinearHorizontal); v.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (v); volAtt[(size_t) l] = std::make_unique<SA> (proc.apvts, Params::layerPrefix (l) + "vol", v);
        v.setTooltip ("Layer " + juce::String (l + 1) + " volume");
        auto& pn = panSl[(size_t) l]; pn.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); pn.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (pn); panAtt[(size_t) l] = std::make_unique<SA> (proc.apvts, Params::layerPrefix (l) + "pan", pn);
        pn.setTooltip ("Layer " + juce::String (l + 1) + " pan");
        const auto c = layerCard (l);
        pw.setBounds ((int) c.getX() + 12, (int) c.getY() + 14, 46, 26);
        v.setBounds ((int) c.getX() + 66, (int) c.getY() + 70, 160, 22);
        pn.setBounds ((int) c.getRight() - 70, (int) c.getY() + 44, 56, 56);
    }

    // macros (global: they move the same macro on all 4 layers)
    static const char* mtips[] { "SIZE: makes the sound bigger (more unison, space and width)", "GROWL: grit and drive",
                                 "WOBBLE: movement from the LFO", "BRIGHT: darker to the left, brighter to the right" };
    for (int i = 0; i < 4; ++i)
    {
        auto& k = macroK[(size_t) i];
        setupKnob (k, 104, Params::macroNames()[i], juce::String (mtips[i]) + ". Right-click to learn a controller knob");
        k.a = std::make_unique<SA> (proc.apvts, "g_" + Params::macroIds()[i], k.s);
        const int cx = 100 + i * 168;
        k.s.setBounds (cx - 60, 430, 120, 140); k.l.setBounds (cx - 80, 570, 160, 18);
        k.s.addMouseListener (this, false);
    }

    // voice strip
    monoBtn.setClickingTogglesState (true); addAndMakeVisible (monoBtn); monoBtn.setTooltip ("MONO: one note at a time (808s, basses, leads)");
    chordBox.addItemList (Params::chordTypes, 1); addAndMakeVisible (chordBox); chordBox.setTooltip ("CHORD: one key plays a whole chord");
    glideSl.setSliderStyle (juce::Slider::LinearHorizontal); glideSl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (glideSl); glideSl.setTooltip ("GLIDE: notes slide into each other");
    monoBtn.setBounds (150, 606, 70, 32); chordBox.setBounds (300, 607, 130, 30); glideSl.setBounds (510, 610, 150, 24);

    // modules
    setupKnob (cutoffK, 62, "CUTOFF", "FILTER CUTOFF of the selected layer");
    setupKnob (resK, 62, "RESONANCE", "FILTER RESONANCE: a peak at the cutoff");
    setupKnob (rateK, 62, "RATE", "LFO RATE (or synced speed, set in EDIT)");
    setupKnob (depthK, 62, "DEPTH", "LFO to the filter: more = more wobble");
    setupKnob (reverbK, 62, "REVERB", "Reverb amount of the selected layer");
    setupKnob (delayK, 62, "DELAY", "Tempo-synced delay amount of the selected layer");
    setupKnob (fxFilterK, 62, "FILTER", "CYBORG FX filter: left = darker, right = thinner");
    setupKnob (fxMixK, 62, "FX MIX", "How much of the CYBORG FX rack you hear");
    fxFilterK.a = std::make_unique<SA> (proc.fx.apvts, "filter", fxFilterK.s);
    fxMixK.a = std::make_unique<SA> (proc.fx.apvts, "mix", fxMixK.s);
    fxOnBtn.setClickingTogglesState (true); addAndMakeVisible (fxOnBtn); fxOnAtt = std::make_unique<BA> (proc.apvts, "fx_on", fxOnBtn);
    fxOnBtn.setTooltip ("Run TITAN through the built-in CYBORG FX rack (30 effects)");
    addAndMakeVisible (fxTabBtn); fxTabBtn.setTooltip ("Open the full CYBORG FX rack");
    fxTabBtn.onClick = [this] { if (onOpenRack) onOpenRack(); };
    auto modKnob = [] (Knob& k, int cx, int cy)
    { k.s.setBounds (cx - 45, cy, 90, 82); k.l.setBounds (cx - 60, cy + 82, 120, 16); };
    const int my = 726;
    modKnob (cutoffK, 20 + 80, my);  modKnob (resK, 20 + 212, my);
    modKnob (rateK, 336 + 80, my);   modKnob (depthK, 336 + 212, my);
    modKnob (reverbK, 652 + 80, my); modKnob (delayK, 652 + 212, my);
    modKnob (fxFilterK, 968 + 70, my); modKnob (fxMixK, 968 + 222, my); fxOnBtn.setBounds (968 + 132, my + 14, 28, 50);
    fxTabBtn.setBounds (968 + 180, 684, 92, 24);

    recBtn.setBounds (336, 20, 96, 32); midiTile.setBounds (438, 18, 170, 36);
    starBtn.setBounds (952, 24, 30, 28); prevBtn.setBounds (986, 24, 30, 28); nextBtn.setBounds (1018, 24, 30, 28);
    gain.setBounds (1066, 40, 194, 22);
    trDown.setBounds (988, 142, 28, 28); trUp.setBounds (1050, 142, 28, 28); randBtn.setBounds (1086, 142, 80, 28); hearBtn.setBounds (1172, 142, 76, 28);

    applyColours();
    layer = -1; selectLayer (proc.selectedLayer.load());
    if (const int sp = shownPreset(); sp >= 0) category = getPresetCategories().indexOf (getFactoryPresets()[(size_t) sp].category) + 1;
    startTimerHz (30);
}

TitanSoundPage::~TitanSoundPage()
{
    for (auto& k : macroK) k.s.removeMouseListener (this);
    for (int n : { 48, 60, 63, 67 }) proc.keyboardState.noteOff (1, n, 0.0f);
}

void TitanSoundPage::applyColours()
{
    for (auto* b : { &recBtn, &prevBtn, &nextBtn, &starBtn, &randBtn, &trDown, &trUp, &hearBtn, &monoBtn, &fxOnBtn, &fxTabBtn })
        b->setColour (juce::TextButton::buttonOnColourId, b == &recBtn ? juce::Colour (0xffff3b30) : th.primary);
    for (auto& b : powerBtn) b.setColour (juce::TextButton::buttonOnColourId, th.primary);
    for (auto* k : { &macroK[0], &macroK[1], &macroK[2], &macroK[3], &cutoffK, &resK, &rateK, &depthK, &reverbK, &delayK, &fxFilterK, &fxMixK })
        k->s.setColour (juce::Slider::rotarySliderFillColourId, th.primary);
    for (auto* s : { &gain, &glideSl }) s->setColour (juce::Slider::trackColourId, th.primary);
    for (auto& s : volSl) s.setColour (juce::Slider::trackColourId, th.primary);
    for (auto& s : panSl) s.setColour (juce::Slider::rotarySliderFillColourId, th.secondary);
    repaint();
}

void TitanSoundPage::bindLayer()
{
    const auto p = pre();
    for (auto* k : { &cutoffK, &resK, &rateK, &depthK, &reverbK, &delayK }) k->a.reset();
    cutoffK.a = std::make_unique<SA> (proc.apvts, p + "flt_cutoff", cutoffK.s);
    resK.a = std::make_unique<SA> (proc.apvts, p + "flt_res", resK.s);
    rateK.a = std::make_unique<SA> (proc.apvts, p + "lfo_rate", rateK.s);
    depthK.a = std::make_unique<SA> (proc.apvts, p + "lfo_cut", depthK.s);
    reverbK.a = std::make_unique<SA> (proc.apvts, p + "fx_reverb", reverbK.s);
    delayK.a = std::make_unique<SA> (proc.apvts, p + "dly_mix", delayK.s);
    monoAtt.reset(); chordAtt.reset(); glideAtt.reset();
    monoAtt = std::make_unique<BA> (proc.apvts, p + "mono", monoBtn);
    chordAtt = std::make_unique<CA> (proc.apvts, p + "chord", chordBox);
    glideAtt = std::make_unique<SA> (proc.apvts, p + "glide", glideSl);
}

void TitanSoundPage::selectLayer (int l)
{
    l = juce::jlimit (0, 3, l);
    proc.selectedLayer = l;
    if (l == layer) return;
    layer = l;
    bindLayer();
    if (proc.getMulti() < 0)
        if (const int sp = proc.getLayerPreset (l); sp >= 0) category = getPresetCategories().indexOf (getFactoryPresets()[(size_t) sp].category) + 1;
    repaint();
}

int TitanSoundPage::shownPreset() const { return proc.getMulti() >= 0 ? proc.getMulti() : proc.getLayerPreset (layer); }

juce::Array<int> TitanSoundPage::presetsIn (int tab) const
{
    juce::Array<int> out;
    const auto& lib = getFactoryPresets();
    if (tab == 0)
    {
        const auto favs = juce::StringArray::fromTokens (titanSettings().getValue ("favSounds"), "|", "");
        for (int i = 0; i < (int) lib.size(); ++i) if (favs.contains (lib[(size_t) i].category + "/" + lib[(size_t) i].name)) out.add (i);
        return out;
    }
    const auto cat = getPresetCategories()[tab - 1];
    for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].category == cat) out.add (i);
    return out;
}

bool TitanSoundPage::isFavourite (int preset) const
{
    const auto& lib = getFactoryPresets();
    if (! juce::isPositiveAndBelow (preset, (int) lib.size())) return false;
    return juce::StringArray::fromTokens (titanSettings().getValue ("favSounds"), "|", "").contains (lib[(size_t) preset].category + "/" + lib[(size_t) preset].name);
}

void TitanSoundPage::toggleFavourite()
{
    const int cur = shownPreset(); if (cur < 0) return;
    auto favs = juce::StringArray::fromTokens (titanSettings().getValue ("favSounds"), "|", ""); favs.removeEmptyStrings();
    const auto& p = getFactoryPresets()[(size_t) cur];
    const juce::String key = p.category + "/" + p.name;
    if (favs.contains (key)) favs.removeString (key); else favs.add (key);
    titanSettings().setValue ("favSounds", favs.joinIntoString ("|")); titanSettings().saveIfNeeded();
    repaint();
}

void TitanSoundPage::step (int dir)
{
    auto list = presetsIn (category);
    if (list.isEmpty()) { category = 1; list = presetsIn (1); }
    const int at = list.indexOf (shownPreset());
    const int next = at < 0 ? (dir > 0 ? 0 : list.size() - 1) : (at + dir + list.size()) % list.size();
    const int idx = list[next];
    if (getFactoryPresets()[(size_t) idx].isMulti) proc.setCurrentProgram (idx); else proc.loadPresetIntoLayer (idx, layer);
    repaint();
}

void TitanSoundPage::selectCategory (int tab)
{
    category = juce::jlimit (0, numTabs - 1, tab);
    const auto list = presetsIn (category);
    if (! list.isEmpty() && ! list.contains (shownPreset()))
    {
        if (getFactoryPresets()[(size_t) list[0]].isMulti) proc.setCurrentProgram (list[0]); else proc.loadPresetIntoLayer (list[0], layer);
    }
    repaint();
}

void TitanSoundPage::showPresetMenu()
{
    const auto& lib = getFactoryPresets();
    const int cur = shownPreset();
    juce::PopupMenu m;
    for (int c = 0; c < getPresetCategories().size(); ++c)
    {
        const auto cat = getPresetCategories()[c];
        std::map<juce::String, juce::PopupMenu> subs;
        for (int i = 0; i < (int) lib.size(); ++i)
            if (lib[(size_t) i].category == cat)
                subs[lib[(size_t) i].subtype].addItem (i + 1, lib[(size_t) i].name + (isFavourite (i) ? "  *" : ""), true, i == cur);
        juce::PopupMenu cm;
        if (subs.size() == 1) cm = subs.begin()->second;
        else for (auto& [st, sm] : subs) cm.addSubMenu (st, sm);
        m.addSubMenu (cat, cm, true, nullptr, cur >= 0 && lib[(size_t) cur].category == cat);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (nameArea.toNearestInt())),
                     [safe = juce::Component::SafePointer<TitanSoundPage> (this)] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         const int idx = r - 1;
                         if (getFactoryPresets()[(size_t) idx].isMulti) safe->proc.setCurrentProgram (idx); else safe->proc.loadPresetIntoLayer (idx, safe->layer);
                         safe->category = getPresetCategories().indexOf (getFactoryPresets()[(size_t) idx].category) + 1;
                         safe->repaint();
                     });
}

juce::Point<float> TitanSoundPage::envPoint (int i) const
{
    const auto a = envArea().reduced (18, 22);
    auto norm = [this] (const juce::String& id) { auto* r = proc.apvts.getParameter (id); return r ? r->convertTo0to1 (proc.rawValue (id)) : 0.0f; };
    const auto p = pre();
    const float x1 = a.getX() + a.getWidth() * 0.22f * juce::jmax (0.02f, norm (p + "amp_a"));
    const float x2 = x1 + a.getWidth() * 0.22f * juce::jmax (0.03f, norm (p + "amp_d"));
    const float sy = a.getBottom() - a.getHeight() * proc.rawValue (p + "amp_s");
    const float x3 = x2 + a.getWidth() * 0.16f;
    const float x4 = x3 + a.getWidth() * 0.38f * juce::jmax (0.03f, norm (p + "amp_r"));
    switch (i)
    {
        case 0: return { a.getX(), a.getBottom() };
        case 1: return { x1, a.getY() };
        case 2: return { x2, sy };
        case 3: return { x3, sy };
        default: return { x4, a.getBottom() };
    }
}

void TitanSoundPage::mouseMove (const juce::MouseEvent& e)
{
    if (e.eventComponent != this) return;
    int h = -2;
    for (int i = 0; i < numTabs; ++i) if (tabRect (i).contains (e.position)) h = i;
    if (h != hoverTab) { hoverTab = h; repaint (20, 76, 1240, 40); }
    juce::String tip;
    if (h >= 0) tip = h == 0 ? "FAVES: sounds you starred" : "Browse " + getPresetCategories()[h - 1] + " sounds" + (getPresetCategories()[h - 1] == "Multi" ? " (4-layer stacks: they set up all 4 layers)" : "");
    else if (nameArea.contains (e.position)) tip = "Click to pick any of the 2,888 sounds";
    else if (envArea().contains (e.position)) tip = "Drag the dots: ATTACK, DECAY + SUSTAIN (up/down) and RELEASE of the selected layer";
    else for (int l = 0; l < 4; ++l) if (layerCard (l).contains (e.position)) tip = "Click to select layer " + juce::String (l + 1) + ": the browser, knobs and EDIT page work on it";
    setTooltip (tip);
    setMouseCursor (h >= 0 || nameArea.contains (e.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void TitanSoundPage::mouseDown (const juce::MouseEvent& e)
{
    // right-click a macro: MIDI learn
    for (int i = 0; i < 4; ++i)
        if (e.eventComponent == &macroK[(size_t) i].s && e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            const int cc = proc.ccMap[(size_t) i].load();
            m.addItem (1, "Learn controller knob (turn it next)");
            m.addItem (2, cc >= 0 ? "Forget CC " + juce::String (cc) : juce::String ("Not mapped"), cc >= 0);
            m.showMenuAsync (juce::PopupMenu::Options(), [this, i] (int r) { if (r == 1) proc.learnTarget = i; else if (r == 2) proc.ccMap[(size_t) i] = -1; repaint(); });
            return;
        }
    if (e.eventComponent != this) return;
    for (int i = 0; i < numTabs; ++i) if (tabRect (i).contains (e.position)) { selectCategory (i); return; }
    if (nameArea.contains (e.position)) { showPresetMenu(); return; }
    for (int l = 0; l < 4; ++l) if (layerCard (l).contains (e.position)) { selectLayer (l); return; }
    dragHandle = -1;
    if (envArea().contains (e.position))
    {
        float best = 22;
        for (int i : { 1, 2, 4 }) if (const float d = envPoint (i).getDistanceFrom (e.position); d < best) { best = d; dragHandle = i; }
        for (auto* id : { "amp_a", "amp_d", "amp_s", "amp_r" }) if (dragHandle >= 0) if (auto* r = proc.apvts.getParameter (pre() + id)) r->beginChangeGesture();
    }
}

void TitanSoundPage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragHandle < 0 || e.eventComponent != this) return;
    const auto a = envArea().reduced (18, 22);
    auto set = [this] (const char* id, float v) { if (auto* r = proc.apvts.getParameter (pre() + id)) r->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v)); };
    if (dragHandle == 1) set ("amp_a", (e.position.x - envPoint (0).x) / (a.getWidth() * 0.22f));
    else if (dragHandle == 2) { set ("amp_d", (e.position.x - envPoint (1).x) / (a.getWidth() * 0.22f)); set ("amp_s", (a.getBottom() - e.position.y) / a.getHeight()); }
    else set ("amp_r", (e.position.x - envPoint (3).x) / (a.getWidth() * 0.38f));
    repaint (envArea().expanded (4).toNearestInt());
}

void TitanSoundPage::mouseUp (const juce::MouseEvent&)
{
    if (dragHandle >= 0) for (auto* id : { "amp_a", "amp_d", "amp_s", "amp_r" }) if (auto* r = proc.apvts.getParameter (pre() + id)) r->endChangeGesture();
    dragHandle = -1;
}

void TitanSoundPage::timerCallback()
{
    glow = std::fmod (glow + 0.06f, juce::MathConstants<float>::twoPi);
    if (! isVisible()) return;
    const int w = proc.peakWrite.load (std::memory_order_acquire), n = (int) bars.size();
    for (int i = 0; i < n; ++i)
    {
        const int idx = w - n + i;
        bars[(size_t) i] = idx >= 0 ? proc.peakRing[(size_t) (idx % TitanProcessor::peakSize)].load (std::memory_order_relaxed) : 0.0f;
    }
    if (proc.selectedLayer.load() != layer) selectLayer (proc.selectedLayer.load());
    starBtn.setToggleState (isFavourite (shownPreset()), juce::dontSendNotification);
    if (recBtn.getToggleState() != proc.capturing.load()) recBtn.setToggleState (proc.capturing.load(), juce::dontSendNotification);
    repaint();
}

void TitanSoundPage::paintOverChildren (juce::Graphics& g)
{
    const auto c = starBtn.getBounds().toFloat().getCentre();
    juce::Path star; star.addStar (c, 5, 4.5f, 10.0f, 0.0f);
    if (starBtn.getToggleState()) { g.setColour (th.primary.withAlpha (0.35f)); g.strokePath (star, juce::PathStrokeType (4.0f)); g.setColour (th.primary); g.fillPath (star); }
    else { g.setColour (soft); g.strokePath (star, juce::PathStrokeType (1.4f)); }
    for (auto* b : { &prevBtn, &nextBtn })
    {
        const auto r = b->getBounds().toFloat().getCentre(); const float d = b == &prevBtn ? -1.0f : 1.0f;
        juce::Path ch; ch.startNewSubPath (r.x - 3 * d, r.y - 6); ch.lineTo (r.x + 3 * d, r.y); ch.lineTo (r.x - 3 * d, r.y + 6);
        g.setColour (light); g.strokePath (ch, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (proc.capturing.load())
    {
        const float a = 0.5f + 0.5f * std::sin (glow * 3);
        g.setColour (juce::Colour (0xffff3b30).withAlpha (a)); g.fillEllipse (recBtn.getRight() - 14.0f, recBtn.getY() + 5.0f, 8, 8);
    }
    const int lt = proc.learnTarget.load();
    for (int i = 0; i < 4; ++i)
    {
        const auto r = macroK[(size_t) i].s.getBounds().toFloat();
        if (lt == i) { g.setColour (th.primary.withAlpha (0.5f + 0.5f * std::sin (glow * 3))); g.drawEllipse (r.withSizeKeepingCentre (118, 118).translated (0, -8), 3.0f); }
        else if (const int cc = proc.ccMap[(size_t) i].load(); cc >= 0)
        { g.setColour (th.primary.withAlpha (0.8f)); g.setFont (juce::FontOptions (10.0f, juce::Font::bold)); g.drawText ("CC " + juce::String (cc), (int) r.getRight() - 40, (int) r.getY(), 40, 12, juce::Justification::right); }
    }
}

void TitanSoundPage::paint (juce::Graphics& g)
{
    const auto accent = th.primary;
    const auto& lib = getFactoryPresets();
    const int cur = shownPreset();

    if (th.metal) metal::plate (g, getLocalBounds().toFloat(), 0, juce::Colour (0xff2b2e33)); else g.fillAll (th.bg);
    g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRect (0, 662, W, H - 662);
    g.setColour (juce::Colours::black.withAlpha (0.65f)); g.fillRect (0, 661, W, 1);
    g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (0, 662, W, 1);

    // logo: chrome TITAN with an amber bar
    {
        juce::GlyphArrangement ga; ga.addLineOfText (juce::FontOptions (48.0f, juce::Font::bold), "TITAN", 0, 0);
        juce::Path wp; ga.createPath (wp);
        const auto b = wp.getBounds();
        wp.applyTransform (juce::AffineTransform::scale (1.18f, 1.0f).translated (24.0f - b.getX(), 54.0f - b.getBottom()));
        const auto wb = wp.getBounds();
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillPath (wp, juce::AffineTransform::translation (2, 3));
        juce::ColourGradient cg (juce::Colour (0xfff4f5f7), 0, wb.getY(), juce::Colour (0xff8d9198), 0, wb.getBottom(), false);
        cg.addColour (0.48, juce::Colour (0xffd0d3d8)); cg.addColour (0.52, juce::Colour (0xff70747b)); cg.addColour (0.8, juce::Colour (0xffb9bdc3));
        g.setGradientFill (cg); g.fillPath (wp);
        g.setColour (juce::Colours::white.withAlpha (0.3f)); g.strokePath (wp, juce::PathStrokeType (0.8f));
        g.setColour (accent); g.fillRoundedRectangle (wb.getRight() + 6, wb.getY() + 4, 5, wb.getHeight() - 8, 2);
        g.setColour (accent.withAlpha (0.6f)); g.fillRoundedRectangle (wb.getRight() + 14, wb.getY() + 12, 5, wb.getHeight() - 16, 2);
        g.setFont (juce::FontOptions (12.0f)); g.setColour (juce::Colour (0xffa9adb3));
        g.drawText ("by CYBORG  //  2,888 sounds  //  4 layers", 26, 60, 300, 14, juce::Justification::left);
    }

    // active sound + gain
    const bool multi = proc.getMulti() >= 0;
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold)); g.setColour (juce::Colour (0xffa9adb3));
    g.drawText (multi ? juce::String ("MULTI  (ALL 4 LAYERS)") : "LAYER " + juce::String (layer + 1) + " SOUND", 640, 10, 300, 12, juce::Justification::left);
    g.setFont (juce::FontOptions (21.0f, juce::Font::bold)); g.setColour (light);
    g.drawFittedText (cur >= 0 ? lib[(size_t) cur].name : juce::String ("Init"), nameArea.toNearestInt().withTrimmedTop (6), juce::Justification::centredLeft, 1, 0.75f);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold)); g.setColour (light);
    g.drawText ("OUTPUT GAIN", 1066, 14, 120, 16, juce::Justification::left);
    g.setColour (accent); g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText (juce::String (proc.rawValue ("master_vol"), 1) + " dB", 1150, 10, 110, 24, juce::Justification::right);

    // category tray
    {
        const juce::Rectangle<float> tray (20, 76, 1240, 38);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (tray, 9);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (tray.translated (0, 1), 9, 1.0f);
        for (int i = 0; i < numTabs; ++i)
        {
            const auto r = tabRect (i);
            const bool on = i == category;
            if (on) metal::pill (g, r, true, false, accent, 6);
            else if (i == hoverTab) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 6); }
            g.setColour (on ? juce::Colour (0xff1a0d02) : juce::Colour (0xffc4c8cd));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawFittedText (tabName (i), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
        }
    }

    // glowing screen
    {
        const juce::Rectangle<float> scr (20, 128, 1240, 174);
        metal::screen (g, scr, accent, false, 0.75f);
        const auto area = scr.reduced (14, 16);
        const int n = (int) bars.size();
        float loud = 0; for (auto b : bars) loud = juce::jmax (loud, b);
        const bool live = loud > 0.003f;
        const float bw = area.getWidth() / (float) n;
        juce::Random rnd (cur + 11);
        const auto p = pre();
        const float att = proc.rawValue (p + "amp_a"), dec = proc.rawValue (p + "amp_d"), sus = proc.rawValue (p + "amp_s"), rel = proc.rawValue (p + "amp_r");
        for (int i = 0; i < n; ++i)
        {
            float v;
            if (live) v = juce::jlimit (0.0f, 1.0f, std::pow (bars[(size_t) i] / juce::jmax (0.25f, loud), 0.8f));
            else
            {
                const float t = (float) i / (float) n * 4.0f;
                float env;
                if (t < att) env = t / juce::jmax (0.001f, att);
                else if (t < att + dec) env = 1.0f - (1.0f - sus) * (t - att) / juce::jmax (0.001f, dec);
                else if (t < 2.6f) env = sus;
                else env = sus * std::exp (-(t - 2.6f) * 3.0f / juce::jmax (0.05f, rel));
                v = juce::jmax (0.04f, env) * (0.72f + 0.28f * rnd.nextFloat());
            }
            const float h = juce::jmax (1.5f, v * area.getHeight() * 0.9f);
            const juce::Rectangle<float> bar (area.getX() + (float) i * bw, area.getCentreY() - h * 0.5f, juce::jmax (1.0f, bw - 1.4f), h);
            g.setColour (accent.withAlpha (0.18f)); g.fillRect (bar.expanded (1.2f, 2));
            g.setGradientFill (juce::ColourGradient (accent.brighter (0.35f), 0, bar.getY(), accent.darker (0.15f), 0, bar.getBottom(), false));
            g.fillRect (bar);
        }
        const juce::Rectangle<float> box (900, 136, 352, 42);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (box, 7);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (box, 7, 1.0f);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold)); g.setColour (soft);
        g.drawText ("TRANSPOSE", 904, 142, 82, 28, juce::Justification::centred);
        g.setColour (accent); g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        const int tr = (int) proc.rawValue (p + "transpose");
        g.drawText ((tr > 0 ? "+" : "") + juce::String (tr), 1016, 142, 34, 28, juce::Justification::centred);
        g.setFont (juce::FontOptions (11.5f)); g.setColour (accent.withAlpha (0.8f));
        const juce::String cap = cur >= 0 ? (lib[(size_t) cur].category + "  /  " + lib[(size_t) cur].subtype).toUpperCase() : juce::String ("INIT");
        g.drawText (cap + (live ? "" : "  /  PREVIEW"), 34, 280, 600, 16, juce::Justification::left);
        g.drawText ("4-LAYER SYNTH  /  " + juce::String (proc.getSr() / 1000.0, 1) + " KHZ", 900, 280, 346, 16, juce::Justification::right);
    }

    // layer cards
    for (int l = 0; l < 4; ++l)
    {
        const auto c = layerCard (l);
        const bool sel = l == layer, on = proc.rawValue (Params::layerPrefix (l) + "on") > 0.5f;
        metal::module (g, c, {}, accent, false);
        if (sel) { g.setColour (accent.withAlpha (0.3f)); g.drawRoundedRectangle (c.expanded (2), 12, 4.0f); g.setColour (accent); g.drawRoundedRectangle (c, 11, 1.6f); }
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold)); g.setColour (sel ? accent : soft);
        g.drawText ("LAYER " + juce::String (l + 1), (int) c.getX() + 66, (int) c.getY() + 12, 120, 14, juce::Justification::left);
        const int lp = proc.getLayerPreset (l);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold)); g.setColour (on ? light : faint);
        g.drawFittedText (on && lp >= 0 ? lib[(size_t) lp].name : juce::String ("(off)"), (int) c.getX() + 66, (int) c.getY() + 30, 162, 20, juce::Justification::left, 1, 0.75f);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold)); g.setColour (faint);
        g.drawText ("VOL", (int) c.getX() + 66, (int) c.getY() + 58, 60, 10, juce::Justification::left);
        g.drawText ("PAN", (int) c.getRight() - 70, (int) c.getY() + 32, 56, 10, juce::Justification::centred);
    }

    // envelope map (selected layer's amp envelope)
    {
        const auto ea = envArea();
        metal::screen (g, ea, accent, true, 0.6f);
        juce::Path line; line.startNewSubPath (envPoint (0));
        for (int i = 1; i <= 4; ++i) line.lineTo (envPoint (i));
        juce::Path fillP = line; fillP.closeSubPath();
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.35f), 0, ea.getY(), accent.withAlpha (0.03f), 0, ea.getBottom(), false)); g.fillPath (fillP);
        g.setColour (accent.withAlpha (0.3f)); g.strokePath (line, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent); g.strokePath (line, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (int i : { 1, 2, 3, 4 })
        {
            const auto pt = envPoint (i);
            g.setColour (accent.withAlpha (0.4f)); g.fillEllipse (pt.x - 9, pt.y - 9, 18, 18);
            g.setColour (juce::Colour (0xfffff3e6)); g.fillEllipse (pt.x - 5.5f, pt.y - 5.5f, 11, 11);
            g.setColour (accent); g.drawEllipse (pt.x - 5.5f, pt.y - 5.5f, 11, 11, 2.0f);
        }
        g.setFont (juce::FontOptions (10.5f)); g.setColour (accent.withAlpha (0.75f));
        g.drawText ("ENVELOPE MAP  /  LAYER " + juce::String (layer + 1) + "  /  drag the dots", (int) ea.getX() + 14, (int) ea.getBottom() - 20, 320, 14, juce::Justification::left);
        g.setColour (soft); g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText ("ATTACK", (int) envPoint (1).x - 30, (int) ea.getY() + 4, 60, 12, juce::Justification::centred);
        g.drawText ("DECAY / SUSTAIN", (int) envPoint (2).x - 50, (int) envPoint (2).y - 20, 100, 12, juce::Justification::centred);
        g.drawText ("RELEASE", (int) envPoint (4).x - 50, (int) ea.getBottom() - 20, 100, 12, juce::Justification::centred);
    }

    // voice strip
    {
        const juce::Rectangle<float> strip (20, 598, 680, 50);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (strip, 9);
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (strip.translated (0, 1), 9, 1.0f);
        g.setColour (juce::Colour (0xffc4c8cd));
        for (int i = 0; i < 6; ++i) { const float h = 6.0f + 10.0f * std::abs (std::sin ((float) i * 1.3f)); g.fillRoundedRectangle (36.0f + (float) i * 4.0f, 623.0f - h * 0.5f, 2.2f, h, 1); }
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold)); g.setColour (light);
        g.drawText ("VOICE", 66, 610, 80, 26, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold)); g.setColour (soft);
        g.drawText ("CHORD", 236, 610, 60, 26, juce::Justification::centredRight);
        g.drawText ("GLIDE", 444, 610, 60, 26, juce::Justification::centredRight);
        g.setColour (accent);
        g.drawText (juce::String (juce::roundToInt (proc.rawValue (pre() + "glide") * 1000)) + " ms", 640, 610, 56, 26, juce::Justification::centredRight);
    }

    // lower deck modules
    {
        const float my = 676, mh = 200;
        const auto p = pre();
        metal::module (g, { 20, my, 292, mh }, "FILTER", accent, proc.rawValue (p + "flt_cutoff") < 15000.0f, 1);
        metal::module (g, { 336, my, 292, mh }, "LFO / WOBBLE", accent, proc.rawValue (p + "lfo_cut") > 0.01f, 0);
        metal::module (g, { 652, my, 292, mh }, "SPACE", accent, proc.rawValue (p + "fx_reverb") > 0.01f || proc.rawValue (p + "dly_mix") > 0.01f, 3);
        metal::module (g, { 968, my, 292, mh }, "CYBORG FX", accent, proc.rawValue ("fx_on") > 0.5f, 2);
        g.setColour (faint); g.setFont (juce::FontOptions (10.0f));
        g.drawText ("ON", 968 + 132, my + 116, 28, 12, juce::Justification::centred);
    }

    g.setFont (juce::FontOptions (11.5f));
    g.setColour (hint.isNotEmpty() ? light : faint);
    g.drawFittedText (hint.isNotEmpty() ? hint : juce::String ("Pick a category, step with < >, click a layer to work on it, star favourites. Right-click a macro to map a controller knob."),
                      30, 884, 1220, 14, juce::Justification::centredLeft, 1, 0.85f);
}

// =====================================================================================
//                                    EDIT PAGE
// =====================================================================================
static constexpr int eKnobW = 60, eChoiceW = 92, eToggleW = 70, eRowH = 186, eTop = 60;

void TitanEditPage::addKnob (Section& s, const juce::String& id, const juce::String& text, const juce::String& tip)
{
    Knob k; k.id = id;
    k.slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
    k.slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 66, 15);
    k.slider->setTooltip (tip);
    k.label = std::make_unique<juce::Label> (id, text);
    k.label->setJustificationType (juce::Justification::centred);
    k.label->setFont (juce::FontOptions (10.5f, juce::Font::bold));
    k.label->setInterceptsMouseClicks (false, false);
    addAndMakeVisible (*k.slider); addAndMakeVisible (*k.label);
    knobs.push_back (std::move (k)); s.items.push_back ({ 0, (int) knobs.size() - 1 });
}
void TitanEditPage::addChoice (Section& s, const juce::String& id, const juce::String& text, const juce::StringArray& items, const juce::String& tip)
{
    Choice c; c.id = id;
    c.box = std::make_unique<juce::ComboBox>(); c.box->addItemList (items, 1); c.box->setTooltip (tip);
    c.label = std::make_unique<juce::Label> (id, text);
    c.label->setJustificationType (juce::Justification::centred); c.label->setFont (juce::FontOptions (10.5f, juce::Font::bold));
    addAndMakeVisible (*c.box); addAndMakeVisible (*c.label);
    choices.push_back (std::move (c)); s.items.push_back ({ 1, (int) choices.size() - 1 });
}
void TitanEditPage::addToggle (Section& s, const juce::String& id, const juce::String& text, const juce::String& tip)
{
    Toggle t; t.id = id; t.button = std::make_unique<juce::TextButton> (text);
    t.button->setClickingTogglesState (true); t.button->setTooltip (tip);
    addAndMakeVisible (*t.button);
    toggles.push_back (std::move (t)); s.items.push_back ({ 2, (int) toggles.size() - 1 });
}

TitanEditPage::TitanEditPage (TitanProcessor& p, CyborgLook& lf)
    : proc (p), look (lf), keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    knobs.reserve (100); choices.reserve (12); toggles.reserve (6);
    auto osc = [this] (const juce::String& id, const juce::String& title, bool mod)
    {
        Section s { title, {}, {} };
        addKnob (s, id + "_wave", "WAVE", "Wave shape: sine, triangle, saw, square, pulse, vocal, organ, hollow (blends in between)");
        addKnob (s, id + "_oct", "OCT", "Octave"); addKnob (s, id + "_semi", "SEMI", "Semitones"); addKnob (s, id + "_fine", "FINE", "Fine tune in cents");
        addKnob (s, id + "_level", "LEVEL", "Oscillator level"); addKnob (s, id + "_uni", "UNISON", "Stacked voices for a fat sound");
        addKnob (s, id + "_detune", "DETUNE", "How far apart the unison voices are"); addKnob (s, id + "_spread", "SPREAD", "Stereo spread of the unison voices");
        if (mod) { addKnob (s, "fm", "FM B>A", "FM: osc B bends osc A (bells, EPs, metallic tones)"); addKnob (s, "ring", "RING", "Ring modulation"); }
        sections.push_back (std::move (s));
    };
    osc ("oscA", "OSC A", false);
    osc ("oscB", "OSC B  (also modulates A: FM / RING)", true);
    { Section s { "SUB + NOISE", {}, {} };
      addKnob (s, "sub_level", "SUB", "Sub oscillator level"); addChoice (s, "sub_oct", "SUB OCT", Params::subOctaves, "Sub octave");
      addKnob (s, "noise_level", "NOISE", "Noise level"); addKnob (s, "click", "CLICK", "Hammer click at the start of each note");
      sections.push_back (std::move (s)); }
    { Section s { "FILTER", {}, {} };
      addChoice (s, "flt_type", "TYPE", Params::filterTypes, "Filter type. Vowel = talking basses and choirs");
      addKnob (s, "flt_cutoff", "CUTOFF", "Filter cutoff"); addKnob (s, "flt_res", "RES", "Resonance"); addKnob (s, "flt_drive", "DRIVE", "Filter drive");
      addKnob (s, "flt_env", "ENV AMT", "How much the filter envelope moves the cutoff"); addKnob (s, "flt_key", "KEY TRK", "Higher notes open the filter");
      addKnob (s, "vel_cut", "VEL>CUT", "Harder hits open the filter"); addKnob (s, "vowel", "VOWEL", "A-E-I-O-U (Vowel filter)");
      sections.push_back (std::move (s)); }
    { Section s { "FILTER ENV", {}, {} };
      addKnob (s, "fenv_a", "ATTACK", "Filter envelope attack"); addKnob (s, "fenv_d", "DECAY", "Filter envelope decay");
      addKnob (s, "fenv_s", "SUSTAIN", "Filter envelope sustain"); addKnob (s, "fenv_r", "RELEASE", "Filter envelope release");
      sections.push_back (std::move (s)); }
    { Section s { "AMP ENV", {}, {} };
      addKnob (s, "amp_a", "ATTACK", "Fade-in time"); addKnob (s, "amp_d", "DECAY", "Time to fall to the sustain level");
      addKnob (s, "amp_s", "SUSTAIN", "Level while the key is held"); addKnob (s, "amp_r", "RELEASE", "Ring-out after the key is released");
      sections.push_back (std::move (s)); }
    { Section s { "LFO", {}, {} };
      addChoice (s, "lfo_shape", "SHAPE", Params::lfoShapes, "LFO shape"); addChoice (s, "lfo_sync", "SYNC", Params::lfoSyncs, "Free (Hz) or synced to the tempo");
      addKnob (s, "lfo_rate", "RATE", "LFO speed (Free)"); addKnob (s, "lfo_cut", "> CUTOFF", "LFO to filter (wobble)"); addKnob (s, "lfo_pitch", "> PITCH", "LFO to pitch (vibrato)");
      addKnob (s, "lfo_amp", "> VOLUME", "LFO to volume (tremolo)"); addKnob (s, "lfo_fade", "FADE IN", "LFO fades in after the note starts");
      addToggle (s, "lfo_retrig", "RETRIG", "Restart the LFO on every note");
      sections.push_back (std::move (s)); }
    { Section s { "VOICE", {}, {} };
      addToggle (s, "mono", "MONO", "One note at a time"); addChoice (s, "chord", "CHORD", Params::chordTypes, "One key plays a whole chord");
      addKnob (s, "glide", "GLIDE", "Slide between notes"); addKnob (s, "pitch_env", "P.ENV", "Pitch drop/rise at the start (808 punch)"); addKnob (s, "pitch_dec", "P.DECAY", "How fast the pitch envelope falls");
      sections.push_back (std::move (s)); }
    { Section s { "LAYER FX", {}, {} };
      addKnob (s, "fx_dist", "DISTORT", "Distortion"); addKnob (s, "fx_squash", "SQUASH", "Multiband squash (OTT-style)"); addKnob (s, "fx_crush", "CRUSH", "Bitcrusher");
      addKnob (s, "fx_chorus", "CHORUS", "Chorus"); addKnob (s, "fx_phaser", "PHASER", "Phaser"); addKnob (s, "dly_mix", "DELAY", "Delay amount");
      addChoice (s, "dly_time", "D.TIME", Params::delayTimes, "Delay time (synced)"); addKnob (s, "dly_fb", "FEEDBK", "Delay repeats");
      addKnob (s, "fx_reverb", "REVERB", "Reverb"); addKnob (s, "fx_size", "SIZE", "Room size"); addKnob (s, "fx_width", "WIDTH", "Stereo width"); addKnob (s, "master", "OUTPUT", "Layer sound level");
      sections.push_back (std::move (s)); }
    { Section s { "LAYER MACROS", {}, {} };
      for (int i = 0; i < 4; ++i) addKnob (s, Params::macroIds()[i], Params::macroNames()[i], "This layer's own macro (the big SOUND-page macros move all layers together)");
      sections.push_back (std::move (s)); }

    for (int l = 0; l < 4; ++l)
    {
        auto& t = layerTabs[(size_t) l];
        t.setClickingTogglesState (true); t.setRadioGroupId (51);
        t.onClick = [this, l] { proc.selectedLayer = l; showLayer (l); };
        t.setTooltip ("Edit layer " + juce::String (l + 1));
        addAndMakeVisible (t);
    }
    keyboard.setAvailableRange (24, 96);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, look.theme.primary.withAlpha (0.75f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, look.theme.primary.withAlpha (0.25f));
    addAndMakeVisible (keyboard);
    setSize (W, H);
    showLayer (proc.selectedLayer.load());
}

TitanEditPage::~TitanEditPage()
{
    for (auto& k : knobs) k.attach.reset();
    for (auto& c : choices) c.attach.reset();
    for (auto& t : toggles) t.attach.reset();
}

void TitanEditPage::showLayer (int l)
{
    l = juce::jlimit (0, 3, l);
    const auto& lib = getFactoryPresets();
    for (int i = 0; i < 4; ++i)
    {
        const int lp = proc.getLayerPreset (i);
        layerTabs[(size_t) i].setButtonText ("LAYER " + juce::String (i + 1) + ":  " + (lp >= 0 ? lib[(size_t) lp].name : juce::String ("(empty)")));
        layerTabs[(size_t) i].setToggleState (i == l, juce::dontSendNotification);
        layerTabs[(size_t) i].setColour (juce::TextButton::buttonOnColourId, look.theme.primary);
    }
    if (l == layer) return;
    layer = l;
    const auto prefix = Params::layerPrefix (l);
    for (auto& k : knobs)
    {
        k.attach.reset();
        k.slider->setColour (juce::Slider::rotarySliderFillColourId, look.theme.primary);
        if (auto* p = proc.apvts.getParameter (prefix + k.id))
            k.slider->setDoubleClickReturnValue (true, (double) proc.apvts.getParameterRange (prefix + k.id).convertFrom0to1 (p->getDefaultValue()));
        k.attach = std::make_unique<SA> (proc.apvts, prefix + k.id, *k.slider);
    }
    for (auto& c : choices) { c.attach.reset(); c.attach = std::make_unique<CA> (proc.apvts, prefix + c.id, *c.box); }
    for (auto& t : toggles) { t.attach.reset(); t.button->setColour (juce::TextButton::buttonOnColourId, look.theme.primary); t.attach = std::make_unique<BA> (proc.apvts, prefix + t.id, *t.button); }
    repaint();
}

void TitanEditPage::paint (juce::Graphics& g)
{
    const auto& th = look.theme;
    if (th.metal) metal::plate (g, getLocalBounds().toFloat(), 0, juce::Colour (0xff2b2e33)); else g.fillAll (th.bg);
    for (const auto& s : sections)
    {
        metal::module (g, s.bounds.toFloat(), {}, th.primary, false);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold)); g.setColour (light);
        g.drawText (s.title, s.bounds.getX() + 14, s.bounds.getY() + 8, s.bounds.getWidth() - 20, 14, juce::Justification::left);
    }
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (hint.isNotEmpty() ? light : faint);
    g.drawFittedText (hint.isNotEmpty() ? hint : juce::String ("Every engine control for the selected layer. Double-click a knob to reset it."), 30, 884, 1220, 14, juce::Justification::centredLeft, 1, 0.85f);
}

void TitanEditPage::resized()
{
    for (int l = 0; l < 4; ++l) layerTabs[(size_t) l].setBounds (20 + l * 312, 12, 304, 34);
    keyboard.setBounds (20, 812, 1240, 66);
    keyboard.setKeyWidth (1240.0f / 43.0f); keyboard.setLowestVisibleKey (24);
    auto itemW = [] (const Item& it) { return it.kind == 0 ? eKnobW : it.kind == 1 ? eChoiceW : eToggleW; };
    const std::vector<std::vector<int>> rows { { 0, 1 }, { 2, 3, 4 }, { 5, 6, 7 }, { 8, 9 } };
    const int avail = 1240, gap = 10;
    int y = eTop;
    for (const auto& row : rows)
    {
        std::vector<int> natural; int total = 0;
        for (int si : row) { int w = 24; for (auto& it : sections[(size_t) si].items) w += itemW (it); natural.push_back (w); total += w; }
        const float scale = (float) (avail - gap * ((int) row.size() - 1)) / (float) total;
        int x = 20;
        for (size_t k = 0; k < row.size(); ++k)
        {
            auto& s = sections[(size_t) row[k]];
            const int w = k == row.size() - 1 ? (20 + avail - x) : (int) std::round ((float) natural[k] * scale);
            s.bounds = { x, y, w, eRowH - gap };
            x += w + gap;
            auto inner = s.bounds.reduced (12, 0).withTrimmedTop (30).withTrimmedBottom (10);
            int itemsW = 0; for (auto& it : s.items) itemsW += itemW (it);
            const float extra = juce::jmax (0.0f, (float) (inner.getWidth() - itemsW) / (float) s.items.size());
            float ix = (float) inner.getX();
            for (auto& it : s.items)
            {
                const int iw = itemW (it);
                auto cell = juce::Rectangle<int> ((int) (ix + extra * 0.5f), inner.getY(), iw, inner.getHeight());
                ix += (float) iw + extra;
                if (it.kind == 0) { auto& kn = knobs[(size_t) it.index]; kn.label->setBounds (cell.removeFromTop (14)); kn.slider->setBounds (cell.withSizeKeepingCentre (iw, juce::jmin (cell.getHeight(), 96))); }
                else if (it.kind == 1) { auto& ch = choices[(size_t) it.index]; ch.label->setBounds (cell.removeFromTop (14)); ch.box->setBounds (cell.withSizeKeepingCentre (iw - 6, 28)); }
                else toggles[(size_t) it.index].button->setBounds (cell.withSizeKeepingCentre (iw - 6, 32));
            }
        }
        y += eRowH;
    }
}

// =====================================================================================
//                                     EDITOR
// =====================================================================================
TitanEditor::TitanEditor (TitanProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    look.applyTheme (Theme::get (juce::jlimit (0, Theme::names().size() - 1, titanSettings().getIntValue ("theme", 12))));

    for (auto* b : { &tabSound, &tabEdit, &tabFx }) { b->setClickingTogglesState (true); b->setRadioGroupId (52); addAndMakeVisible (b); }
    tabSound.onClick = [this] { showPage (0); };
    tabEdit.onClick = [this] { showPage (1); };
    tabFx.onClick = [this] { showPage (2); };
    tabSound.setTooltip ("SOUND: browse 2,888 sounds, layers, macros");
    tabEdit.setTooltip ("EDIT: every synth control for the selected layer");
    tabFx.setTooltip ("The full CYBORG multi-FX rack TITAN plays through");

    juce::StringArray skins = Theme::names(); skins.set (6, "From Image (CYBORG FX tab)");
    themeBox.addItemList (skins, 1); themeBox.setItemEnabled (7, false);
    themeBox.setSelectedId (titanSettings().getIntValue ("theme", 12) + 1, juce::dontSendNotification);
    themeBox.setTooltip ("Colour skin");
    themeBox.onChange = [this] { const int i = themeBox.getSelectedId() - 1; if (i == 6 || i < 0) return; titanSettings().setValue ("theme", i); titanSettings().saveIfNeeded(); look.applyTheme (Theme::get (i)); applyTheme(); };
    addAndMakeVisible (themeBox);
    dawBox.addItemList (daw::names(), 1); dawBox.setSelectedId (daw::current() + 1, juce::dontSendNotification);
    dawBox.setTooltip ("Your DAW: sets the note names and the setup guide (?)");
    dawBox.onChange = [this] { daw::set (dawBox.getSelectedId() - 1); repaint(); };
    addAndMakeVisible (dawBox);
    addAndMakeVisible (helpBtn); helpBtn.setTooltip ("Setup guide for your DAW and controller");
    helpBtn.onClick = [this]
    {
        help.setText (titanGuide (daw::current())
                      + "SOUND PAGE\n  Category tabs pick the kind of sound; < > step through it; click the name for the full list; the star adds it to FAVES.\n"
                        "  Multi sounds set up all 4 layers. Single sounds load into the selected layer (click a layer card to select it).\n"
                        "  The 4 big MACROS move all layers at once. Right-click one to map a knob on your controller.\n"
                        "  REC MIDI records what you play; drag the tile into your DAW.\n\n"
                        "EDIT PAGE\n  Every control of the selected layer: 2 oscillators, sub, filter, envelopes, LFO, voice and layer FX.\n\n"
                        "CYBORG FX\n  The full CYBORG rack: 30 effects, 8 slots, LFOs, snapshots, presets. Its QUICK MAP and pads work as in CYBORG.\n");
        help.setVisible (true); helpClose.setVisible (true); help.toFront (false); helpClose.toFront (false);
    };
    help.setMultiLine (true); help.setReadOnly (true); help.setFont (juce::FontOptions (14.0f));
    help.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xf0181a1e));
    help.setColour (juce::TextEditor::textColourId, light);
    help.setColour (juce::TextEditor::outlineColourId, look.theme.primary);
    addChildComponent (help); addChildComponent (helpClose);
    helpClose.onClick = [this] { help.setVisible (false); helpClose.setVisible (false); };

    sound = std::make_unique<TitanSoundPage> (proc, look);
    edit = std::make_unique<TitanEditPage> (proc, look);
    fxEditor.reset (proc.fx.createEditor());
    sound->onOpenRack = [this] { showPage (2); };
    addChildComponent (*sound); addChildComponent (*edit); addChildComponent (*fxEditor);

    applyTheme();
    setResizable (true, true);
    setResizeLimits (baseW * 3 / 5, baseH * 3 / 5, baseW * 2, baseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    setSize (baseW, baseH);
    showPage (juce::jlimit (0, 2, titanSettings().getIntValue ("page", 0)));
    startTimerHz (30);
}

TitanEditor::~TitanEditor() { stopTimer(); sound.reset(); edit.reset(); fxEditor.reset(); setLookAndFeel (nullptr); }

void TitanEditor::applyTheme()
{
    for (auto* b : { &tabSound, &tabEdit, &tabFx, &helpBtn, &helpClose }) b->setColour (juce::TextButton::buttonOnColourId, look.theme.primary);
    if (sound) sound->applyColours();
    if (edit) { const int l = edit->shownLayer(); edit->showLayer ((l + 1) % 4); edit->showLayer (l); }
    for (auto* c : getChildren()) { c->sendLookAndFeelChange(); c->repaint(); }
    repaint();
}

void TitanEditor::showPage (int pg)
{
    page = juce::jlimit (0, 2, pg);
    tabSound.setToggleState (page == 0, juce::dontSendNotification);
    tabEdit.setToggleState (page == 1, juce::dontSendNotification);
    tabFx.setToggleState (page == 2, juce::dontSendNotification);
    sound->setVisible (page == 0); edit->setVisible (page == 1); fxEditor->setVisible (page == 2);
    if (page == 1) edit->showLayer (proc.selectedLayer.load());
    titanSettings().setValue ("page", page);
    repaint();
}

juce::String TitanEditor::hintFor (juce::Component* c) const
{
    for (auto* x = c; x != nullptr && x != this; x = x->getParentComponent())
    {
        if (x == fxEditor.get()) return {};
        auto* tc = dynamic_cast<juce::TooltipClient*> (x);
        const auto tip = tc ? tc->getTooltip() : juce::String();
        if (tip.isEmpty()) continue;
        juce::String value;
        if (auto* s = dynamic_cast<juce::Slider*> (x)) value = s->getTextFromValue (s->getValue());
        else if (auto* cb = dynamic_cast<juce::ComboBox*> (x)) value = cb->getText();
        else if (auto* b = dynamic_cast<juce::Button*> (x); b && b->getClickingTogglesState()) value = b->getToggleState() ? "ON" : "OFF";
        return value.isNotEmpty() ? value + "   |   " + tip : tip;
    }
    return {};
}

void TitanEditor::timerCallback()
{
    auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    const auto h = (under != nullptr && isParentOf (under)) ? hintFor (under) : juce::String();
    if (page == 0) sound->hint = h;
    if (page == 1)
    {
        if (edit->hint != h) { edit->hint = h; edit->repaint (0, 870, TitanEditPage::W, 30); }
        if (proc.selectedLayer.load() != edit->shownLayer()) edit->showLayer (proc.selectedLayer.load());
    }
}

void TitanEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / (float) baseW;
    g.addTransform (juce::AffineTransform::scale (sc));
    g.fillAll (look.theme.bg);
    if (look.theme.metal) metal::plate (g, { 0, 0, (float) baseW, (float) tabH }, 0, juce::Colour (0xff1e2024));
    else { g.setColour (look.theme.panel); g.fillRect (0, 0, baseW, tabH); }
    g.setColour (juce::Colours::black); g.fillRect (0, tabH - 1, baseW, 1);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold)); g.setColour (look.theme.dim.brighter (0.3f));
    static const char* titles[] { "CYBORG TITAN  >  SOUND", "CYBORG TITAN  >  EDIT", "CYBORG TITAN  >  CYBORG FX RACK" };
    g.drawText (titles[page], 20, 0, 360, tabH, juce::Justification::centredLeft);
}

void TitanEditor::resized()
{
    const float sc = (float) getWidth() / (float) baseW;
    auto R = [sc] (int x, int y, int w, int h) { return juce::Rectangle<int> (juce::roundToInt ((float) x * sc), juce::roundToInt ((float) y * sc), juce::roundToInt ((float) w * sc), juce::roundToInt ((float) h * sc)); };
    themeBox.setBounds (R (380, 6, 170, 28)); dawBox.setBounds (R (556, 6, 140, 28)); helpBtn.setBounds (R (702, 6, 28, 28));
    tabSound.setBounds (R (836, 6, 136, 28)); tabEdit.setBounds (R (980, 6, 136, 28)); tabFx.setBounds (R (1124, 6, 136, 28));
    for (auto* pg : { static_cast<juce::Component*> (sound.get()), static_cast<juce::Component*> (edit.get()) })
    { pg->setTransform ({}); pg->setBounds (0, tabH, TitanSoundPage::W, TitanSoundPage::H); pg->setTransform (juce::AffineTransform::scale (sc)); }
    fxEditor->setBounds (0, juce::roundToInt (tabH * sc), getWidth(), getHeight() - juce::roundToInt (tabH * sc));
    help.setBounds (R (140, 90, 1000, 720)); helpClose.setBounds (R (1040, 820, 100, 32));
}
