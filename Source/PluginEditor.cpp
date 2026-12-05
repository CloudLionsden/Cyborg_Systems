#include "PluginEditor.h"

// ---------------- persistent default skin (so new instances open with your look) ----------------
static juce::PropertiesFile& settings()
{
    static juce::PropertiesFile::Options o = []
    {
        juce::PropertiesFile::Options op;
        op.applicationName = "CYBORG"; op.filenameSuffix = ".settings";
        op.folderName = "CYBORG"; op.osxLibrarySubFolder = "Application Support";
        return op;
    }();
    static juce::PropertiesFile pf (o);
    return pf;
}

// ---------------- DAW note names + setup guides ----------------
namespace daw
{
    const juce::StringArray& names() { static const juce::StringArray n { "FL Studio", "Ableton Live", "Reason", "Maschine", "Other DAW" }; return n; }
    int current() { return juce::jlimit (0, 4, settings().getIntValue ("daw", 0)); }
    void set (int i) { settings().setValue ("daw", i); settings().saveIfNeeded(); }
    juce::String note (int n)
    {
        static const int middleC[] { 5, 3, 3, 3, 4 };   // octave number each DAW gives MIDI note 60 (check your piano roll)
        return n < 0 ? juce::String ("-") : juce::MidiMessage::getMidiNoteName (n, true, true, middleC[current()]);
    }
    juce::String guide (int i)
    {
        switch (i)
        {
            case 0: return
                "FL STUDIO 24 SETUP\n"
                "  CYBORG goes on a MIXER INSERT. CYBORG STATION goes in the CHANNEL RACK (it's an instrument).\n"
                "  Knobs, no routing needed: move a knob in CYBORG, then FL menu Tools > Last tweaked > Link to controller, and move your hardware knob.\n"
                "  Pads, slices and QUICK MAP need MIDI to reach CYBORG: click the gear on CYBORG's plugin window > MIDI > set Input port to 1.\n"
                "  Then Channel Rack > Add > MIDI Out, set its Port to 1, and keep that channel selected while you play your controller.\n"
                "  In FL's piano roll the pads are the notes shown on each pad (default C3-G3) and slices start at C5 (middle C).\n"
                "  STATION MIDI OUT: STATION gear > MIDI > Output port 2, then set another plugin's Input port to 2.\n\n";
            case 1: return
                "ABLETON LIVE SETUP\n"
                "  CYBORG goes on an audio (or instrument) track. CYBORG STATION goes on a MIDI track as an instrument.\n"
                "  Pads, slices and QUICK MAP: make a MIDI track, set its 'MIDI To' to CYBORG's track and pick CYBORG in the second menu; set Monitor to In.\n"
                "  Knobs: use QUICK MAP, or click Configure on the plugin, move CYBORG knobs, then Ctrl/Cmd+M to MIDI-map them.\n"
                "  Push and other auto-mapping controllers show page 1 as MACRO 1-4, MORPH, FILTER, MIX, EVOLVE.\n"
                "  Pads default to C1-G1 and slices start at C3 (middle C) in Live's piano roll.\n\n";
            case 2: return
                "REASON SETUP\n"
                "  Reason 12.5 or later runs VST3 plugins in the Reason app (not inside the Reason Rack Plugin).\n"
                "  Add CYBORG as an effect after a device or audio track; add CYBORG STATION as an instrument.\n"
                "  Knobs: use Reason's Remote Override on CYBORG's parameters, or QUICK MAP if your keyboard's MIDI reaches CYBORG.\n"
                "  STATION's MIDI OUT won't work in Reason: Reason doesn't accept MIDI from plugins. STATION's sound works normally.\n"
                "  If the pad labels look one octave off from Reason's piano roll, pick 'Other DAW' here.\n\n";
            case 3: return
                "MASCHINE SETUP\n"
                "  Load CYBORG as an FX plugin on a Sound or Group; load CYBORG STATION as an instrument plugin on a Sound.\n"
                "  The hardware knobs show CYBORG's parameters in pages of 8. Page 1 = MACRO 1-4, MORPH, FILTER, MIX, EVOLVE;\n"
                "  page 2 = LOOP, VARY, PAN, WIDTH, OUTPUT, PITCH, LOOP DRY/WET, SLICE; page 3 = the 8 performance pads.\n"
                "  STATION page 1 = PLAY, TONE, CHARACTER, STRUM, GATE, VOLUME, MELODY VOLUME, MASTER.\n"
                "  Pads and slices respond to MIDI notes reaching the plugin; the on-screen pads and the knob pages always work.\n\n";
            default: return
                "SETUP\n"
                "  CYBORG is an effect (put it on a track or bus); CYBORG STATION is an instrument.\n"
                "  Route your controller's MIDI to CYBORG for pads, slices and QUICK MAP; knobs can also be mapped with your DAW's own MIDI mapping.\n\n";
        }
    }
}

// ---------------- Look & feel ----------------
void CyborgLook::applyTheme (const Theme& t)
{
    theme = t;
    setColour (juce::ComboBox::backgroundColourId, t.panel);
    setColour (juce::ComboBox::textColourId, t.text);
    setColour (juce::ComboBox::outlineColourId, t.line.brighter (0.3f));
    setColour (juce::ComboBox::arrowColourId, t.secondary);
    setColour (juce::PopupMenu::backgroundColourId, t.panel);
    setColour (juce::PopupMenu::textColourId, t.text);
    setColour (juce::PopupMenu::headerTextColourId, t.secondary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.secondary.withAlpha (0.3f));
    setColour (juce::PopupMenu::highlightedTextColourId, t.text);
    setColour (juce::TextButton::textColourOffId, t.dim.brighter (0.2f));
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::Label::textColourId, t.dim.brighter (0.15f));
    setColour (juce::Slider::textBoxTextColourId, t.text);
    setColour (juce::Slider::textBoxOutlineColourId, t.line);
    setColour (juce::Slider::textBoxBackgroundColourId, t.panel.withAlpha (0.8f));
    setColour (juce::AlertWindow::backgroundColourId, t.panel);
    setColour (juce::AlertWindow::textColourId, t.text);
    setColour (juce::TextEditor::backgroundColourId, t.bg);
    setColour (juce::TextEditor::textColourId, t.text);
    if (t.metal)
    {
        setColour (juce::Slider::textBoxTextColourId, t.primary);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, t.text);
        setColour (juce::TextButton::textColourOffId, t.text.withAlpha (0.75f));
        setColour (juce::TextButton::textColourOnId, juce::Colour (0xff1a0d02));
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1b1d21));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff202327));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, t.primary.withAlpha (0.85f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xff1a0d02));
    }
}

void CyborgLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle st, juce::Slider& s)
{
    if (! theme.metal || ! (st == juce::Slider::LinearHorizontal || st == juce::Slider::LinearVertical))
    { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, st, s); return; }
    const bool horiz = st == juce::Slider::LinearHorizontal;
    auto accent = s.findColour (juce::Slider::trackColourId);
    if (accent == juce::Colour()) accent = theme.primary;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float th = horiz ? juce::jmin (12.0f, r.getHeight() * 0.45f) : juce::jmin (12.0f, r.getWidth() * 0.45f);
    auto groove = horiz ? r.withSizeKeepingCentre (r.getWidth(), th) : r.withSizeKeepingCentre (th, r.getHeight());
    g.setColour (juce::Colour (0xff0b0c0e)); g.fillRoundedRectangle (groove.expanded (1.5f), th * 0.5f + 1.5f);
    g.setColour (juce::Colour (0xff1d2024)); g.fillRoundedRectangle (groove, th * 0.5f);
    auto fill = horiz ? groove.withRight (pos) : groove.withTop (pos);
    g.setGradientFill (horiz ? juce::ColourGradient (accent.darker (0.6f), groove.getX(), 0, accent, pos, 0, false)
                             : juce::ColourGradient (accent.darker (0.6f), 0, groove.getBottom(), accent, 0, pos, false));
    g.fillRoundedRectangle (fill, th * 0.5f);
    auto thumb = horiz ? juce::Rectangle<float> (pos - 9, groove.getCentreY() - th, 18, th * 2) : juce::Rectangle<float> (groove.getCentreX() - th, pos - 9, th * 2, 18);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (thumb.translated (0, 2), 3);
    metal::plate (g, thumb, 3, juce::Colour (0xff9a9ea4));
    g.setColour (accent);
    if (horiz) g.fillRect (thumb.getCentreX() - 1.5f, thumb.getY() + 3, 3.0f, thumb.getHeight() - 6);
    else g.fillRect (thumb.getX() + 3, thumb.getCentreY() - 1.5f, thumb.getWidth() - 6, 3.0f);
}

void CyborgLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) / 2.0f;
    const auto c = r.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    if (theme.metal)
    {
        const bool bip = s.getMinimum() < 0 && s.getMaximum() > 0;
        metal::knob (g, c, rad - 4, ang, a0, a1, bip ? (a0 + a1) * 0.5f : a0, accent);
        return;
    }

    juce::Path track; track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
    g.setColour (theme.line.brighter (0.1f)); g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float start = bipolar ? (a0 + a1) * 0.5f : a0;
    juce::Path val; val.addCentredArc (c.x, c.y, rad, rad, 0, juce::jmin (start, ang), juce::jmax (start, ang), true);
    g.setColour (accent.withAlpha (0.25f)); g.strokePath (val, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent); g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (theme.panel); g.fillEllipse (c.x - rad * 0.68f, c.y - rad * 0.68f, rad * 1.36f, rad * 1.36f);
    g.setColour (theme.line.brighter (0.2f)); g.drawEllipse (c.x - rad * 0.68f, c.y - rad * 0.68f, rad * 1.36f, rad * 1.36f, 1.5f);
    juce::Path tick; tick.addRoundedRectangle (-1.5f, -rad * 0.62f, 3.0f, rad * 0.32f, 1.5f);
    g.setColour (accent); g.fillPath (tick, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void CyborgLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    auto accent = b.findColour (juce::TextButton::buttonOnColourId);
    if (theme.metal) { metal::pill (g, r, b.getToggleState(), over, accent); return; }
    if (b.getToggleState())
    {
        g.setColour (accent.withAlpha (0.35f)); g.fillRoundedRectangle (r.expanded (1.5f), 7.0f);
        g.setColour (accent); g.fillRoundedRectangle (r, 6.0f);
    }
    else
    {
        g.setColour (theme.panel.brighter (over ? 0.15f : 0.0f).withAlpha (0.92f)); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (accent.withAlpha (over ? 0.95f : 0.55f)); g.drawRoundedRectangle (r, 6.0f, 1.5f);
    }
}

void CyborgLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1);
    if (theme.metal)
    {
        metal::pill (g, r, false, box.isMouseOver (true), theme.primary, 5);
        juce::Path arrow; const float ax = (float) w - 14, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (theme.primary); g.fillPath (arrow);
        return;
    }
    g.setColour (theme.panel.withAlpha (0.92f)); g.fillRoundedRectangle (r, 5);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 5, 1.2f);
    juce::Path arrow; const float ax = (float) w - 14, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (theme.secondary); g.fillPath (arrow);
}

// ---------------- Step strip ----------------
void StepStrip::paint (juce::Graphics& g)
{
    const bool on = proc.apvts.getRawParameterValue (CyborgProcessor::slotId (slot, "seq"))->load() > 0.5f;
    const int cur = proc.currentStep.load();
    const float w = (float) getWidth() / CyborgProcessor::numSteps, h = (float) getHeight();
    g.setColour (th.bg.withAlpha (0.7f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4);
    for (int k = 0; k < CyborgProcessor::numSteps; ++k)
    {
        const float v = proc.steps[(size_t) slot][(size_t) k].load();
        auto cell = juce::Rectangle<float> (k * w + 1.5f, 2, w - 3, h - 4);
        g.setColour (th.line.withAlpha ((k % 4 == 0 ? 0.9f : 0.55f) * (on ? 1.0f : 0.45f))); g.fillRoundedRectangle (cell, 2);
        auto bar = cell.withTop (cell.getBottom() - cell.getHeight() * v);
        g.setColour (accent.withAlpha (on ? (k == cur ? 1.0f : 0.75f) : 0.12f)); g.fillRoundedRectangle (bar, 2);
        if (on && k == cur) { g.setColour (th.text.withAlpha (0.8f)); g.drawRoundedRectangle (cell, 2, 1.2f); }
    }
    if (! on)
    {
        g.setColour (th.dim); g.setFont (juce::FontOptions (h * 0.32f, juce::Font::bold));
        g.drawText ("press SEQ to use steps", getLocalBounds(), juce::Justification::centred);
    }
}

void StepStrip::setFromMouse (const juce::MouseEvent& e, bool toggle)
{
    const int k = stepAt ((float) e.x);
    if (toggle)
    {
        dragValue = proc.steps[(size_t) slot][(size_t) k].load() > 0.5f ? 0.0f : 1.0f;
        proc.setStep (slot, k, dragValue);
    }
    else
    {
        const float v = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.y / (float) getHeight());
        proc.setStep (slot, k, dragValue > 0.5f ? juce::jmax (0.15f, std::round (v * 4.0f) / 4.0f) : 0.0f);
    }
    repaint();
}

void StepStrip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (1, "All on"); m.addItem (2, "All off"); m.addItem (3, "Every beat"); m.addItem (4, "Off-beats");
        m.addItem (5, "Every 2nd step"); m.addItem (6, "Random"); m.addItem (7, "Rising ramp");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
        {
            juce::Random rnd;
            for (int k = 0; k < CyborgProcessor::numSteps; ++k)
            {
                float v = 1;
                switch (r)
                {
                    case 2: v = 0; break;
                    case 3: v = k % 4 == 0 ? 1.f : 0.f; break;
                    case 4: v = k % 4 == 2 ? 1.f : 0.f; break;
                    case 5: v = k % 2 == 0 ? 1.f : 0.f; break;
                    case 6: v = rnd.nextFloat() < 0.5f ? 1.f : 0.f; break;
                    case 7: v = (float) ((k % 4) + 1) / 4.0f; break;
                    case 1: break;
                    default: return;
                }
                proc.setStep (slot, k, v);
            }
            repaint();
        });
        return;
    }
    setFromMouse (e, true);
}

void StepStrip::mouseDrag (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) setFromMouse (e, false); }

// ---------------- Slice strip ----------------
void SliceStrip::paint (juce::Graphics& g)
{
    const bool on = proc.apvts.getRawParameterValue ("slice_on")->load() > 0.5f;
    const int ns = count(); const float w = (float) getWidth() / (float) ns, h = (float) getHeight();
    const auto& lp = proc.getLooper();
    const int playing = proc.looping.load() ? juce::jlimit (0, ns - 1, (int) (lp.playhead.load() * (float) ns)) : -1;
    g.setColour (th.bg.withAlpha (0.7f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4);
    for (int i = 0; i < ns; ++i)
    {
        auto c = juce::Rectangle<float> ((float) i * w + 1, 1, w - 2, h - 2);
        const bool cur = on && i == playing;
        g.setColour (cur ? th.primary : th.line.withAlpha (on ? 0.9f : 0.4f)); g.fillRoundedRectangle (c, 3);
        const juce::String lab = proc.sliceLabel (i);
        g.setColour (cur ? juce::Colours::black : (on ? (lab.endsWith ("R") ? th.tertiary : th.text) : th.dim));
        g.setFont (juce::FontOptions (juce::jmin (h * 0.5f, w * 0.55f), juce::Font::bold));
        g.drawText (lab, c, juce::Justification::centred);
    }
}

void SliceStrip::mouseDown (const juce::MouseEvent& e)
{
    const int ns = count(), step = juce::jlimit (0, ns - 1, (int) ((float) e.x / (float) getWidth() * (float) ns));
    auto& lp = proc.getLooperRW();
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m, src;
        for (int k = 0; k < ns; ++k) src.addItem (10 + k, "Slice " + juce::String (k + 1), true, (lp.order[(size_t) step].load() & 0xFF) == k);
        m.addSubMenu ("Play slice...", src);
        m.addItem (1, "Reverse this step", true, (lp.order[(size_t) step].load() & cyborg::Looper::reverseFlag) != 0);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, step] (int r)
        {
            auto& l = proc.getLooperRW();
            if (r == 1) l.order[(size_t) step] = l.order[(size_t) step].load() ^ cyborg::Looper::reverseFlag;
            else if (r >= 10) l.order[(size_t) step] = (r - 10) | (l.order[(size_t) step].load() & cyborg::Looper::reverseFlag);
            repaint();
        });
        return;
    }
    lp.trigPos = 0; lp.trigSlice = lp.order[(size_t) step].load() & 0xFF;   // audition while held
}

// ---------------- Performance pad ----------------
void PerfPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    const bool down = proc.padHeld[(size_t) index].load() || (param() != nullptr && param()->getValue() > 0.5f);
    const float lv = juce::jmax (proc.padLevelView[(size_t) index].load(), down ? 1.0f : 0.0f);
    g.setColour (th.panel.brighter (0.05f)); g.fillRoundedRectangle (r, 6);
    if (lv > 0.01f) { g.setColour (accent.withAlpha (0.25f + 0.6f * lv)); g.fillRoundedRectangle (r, 6); }
    g.setColour (accent.withAlpha (0.4f + 0.6f * lv)); g.drawRoundedRectangle (r, 6, 1.5f);
    const float h = (float) getHeight();
    g.setColour (lv > 0.5f ? juce::Colours::black : th.text);
    g.setFont (juce::FontOptions (h * 0.3f, juce::Font::bold));
    g.drawText (CyborgProcessor::padNames[index], r.withTrimmedBottom (h * 0.3f), juce::Justification::centred);
    g.setFont (juce::FontOptions (h * 0.22f));
    g.setColour ((lv > 0.5f ? juce::Colours::black : th.dim).withAlpha (0.9f));
    g.drawText (daw::note (proc.padNote[(size_t) index].load()), r.withTrimmedTop (h * 0.55f), juce::Justification::centred);
}

// ---------------- XY pad ----------------
void XYPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1);
    g.setColour (th.bg.withAlpha (0.75f)); g.fillRoundedRectangle (r, 6);
    g.setColour (th.line); for (int i = 1; i < 4; ++i) { g.drawVerticalLine ((int) (r.getX() + r.getWidth() * i / 4), r.getY(), r.getBottom()); g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * i / 4), r.getX(), r.getRight()); }
    g.setColour (th.quaternary.withAlpha (0.7f)); g.drawRoundedRectangle (r, 6, 1.3f);
    const float x = proc.apvts.getRawParameterValue ("macro1")->load(), y = proc.apvts.getRawParameterValue ("macro2")->load();
    const float px = r.getX() + x * r.getWidth(), py = r.getBottom() - y * r.getHeight();
    g.setColour (th.quaternary.withAlpha (0.3f)); g.fillEllipse (px - 10, py - 10, 20, 20);
    g.setColour (th.quaternary); g.fillEllipse (px - 5, py - 5, 10, 10);
    g.setColour (th.dim); g.setFont (juce::FontOptions ((float) getHeight() * 0.1f, juce::Font::bold));
    g.drawText ("X: M1", r.reduced (4), juce::Justification::bottomRight); g.drawText ("Y: M2", r.reduced (4), juce::Justification::topLeft);
}
void XYPad::mouseDown (const juce::MouseEvent& e)
{
    proc.apvts.getParameter ("macro1")->beginChangeGesture(); proc.apvts.getParameter ("macro2")->beginChangeGesture(); move (e);
}
void XYPad::mouseUp (const juce::MouseEvent&)
{
    proc.apvts.getParameter ("macro1")->endChangeGesture(); proc.apvts.getParameter ("macro2")->endChangeGesture();
}
void XYPad::move (const juce::MouseEvent& e)
{
    proc.apvts.getParameter ("macro1")->setValueNotifyingHost (juce::jlimit (0.f, 1.f, (float) e.x / (float) getWidth()));
    proc.apvts.getParameter ("macro2")->setValueNotifyingHost (juce::jlimit (0.f, 1.f, 1.0f - (float) e.y / (float) getHeight()));
    repaint();
}

// ---------------- Drag-out tile ----------------
void DragTile::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1);
    const bool has = file.existsAsFile();
    g.setColour (has ? th.primary.withAlpha (0.2f) : th.bg.withAlpha (0.6f)); g.fillRoundedRectangle (r, 6);
    g.setColour (has ? th.primary : th.line); g.drawRoundedRectangle (r, 6, has ? 1.6f : 1.0f);
    g.setColour (has ? th.text : th.dim); g.setFont (juce::FontOptions ((float) getHeight() * 0.36f, juce::Font::bold));
    g.drawText (has ? label : emptyText, r, juce::Justification::centred);
}
void DragTile::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && file.existsAsFile() && e.getDistanceFromDragStart() > 6)
    {
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
    }
}

// ---------------- Preset browser ----------------
static juce::StringArray favorites() { juce::StringArray f; f.addTokens (settings().getValue ("favorites", ""), "\n", {}); f.removeEmptyStrings(); return f; }

PresetBrowser::PresetBrowser (const Theme& t) : th (t)
{
    for (auto* name : { "All", "Favorites", "Lo-Fi", "Glitch", "Space", "Rhythm", "Pitch", "Texture", "User",
                        "Vocals", "Drill", "Trap", "West Coast", "NY", "South", "Afrobeats", "Amapiano", "R&B", "Phonk", "Jersey", "Latin" })
    {
        auto* b = tagButtons.add (new juce::TextButton (name));
        b->setClickingTogglesState (true); b->setRadioGroupId (77);
        b->onClick = [this, b] { tag = b->getName(); refilter(); };   // name = tag, text may be shortened
        if (b->getName() == "West Coast") b->setButtonText ("W. Coast");
        addAndMakeVisible (b);
    }
    tagButtons[0]->setToggleState (true, juce::dontSendNotification);
    search.setTextToShowWhenEmpty ("Search presets...", th.dim);
    search.onTextChange = [this] { refilter(); };
    addAndMakeVisible (search);
    list.setRowHeight (28); list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (list);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

bool PresetBrowser::isFavorite (const juce::String& n) const { return favorites().contains (n); }
void PresetBrowser::toggleFavorite (const juce::String& n)
{
    auto f = favorites(); if (f.contains (n)) f.removeString (n); else f.add (n);
    settings().setValue ("favorites", f.joinIntoString ("\n")); settings().saveIfNeeded();
}

void PresetBrowser::refilter()
{
    shown.clear();
    const auto q = search.getText().trim();
    for (auto& e : all)
    {
        if (tag == "Favorites" && ! isFavorite (e.name)) continue;
        if (tag != "All" && tag != "Favorites" && e.tag != tag) continue;
        if (q.isNotEmpty() && ! e.name.containsIgnoreCase (q) && ! e.tag.containsIgnoreCase (q)) continue;
        shown.add (e);
    }
    list.updateContent(); list.repaint();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.expanded (4), 14);
    g.setColour (th.panel); g.fillRoundedRectangle (r, 12);
    g.setColour (th.secondary); g.drawRoundedRectangle (r, 12, 1.6f);
    g.setFont (juce::FontOptions ((float) getHeight() * 0.035f, juce::Font::bold));
    g.drawText ("PRESET BROWSER", r.reduced (18, 12).removeFromTop ((float) getHeight() * 0.05f), juce::Justification::left);
    g.setColour (th.dim); g.setFont (juce::FontOptions ((float) getHeight() * 0.024f));
    g.drawText ("Click a preset to load it. Click the star to add it to Favorites. Second row = genre packs.", r.reduced (18, 12).removeFromBottom ((float) getHeight() * 0.04f), juce::Justification::left);
}

void PresetBrowser::resized()
{
    const float s = (float) getHeight() / 560.0f;
    auto S = [s] (int x, int y, int w, int h) { return juce::Rectangle<int> (juce::roundToInt (x * s), juce::roundToInt (y * s), juce::roundToInt (w * s), juce::roundToInt (h * s)); };
    close.setBounds (S (600, 12, 80, 26));
    search.setBounds (S (18, 48, 664, 28)); search.setFont (juce::FontOptions (14.0f * s));
    for (int i = 0; i < 9; ++i) tagButtons[i]->setBounds (S (18 + i * 74, 84, 70, 26));
    for (int i = 9; i < tagButtons.size(); ++i) tagButtons[i]->setBounds (S (18 + (i - 9) * 56, 114, 53, 24));
    list.setBounds (S (18, 146, 664, 374)); list.setRowHeight (juce::roundToInt (28 * s));
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, shown.size())) return;
    const auto& e = shown.getReference (row);
    if (selected || row % 2 == 0) { g.setColour (selected ? th.secondary.withAlpha (0.25f) : th.bg.withAlpha (0.35f)); g.fillRect (0, 0, w, h); }
    const bool fav = isFavorite (e.name);
    juce::Path star; star.addStar ({ h * 0.6f, h * 0.5f }, 5, h * 0.16f, h * 0.36f);
    if (fav) { g.setColour (th.tertiary); g.fillPath (star); } else { g.setColour (th.dim); g.strokePath (star, juce::PathStrokeType (1.2f)); }
    g.setColour (th.text); g.setFont (juce::FontOptions (h * 0.5f, juce::Font::bold));
    g.drawText (e.name, (int) (h * 1.3f), 0, w - h * 5, h, juce::Justification::left);
    g.setColour (th.secondary); g.setFont (juce::FontOptions (h * 0.42f));
    g.drawText (e.tag.toUpperCase(), w - h * 4, 0, (int) (h * 3.6f), h, juce::Justification::right);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, shown.size())) return;
    if (e.x < list.getRowHeight() * 1.2f) { toggleFavorite (shown[row].name); if (tag == "Favorites") refilter(); list.repaint(); return; }
    if (onLoad) onLoad (shown[row]);
}

// ---------------- Editor ----------------
static const char* helpText =
"CYBORG v3.6  -  QUICK GUIDE\n\n"
"LOOPER / SAMPLER\n"
"  LOOP grabs the last 1, 2 or 4 bars you played and loops them. Press again to go back to live.\n"
"  LOAD (or drag a WAV/AIFF/FLAC/OGG onto CYBORG) to loop a sample instead. 'Fit to bars' matches it to your tempo.\n"
"  FLIP plays the loop backwards. LOOP PITCH changes it by up to 12 semitones.\n\n"
"FX RACK (8 SLOTS)\n"
"  Pick an effect in each slot. AMOUNT = how much. The middle knob changes name with the effect (SIZE, RATE, CHORD...).\n"
"  DRY/WET blends that slot only. S = solo the slot. ON = bypass. < and > move the slot earlier or later.\n"
"  SEQ turns on the 16-step strip: click steps on/off, drag up/down for level, right-click for patterns.\n"
"  Chain runs slots in order; Parallel runs them side by side. RANDOMIZE builds a new rack.\n\n"
"PERFORM PADS\n"
"  Hold a pad (or play the MIDI note shown on it) for an instant effect; let go and it snaps back. MAP sets your own pad notes.\n"
"  REC records CYBORG's output. When you stop, drag the tile into your DAW's playlist (click it to find the file).\n\n"
"MACROS + XY PAD\n"
"  Each macro moves many knobs at once. Right-click any knob > Assign to Macro.\n"
"  The XY pad plays Macro 1 (left/right) and Macro 2 (up/down). Factory presets come with macros already set.\n\n"
"QUICK MAP (any MIDI controller)\n"
"  Click MAP (PERFORM panel), then follow the hint bar: turn 8 knobs (Macros 1-4, Morph, Filter, Mix, Evolve), hit 8 pads, press 1 key for slices.\n"
"  SKIP keeps a step as it is, DONE finishes. Your setup is saved with the project and stays when you change presets.\n\n"
"MIDI LEARN\n"
"  Right-click any knob > MIDI Learn, then move a knob on your controller.\n"
"  In FL Studio, send MIDI to CYBORG from the Channel Rack (MIDI Out channel set to CYBORG's port).\n\n"
"SNAPSHOTS\n"
"  SET A, change things, SET B, then turn MORPH to blend between them.\n\n"
"LFOs\n"
"  Rate, shape (Sine, Triangle, Saw, Square, Random, Follower) and target. Follower moves with your input level, so drums can pump an effect.\n\n"
"LOGO, PAN, AUTOMATION\n"
"  SKIN > Logo style picks Circuit, Chrome Stencil or Glitch. PAN and WIDTH place and spread the whole sound; each slot also has a PAN bar.\n"
"  Every knob, MORPH and all 8 pads can be recorded or drawn as automation in your DAW.\n\n"
"KEY DETECT, SLICES, EVOLVE, VARY\n"
"  DETECT finds the key of the loop/sample (or listens to 8 s of input) and sets KEY + SCALE. With a key set, Pitch,\n"
"  Harmonizer and Comb stay in key, and Hard Tune / Talkbox follow it.\n"
"  SLICE cuts the loop into 4/8/16 slices. REMIX shuffles them; click a slice to hear it, right-click to change it. MIDI keys from the slice note up play slices.\n"
"  EVOLVE makes every effect drift slowly over 4-32 bars. VARY gives bars 2-4 of every 4 their own twist; NEW rolls new twists.\n\n"
"VOCALS\n"
"  Vocal EQ, Compressor, De-Esser, Hard Tune and Talkbox are in every slot's menu. Set KEY and SCALE (top of the rack) to your song first.\n"
"  Hard Tune RETUNE 0% = instant robot tune; 40-60% = natural correction. Talkbox: sing or talk into it and a synth follows your pitch.\n"
"  Best on a separate vocal track. For a finished song, split it first: in FL Studio right-click the clip > Separate stems.\n\n"
"HINT BAR\n"
"  Point at any control and the bar under the title tells you what it does and its current value. POP-UPS turns on pop-up tips as well.\n\n"
"UNDO / REDO undo knob changes. Presets: use < > or click the name to open the browser.";

juce::var CyborgEditor::ui (const juce::Identifier& id, const juce::var& fallback) const { return proc.apvts.state.getProperty (id, fallback); }
void CyborgEditor::setUi (const juce::Identifier& id, const juce::var& v)
{
    proc.apvts.state.setProperty (id, v, nullptr);
    settings().setValue (id.toString(), v);
    settings().saveIfNeeded();
}

void CyborgEditor::setupKnob (Knob& k, const juce::String& id, const juce::String& label, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
    k.s.setPopupDisplayEnabled (false, false, nullptr);
    k.l.setText (label, juce::dontSendNotification);
    k.l.setJustificationType (juce::Justification::centred);
    k.l.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
    k.a = std::make_unique<SA> (proc.apvts, id, k.s);
    k.s.setTooltip ((tip.isNotEmpty() ? tip + "\n" : juce::String()) + "Right-click: MIDI Learn / Assign to Macro");
    k.s.addMouseListener (this, false);
    paramOf[&k.s] = id;
}

void CyborgEditor::toggleWithTip (juce::Button& b, std::unique_ptr<BA>& att, const juce::String& id, const juce::String& tip)
{
    b.setClickingTogglesState (true); addAndMakeVisible (b);
    att = std::make_unique<BA> (proc.apvts, id, b);
    b.setTooltip (tip);
}

CyborgEditor::CyborgEditor (CyborgProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    addAndMakeVisible (spectrum); addAndMakeVisible (vu);
    toggleWithTip (loopBtn, loopAtt, "loop", "Loop the last bars you played, or the loaded sample");
    toggleWithTip (flipBtn, flipAtt, "flip", "Play the loop backwards");
    barsBox.addItemList ({ "1 bar", "2 bars", "4 bars" }, 1); barsBox.setTooltip ("How many bars LOOP grabs");
    addAndMakeVisible (barsBox); barsAtt = std::make_unique<CA> (proc.apvts, "bars", barsBox);
    routingBox.addItemList ({ "Chain", "Parallel" }, 1); routingBox.setTooltip ("Chain: slots in order. Parallel: slots side by side");
    addAndMakeVisible (routingBox); routingAtt = std::make_unique<CA> (proc.apvts, "routing", routingBox);
    keyBox.addItemList (cyfx::keyNames(), 1); scaleBox.addItemList (cyfx::scaleNames(), 1);
    keyBox.setTooltip ("KEY of your song: Hard Tune and Talkbox snap to it");
    scaleBox.setTooltip ("SCALE of your song: Hard Tune and Talkbox snap to its notes. Chromatic = all 12 notes");
    addAndMakeVisible (keyBox); addAndMakeVisible (scaleBox);
    keyAtt = std::make_unique<CA> (proc.apvts, "tune_key", keyBox); scaleAtt = std::make_unique<CA> (proc.apvts, "tune_scale", scaleBox);
    syncBox.addItemList ({ "Original speed", "Fit to bars" }, 1); syncBox.setTooltip ("Fit to bars speeds the sample up or down to match your tempo");
    addAndMakeVisible (syncBox); syncAtt = std::make_unique<CA> (proc.apvts, "sync", syncBox);

    for (int i = 0; i < CyborgProcessor::numSlots; ++i)
    {
        auto& sl = slots[(size_t) i];
        sl.type.addItemList (cyfx::names(), 1); addAndMakeVisible (sl.type);
        sl.typeAtt = std::make_unique<CA> (proc.apvts, CyborgProcessor::slotId (i, "type"), sl.type);
        toggleWithTip (sl.on, sl.onAtt, CyborgProcessor::slotId (i, "on"), "Turn this slot on or off (bypass)");
        toggleWithTip (sl.solo, sl.soloAtt, CyborgProcessor::slotId (i, "solo"), "Solo: hear only soloed slots");
        toggleWithTip (sl.seq, sl.seqAtt, CyborgProcessor::slotId (i, "seq"), "Step sequencer: the strip below turns this effect on/off on each 16th note");
        setupKnob (sl.amt, CyborgProcessor::slotId (i, "amt"), "AMOUNT", "How much of the effect");
        setupKnob (sl.chr, CyborgProcessor::slotId (i, "chr"), "-");
        setupKnob (sl.mix, CyborgProcessor::slotId (i, "mix"), "DRY/WET", "Blend for this slot only");
        sl.pan.setSliderStyle (juce::Slider::LinearBar);
        sl.pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        sl.pan.setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (sl.pan);
        sl.panAtt = std::make_unique<SA> (proc.apvts, CyborgProcessor::slotId (i, "pan"), sl.pan);
        sl.pan.setTooltip ("Pan this slot left/right (double-click = centre). Works best in Parallel or with DRY/WET below 100%\nRight-click: MIDI Learn / Assign to Macro");
        sl.pan.addMouseListener (this, false);
        paramOf[&sl.pan] = CyborgProcessor::slotId (i, "pan");
        sl.left.setTooltip ("Move this effect earlier in the chain"); sl.right.setTooltip ("Move this effect later in the chain");
        addAndMakeVisible (sl.left); addAndMakeVisible (sl.right);
        sl.left.onClick  = [this, i] { proc.swapSlots (i, i - 1); for (auto& s : slots) s.strip->repaint(); };
        sl.right.onClick = [this, i] { proc.swapSlots (i, i + 1); for (auto& s : slots) s.strip->repaint(); };
        sl.strip = std::make_unique<StepStrip> (proc, th, i);
        sl.strip->setTooltip ("Click: step on/off. Drag up/down: level. Right-click: patterns");
        addAndMakeVisible (*sl.strip);
    }

    setupKnob (loopMix, "loopmix", "LOOP DRY/WET", "Blend between live input and the loop");
    setupKnob (loopVol, "loopvol", "LOOP VOL", "Loop volume");
    setupKnob (pitch, "pitch", "LOOP PITCH", "Repitch the loop up to 12 semitones");
    setupKnob (filterK, "filter", "FILTER", "Left = low-pass, right = high-pass");
    setupKnob (panK, "pan", "PAN", "Place the whole sound left or right (double-click = centre)");
    setupKnob (widthK, "width", "WIDTH", "0% = mono, 100% = as is, 200% = extra wide");
    setupKnob (morphK, "morph", "MORPH", "Blend between snapshot A and B. Automatable");
    panK.s.setDoubleClickReturnValue (true, 0.0); widthK.s.setDoubleClickReturnValue (true, 1.0);
    setupKnob (mix, "mix", "MIX", "Dry/wet for the whole rack");
    setupKnob (outK, "out", "OUTPUT", "Output level (a soft limiter keeps it under 0 dB)");
    for (int m = 0; m < CyborgProcessor::numMacros; ++m)
        setupKnob (macros[(size_t) m], "macro" + juce::String (m + 1), "MACRO " + juce::String (m + 1));
    xy.setTooltip ("XY pad: left/right plays Macro 1, up/down plays Macro 2");
    addAndMakeVisible (xy);

    for (int i = 0; i < CyborgProcessor::numPads; ++i)
    {
        pads[(size_t) i] = std::make_unique<PerfPad> (proc, th, i);
        pads[(size_t) i]->setTooltip ("Hold to play " + CyborgProcessor::padNames[i] + ". Also plays from the MIDI note shown on the pad (change it with MAP)");
        addAndMakeVisible (*pads[(size_t) i]);
    }
    recBtn.setClickingTogglesState (true); recBtn.setTooltip ("Record CYBORG's output (up to 60 s). Stop, then drag the tile into your DAW");
    addAndMakeVisible (recBtn);
    recBtn.onClick = [this]
    {
        if (recBtn.getToggleState()) proc.startRecording();
        else { dragTile.file = proc.stopRecordingAndExport(); dragTile.repaint(); }
    };
    dragTile.setTooltip ("Drag this into FL Studio's playlist or any DAW. Click to show the file");
    addAndMakeVisible (dragTile);

    // DAW + controller setup
    dawBox.addItemList (daw::names(), 1); dawBox.setSelectedId (daw::current() + 1, juce::dontSendNotification);
    dawBox.setTooltip ("Your DAW: sets note names to match its piano roll and shows its setup steps on the ? page");
    dawBox.onChange = [this] { daw::set (dawBox.getSelectedId() - 1); refreshHelp(); repaint(); for (auto& pd : pads) pd->repaint(); };
    addAndMakeVisible (dawBox);
    addAndMakeVisible (mapBtn); addChildComponent (mapDoneBtn);
    mapBtn.setTooltip ("QUICK MAP: set up any MIDI controller in 30 seconds. Turn 8 knobs, hit 8 pads, press 1 key");
    mapBtn.onClick = [this] { if (proc.quickMapStage.load() < 0) proc.startQuickMap(); else proc.skipQuickMapStep(); };
    mapDoneBtn.setTooltip ("Finish QUICK MAP (anything not set keeps its old mapping)");
    mapDoneBtn.onClick = [this] { proc.stopQuickMap(); };

    // key detection
    addAndMakeVisible (detectBtn);
    detectBtn.setTooltip ("Find the key: uses the loop or sample if one is playing, otherwise listens to 8 seconds of input");
    detectBtn.onClick = [this] { proc.startKeyDetect(); };

    // slices
    toggleWithTip (sliceBtn, sliceAtt, "slice_on", "Slice mode: cut the loop or sample into equal slices that play in the order shown below. MIDI notes C3 and up play slices");
    slicesBox.addItemList ({ "4 slices", "8 slices", "16 slices" }, 1); slicesBox.setTooltip ("How many slices");
    addAndMakeVisible (slicesBox); slicesAtt = std::make_unique<CA> (proc.apvts, "slices", slicesBox);
    addAndMakeVisible (remixBtn); remixBtn.setTooltip ("Remix: shuffle the slices into a new pattern (repeats and reversed slices included)");
    remixBtn.onClick = [this] { proc.remixSlices(); sliceStrip.repaint(); };
    addAndMakeVisible (sliceReset); sliceReset.setTooltip ("Put the slices back in their original order");
    sliceReset.onClick = [this] { proc.resetSlices(); sliceStrip.repaint(); };
    sliceStrip.setTooltip ("Slice order. Click a slice to hear it. Right-click to change or reverse it. Numbers with R play backwards");
    addAndMakeVisible (sliceStrip);

    // evolve + per-bar variation
    setupKnob (evolveK, "evolve", "EVOLVE", "Every effect slowly drifts to new settings so the loop never feels static");
    setupKnob (varyK, "vary", "VARY", "Per-bar variation: bars 2-4 of every 4 get their own twist (stutter, reverse, tape stop...)");
    evolveBarsBox.addItemList ({ "4 bars", "8 bars", "16 bars", "32 bars" }, 1); evolveBarsBox.setTooltip ("How long each EVOLVE change takes");
    addAndMakeVisible (evolveBarsBox); evolveBarsAtt = std::make_unique<CA> (proc.apvts, "evolve_bars", evolveBarsBox);
    addAndMakeVisible (newVarBtn); newVarBtn.setTooltip ("Roll a new set of per-bar twists");
    newVarBtn.onClick = [this] { proc.newVariation(); repaint(); };

    // samples
    addAndMakeVisible (loadBtn); addAndMakeVisible (ejectBtn);
    loadBtn.setTooltip ("Load a WAV, AIFF, FLAC or OGG sample to loop (or drag one onto CYBORG)");
    ejectBtn.setTooltip ("Remove the sample and go back to looping live input");
    loadBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) loadSampleFile (fc.getResult()); });
    };
    ejectBtn.onClick = [this] { proc.ejectSample(); repaint(); };

    // randomize + A/B morph
    addAndMakeVisible (randomBtn); randomBtn.setTooltip ("Build a random rack");
    randomBtn.onClick = [this] { proc.randomizeRack(); for (auto& s : slots) s.strip->repaint(); };
    addAndMakeVisible (storeA); addAndMakeVisible (storeB);
    storeA.setTooltip ("Save the current sound as A"); storeB.setTooltip ("Save the current sound as B");
    storeA.onClick = [this] { proc.storeSnapshot (0); repaint(); };
    storeB.onClick = [this] { proc.storeSnapshot (1); repaint(); };


    for (int k = 0; k < 3; ++k)
    {
        const juce::String key ("lfo" + juce::String (k + 1));
        lfoRate[(size_t) k].addItemList (CyborgProcessor::lfoRates, 1);
        lfoTarget[(size_t) k].addItemList (CyborgProcessor::lfoTargets, 1);
        lfoShape[(size_t) k].addItemList (CyborgProcessor::lfoShapes, 1);
        lfoRate[(size_t) k].setTooltip ("LFO speed, synced to tempo");
        lfoShape[(size_t) k].setTooltip ("Wave shape. Follower moves with your input level");
        lfoTarget[(size_t) k].setTooltip ("What the LFO moves");
        for (auto* c : { &lfoRate[(size_t) k], &lfoTarget[(size_t) k], &lfoShape[(size_t) k] }) addAndMakeVisible (c);
        lfoRateAtt[(size_t) k] = std::make_unique<CA> (proc.apvts, key + "_rate", lfoRate[(size_t) k]);
        lfoTargetAtt[(size_t) k] = std::make_unique<CA> (proc.apvts, key + "_target", lfoTarget[(size_t) k]);
        lfoShapeAtt[(size_t) k] = std::make_unique<CA> (proc.apvts, key + "_shape", lfoShape[(size_t) k]);
        setupKnob (lfoDepth[(size_t) k], key + "_depth", "DEPTH", "How far the LFO moves its target");
    }

    // header: presets, undo, help
    for (auto* b : { &prevBtn, &nextBtn, &presetBtn, &saveBtn, &undoBtn, &redoBtn, &helpBtn }) addAndMakeVisible (b);
    prevBtn.setTooltip ("Previous preset"); nextBtn.setTooltip ("Next preset"); presetBtn.setTooltip ("Open the preset browser");
    saveBtn.setTooltip ("Save your own preset"); undoBtn.setTooltip ("Undo"); redoBtn.setTooltip ("Redo"); helpBtn.setTooltip ("Quick guide");
    refreshPresetList();
    prevBtn.onClick = [this] { loadPresetEntry ((currentEntry - 1 + entries.size()) % entries.size()); };
    nextBtn.onClick = [this] { loadPresetEntry ((currentEntry + 1) % entries.size()); };
    presetBtn.onClick = [this] { showBrowser (! browser.isVisible()); };
    undoBtn.onClick = [this] { proc.undoManager.undo(); };
    redoBtn.onClick = [this] { proc.undoManager.redo(); };
    helpBtn.onClick = [this] { showHelp (! help.isVisible()); };
    saveBtn.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", "My CYBORG preset");
        w->addButton ("Save", 1); w->addButton ("Cancel", 0);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1) { const auto n = w->getTextEditorContents ("name"); proc.saveUserPreset (n); refreshPresetList(); presetBtn.setButtonText (n); }
        }), true);
    };

    browser.onLoad = [this] (const PresetBrowser::Entry& e)
    {
        for (int i = 0; i < entries.size(); ++i) if (entries[i].name == e.name && entries[i].file == e.file) { loadPresetEntry (i); break; }
        showBrowser (false);
    };
    browser.onClose = [this] { showBrowser (false); };
    addChildComponent (browser);

    help.setMultiLine (true); help.setReadOnly (true); help.setScrollbarsShown (true); help.setCaretVisible (false);
    refreshHelp();
    addChildComponent (help);
    helpClose.onClick = [this] { showHelp (false); };
    addChildComponent (helpClose);

    // hint bar: pop-up tooltips are optional (off by default)
    tipsBtn.setClickingTogglesState (true);
    tipsBtn.setTooltip ("Also show pop-up tooltips when you rest the mouse on a control");
    addAndMakeVisible (tipsBtn);
    tipsBtn.onClick = [this] { setPopups (tipsBtn.getToggleState()); };
    setPopups (settings().getBoolValue ("popupTips", false));

    // themes + skins
    themeBox.addItemList (Theme::names(), 1);
    themeBox.setTooltip ("Colour skin. The last five are styled after FL Studio, Ableton Live, Logic Pro, Pro Tools and Cubase");
    addAndMakeVisible (themeBox);
    themeBox.onChange = [this] { setThemeIndex (themeBox.getSelectedId() - 1); };
    addAndMakeVisible (skinBtn); skinBtn.setTooltip ("Use your own picture as the background");
    skinBtn.onClick = [this] { showSkinMenu(); };

    if (! proc.apvts.state.hasProperty ("theme"))
    {
        proc.apvts.state.setProperty ("theme", settings().getIntValue ("theme", 12), nullptr);
        proc.apvts.state.setProperty ("skinPath", settings().getValue ("skinPath", {}), nullptr);
        proc.apvts.state.setProperty ("skinDim", settings().getDoubleValue ("skinDim", 0.5), nullptr);
        proc.apvts.state.setProperty ("logo", settings().getIntValue ("logo", 1), nullptr);
    }
    loadSkinFromState();

    setResizable (true, true);
    setResizeLimits (baseW * 3 / 5, baseH * 3 / 5, baseW * 2, baseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    setSize (baseW, baseH);
    startTimerHz (40);
}

void CyborgEditor::setLogoStyle (int style) { setUi ("logo", juce::jlimit (0, logoStyles().size() - 1, style)); repaint(); }

// Three original logo treatments of the word CYBORG. They use the skin colours, so they match every theme.
void CyborgEditor::drawLogo (juce::Graphics& g, float pulse)
{
    const int style = (int) ui ("logo", 1);
    juce::GlyphArrangement ga;
    ga.addLineOfText (juce::FontOptions (40.0f, juce::Font::bold), "CYBORG", 0.0f, 0.0f);
    const auto stretch = juce::AffineTransform::scale (1.12f, 1.0f);
    juce::Path word, noO;
    for (int i = 0; i < ga.getNumGlyphs(); ++i)
    {
        juce::Path gp; ga.getGlyph (i).createPath (gp);
        word.addPath (gp); if (i != 3) noO.addPath (gp);
    }
    const auto wb = word.getBounds();
    const auto place = stretch.followedBy (juce::AffineTransform::translation (20.0f - wb.getX() * 1.12f, 46.0f - wb.getBottom()));
    word.applyTransform (place); noO.applyTransform (place);
    auto oBox = ga.getGlyph (3).getBounds().transformedBy (place);
    const auto b = word.getBounds();

    // energy: how "hot" the logo looks (looping or a pad held)
    float energy = proc.looping ? 0.2f : 0.0f;
    for (auto& v : proc.padLevelView) energy = juce::jmax (energy, v.load());

    if (style == 0)   // ---------- CIRCUIT: traces run out of the letters; the O is the cyborg eye ----------
    {
        g.setColour (th.secondary.withAlpha (0.22f * pulse)); g.strokePath (noO, juce::PathStrokeType (5.0f));
        g.setGradientFill (juce::ColourGradient (th.secondary.brighter (0.3f), 0, b.getY(), th.secondary.darker (0.5f), 0, b.getBottom(), false));
        g.fillPath (noO);
        {   // etched circuit lines inside the letters
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (noO);
            g.setColour (th.bg.withAlpha (0.55f));
            for (float y = b.getY() + 7; y < b.getBottom(); y += 9) g.fillRect (b.getX(), y, b.getWidth(), 1.3f);
        }
        g.setColour (th.text.withAlpha (0.35f)); g.strokePath (noO, juce::PathStrokeType (0.9f));

        // the eye
        const auto c = oBox.getCentre(); const float r = juce::jmin (oBox.getWidth(), oBox.getHeight()) * 0.46f;
        g.setColour (th.primary.withAlpha (0.25f + 0.25f * pulse + 0.3f * energy)); g.fillEllipse (c.x - r - 5, c.y - r - 5, (r + 5) * 2, (r + 5) * 2);
        g.setColour (th.primary); g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 3.2f);
        g.setColour (th.bg); g.fillEllipse (c.x - r * 0.62f, c.y - r * 0.62f, r * 1.24f, r * 1.24f);
        g.setColour (th.primary); g.fillEllipse (c.x - r * 0.36f, c.y - r * 0.36f, r * 0.72f, r * 0.72f);
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillEllipse (c.x - r * 0.2f, c.y - r * 0.3f, r * 0.2f, r * 0.2f);

        // circuit traces with solder dots
        auto trace = [&] (std::initializer_list<juce::Point<float>> pts, juce::Colour col)
        {
            juce::Path p; bool first = true;
            for (auto pt : pts) { if (first) p.startNewSubPath (pt); else p.lineTo (pt); first = false; }
            g.setColour (col.withAlpha (0.75f)); g.strokePath (p, juce::PathStrokeType (1.4f));
            const auto end = *(pts.end() - 1);
            g.fillEllipse (end.x - 2.5f, end.y - 2.5f, 5, 5);
        };
        const float right = b.getRight(), mid = b.getCentreY();
        trace ({ { right + 2, mid }, { right + 18, mid }, { right + 28, mid - 10 }, { right + 44, mid - 10 } }, th.primary);
        trace ({ { right - 6, b.getBottom() + 1 }, { right + 6, b.getBottom() + 1 }, { right + 14, b.getBottom() - 7 } }, th.secondary);
        trace ({ { b.getX() + 30, b.getY() - 1 }, { b.getX() + 30, b.getY() - 6 }, { b.getX() + 70, b.getY() - 6 } }, th.secondary);
    }
    else if (style == 1)   // ---------- CHROME STENCIL: slanted metal letters with a cut line ----------
    {
        auto italic = juce::AffineTransform::shear (-0.22f, 0.0f).translated (b.getBottom() * 0.22f, 0.0f);
        juce::Path w = word; w.applyTransform (italic);
        const auto wb2 = w.getBounds();
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillPath (w, juce::AffineTransform::translation (3, 3));
        juce::ColourGradient cg (th.text.brighter (0.4f), 0, wb2.getY(), th.secondary.withMultipliedBrightness (0.8f), 0, wb2.getBottom(), false);
        cg.addColour (0.48, th.text.withMultipliedBrightness (0.75f));
        cg.addColour (0.52, th.bg.brighter (0.15f));          // the chrome "horizon"
        cg.addColour (0.70, th.secondary.withMultipliedBrightness (0.55f));
        g.setGradientFill (cg); g.fillPath (w);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (w);
            g.setColour (th.bg.withAlpha (0.35f));
            for (float y = wb2.getY() + wb2.getHeight() * 0.56f; y < wb2.getBottom(); y += 3.0f) g.fillRect (wb2.getX(), y, wb2.getWidth(), 1.0f);
            g.setColour (th.bg); g.fillRect (wb2.getX(), wb2.getY() + wb2.getHeight() * 0.36f, wb2.getWidth(), 2.2f);   // stencil cut
            g.setColour (juce::Colours::white.withAlpha (0.25f + 0.25f * pulse));                                     // moving shine
            const float sx = wb2.getX() + std::fmod (glow / juce::MathConstants<float>::twoPi, 1.0f) * (wb2.getWidth() + 80) - 40;
            juce::Path shine; shine.addQuadrilateral (sx, wb2.getY(), sx + 14, wb2.getY(), sx - 6, wb2.getBottom(), sx - 20, wb2.getBottom());
            g.fillPath (shine);
        }
        g.setColour (th.bg.darker (0.5f)); g.strokePath (w, juce::PathStrokeType (1.6f));
        g.setColour (th.text.withAlpha (0.5f)); g.strokePath (w, juce::PathStrokeType (0.6f));
        g.setColour (th.primary); g.fillRect (wb2.getRight() + 8, wb2.getBottom() - 6, 26.0f, 4.0f);      // underline tick
        g.fillRect (wb2.getRight() + 8, wb2.getBottom() - 14, 14.0f, 4.0f);
    }
    else   // ---------- GLITCH: colour layers split apart, more when you play ----------
    {
        juce::Random rnd ((juce::int64) (glow * 7.0f));   // changes a few times a second
        const float dx = 1.0f + 5.0f * energy + 0.6f * pulse;
        g.setColour (th.primary.withAlpha (0.7f)); g.fillPath (word, juce::AffineTransform::translation (-dx, 0.5f));
        g.setColour (th.secondary.withAlpha (0.7f)); g.fillPath (word, juce::AffineTransform::translation (dx, -0.5f));
        g.setColour (th.text); g.fillPath (word);
        const int bands = 2 + (int) (energy * 4);
        for (int k = 0; k < bands; ++k)
        {
            const float y = b.getY() + rnd.nextFloat() * b.getHeight(), h = 2.0f + rnd.nextFloat() * 5.0f;
            const float shift = (rnd.nextFloat() - 0.5f) * (6.0f + 22.0f * energy);
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (juce::Rectangle<float> (b.getX() - 30, y, b.getWidth() + 60, h).toNearestInt());
            g.setColour ((k % 2 ? th.secondary : th.primary).withAlpha (0.85f)); g.fillPath (word, juce::AffineTransform::translation (shift, 0));
        }
        g.setColour (th.text.withAlpha (0.08f));
        for (float y = b.getY(); y < b.getBottom(); y += 2.0f) g.fillRect (b.getX() - 8, y, b.getWidth() + 16, 0.8f);   // scanlines
        g.setColour (th.primary); g.fillRect (b.getRight() + 10, b.getY() + 4, 4.0f, b.getHeight() - 8);                  // cursor block
    }
}

void CyborgEditor::setPopups (bool on)
{
    tipsBtn.setToggleState (on, juce::dontSendNotification);
    settings().setValue ("popupTips", on); settings().saveIfNeeded();
    if (on && tips == nullptr) tips = std::make_unique<juce::TooltipWindow> (this, 600);
    if (! on) tips.reset();
}

juce::Component* CyborgEditor::componentForParam (const juce::String& id) const
{
    for (auto& [c, pid] : paramOf) if (pid == id) return c;
    return nullptr;
}

juce::String CyborgEditor::hintFor (juce::Component* c) const
{
    // walk up from whatever is under the mouse (e.g. a knob's text box) to the control that owns a description
    for (auto* x = c; x != nullptr && x != this; x = x->getParentComponent())
    {
        auto* tc = dynamic_cast<juce::TooltipClient*> (x);
        const auto tip = tc != nullptr ? tc->getTooltip() : juce::String();
        if (tip.isEmpty()) continue;

        juce::StringArray lines; lines.addLines (tip);
        const bool canLearn = lines.size() > 1 && lines[lines.size() - 1].startsWith ("Right-click");
        if (canLearn) lines.remove (lines.size() - 1);
        juce::String canLearnText = canLearn ? "Right-click: MIDI Learn / Macro" : "";
        juce::String desc = lines.joinIntoString ("  ");

        juce::String head, value;
        if (auto it = paramOf.find (x); it != paramOf.end())
            if (auto* prm = proc.apvts.getParameter (it->second))
            {
                const auto& id = it->second;
                head = prm->getName (40);
                if (id.endsWith ("_chr"))   // name the second knob after what it does for the loaded effect
                {
                    const int slot = id.fromFirstOccurrenceOf ("slot", false, false).getIntValue() - 1;
                    const int t = (int) proc.apvts.getRawParameterValue (CyborgProcessor::slotId (slot, "type"))->load();
                    head = "Slot " + juce::String (slot + 1) + " " + cyfx::characterLabels()[t];
                }
                if (id == "vary")
                {
                    juce::StringArray bars;
                    for (int b = 0; b < 4; ++b) bars.add (juce::String (b + 1) + ": " + proc.variationLabel (b));
                    desc = "Twists per bar  " + bars.joinIntoString ("  /  ") + "  (more VARY = more bars twisted)";
                }
                if (id.startsWith ("macro"))
                {
                    const auto targets = proc.macroTargets (id.getTrailingIntValue() - 1);
                    desc = targets.isEmpty() ? "Nothing assigned yet: right-click any knob > Assign to Macro"
                                             : "Moves " + juce::String (targets.size()) + ": " + targets.joinIntoString (", ");
                    canLearnText = "Right-click: MIDI Learn";
                }
            }
        if (auto* s = dynamic_cast<juce::Slider*> (x)) value = s->getTextFromValue (s->getValue());
        else if (auto* cb = dynamic_cast<juce::ComboBox*> (x)) value = cb->getText();
        else if (auto* b = dynamic_cast<juce::Button*> (x); b != nullptr && b->getClickingTogglesState()) value = b->getToggleState() ? "ON" : "OFF";

        juce::String out;
        if (head.isNotEmpty()) out << head;
        if (value.isNotEmpty()) out << (out.isNotEmpty() ? ": " : "") << value;
        if (desc.isNotEmpty()) out << (out.isNotEmpty() ? "   |   " : "") << desc;
        if (canLearnText.isNotEmpty()) out << "   |   " << canLearnText;
        return out;
    }
    return {};
}

void CyborgEditor::refreshHelp()
{
    help.setText (daw::guide (daw::current()) + juce::String (helpText));
    help.applyFontToAllText (juce::FontOptions (13.5f * (float) getWidth() / (float) baseW), true);
}

CyborgEditor::~CyborgEditor() { for (auto& pd : proc.padHeld) pd = false; setLookAndFeel (nullptr); }

void CyborgEditor::showBrowser (bool show)
{
    if (show) { refreshPresetList(); showHelp (false); }
    browser.setVisible (show); if (show) browser.toFront (true);
}
void CyborgEditor::showHelp (bool show)
{
    if (show) browser.setVisible (false);
    help.setVisible (show); helpClose.setVisible (show);
    if (show) { help.toFront (false); helpClose.toFront (false); }
}

void CyborgEditor::loadSkinFromState()
{
    const juce::File f (ui ("skinPath", "").toString());
    skinImage = f.existsAsFile() ? juce::ImageFileFormat::loadFrom (f) : juce::Image();
    int idx = (int) ui ("theme", 12);
    if (! juce::isPositiveAndBelow (idx, Theme::names().size()) || (idx == 6 && ! skinImage.isValid())) idx = 12;
    look.applyTheme (idx == 6 ? Theme::fromImage (skinImage) : Theme::get (idx));
    themeBox.setSelectedId (idx + 1, juce::dontSendNotification);
    applyTheme();
}

void CyborgEditor::setThemeIndex (int index)
{
    if (index == 6 && ! skinImage.isValid()) { showSkinMenu(); themeBox.setSelectedId ((int) ui ("theme", 12) + 1, juce::dontSendNotification); return; }
    setUi ("theme", index);
    loadSkinFromState();
}

bool CyborgEditor::importSkinImage (const juce::File& src)
{
    auto img = juce::ImageFileFormat::loadFrom (src);
    if (! img.isValid()) return false;
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("CYBORG Skins");
    folder.createDirectory();
    auto dest = folder.getChildFile (src.getFileName());
    if (src != dest) src.copyFileTo (dest);
    setUi ("skinPath", dest.getFullPathName());
    setUi ("theme", 6);
    loadSkinFromState();
    return true;
}

void CyborgEditor::showSkinMenu()
{
    juce::PopupMenu m, dim;
    const double d = (double) ui ("skinDim", 0.5);
    const bool hasImg = skinImage.isValid();
    m.addSectionHeader ("SKIN");
    m.addItem (1, "Import background image...");
    m.addItem (2, "Use colours from image", hasImg, (int) ui ("theme", 12) == 6);
    for (int i = 0; i < 4; ++i) dim.addItem (10 + i, juce::String (i * 25) + "% darker", hasImg, std::abs (d - i * 0.25) < 0.01);
    m.addSubMenu ("Image darkness", dim, hasImg);
    m.addItem (3, "Remove image", hasImg);
    juce::PopupMenu logo; const int cur = (int) ui ("logo", 1);
    for (int i = 0; i < logoStyles().size(); ++i) logo.addItem (20 + i, logoStyles()[i], true, cur == i);
    m.addSeparator(); m.addSubMenu ("Logo style", logo);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (skinBtn), [this] (int r)
    {
        if (r == 1)
        {
            chooser = std::make_unique<juce::FileChooser> ("Choose a skin image", juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg;*.gif");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) importSkinImage (fc.getResult()); });
        }
        else if (r == 2) setThemeIndex (6);
        else if (r == 3) { setUi ("skinPath", ""); if ((int) ui ("theme", 12) == 6) setUi ("theme", 12); loadSkinFromState(); }
        else if (r >= 10 && r <= 13) { setUi ("skinDim", (r - 10) * 0.25); repaint(); }
        else if (r >= 20 && r < 20 + logoStyles().size()) setLogoStyle (r - 20);
    });
}

void CyborgEditor::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    auto it = paramOf.find (e.eventComponent);
    if (it != paramOf.end()) showParamMenu (it->second, e.eventComponent);
}

void CyborgEditor::showParamMenu (const juce::String& id, juce::Component* target)
{
    juce::PopupMenu m, mac;
    auto* prm = proc.apvts.getParameter (id);
    m.addSectionHeader (prm->getName (40));
    const int cc = proc.ccFor (id);
    m.addItem (1, cc >= 0 ? "MIDI Learn (now CC " + juce::String (cc) + ")" : "MIDI Learn");
    m.addItem (2, "Clear MIDI", cc >= 0);
    const bool isMacro = id.startsWith ("macro");
    if (! isMacro)
    {
        for (int k = 0; k < CyborgProcessor::numMacros; ++k)
        {
            juce::PopupMenu d;
            const float depths[] { 0.25f, 0.5f, 1.0f, -0.5f };
            for (int j = 0; j < 4; ++j) d.addItem (100 + k * 10 + j, (depths[j] > 0 ? "+" : "") + juce::String (juce::roundToInt (depths[j] * 100)) + "% range");
            mac.addSubMenu ("Macro " + juce::String (k + 1), d);
        }
        m.addSubMenu ("Assign to Macro", mac);
        m.addItem (3, "Remove from macros", proc.macroFor (id) >= 0);
    }
    else
    {
        const auto t = proc.macroTargets (id.getTrailingIntValue() - 1);
        m.addSeparator();
        if (t.isEmpty()) m.addItem (-1, "Nothing assigned yet: right-click a knob > Assign to Macro", false);
        for (auto& name : t) m.addItem (-1, "moves " + name, false);
    }
    m.addSeparator(); m.addItem (4, "Reset to default");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [this, id] (int r)
    {
        if (r == 1) proc.startMidiLearn (id);
        else if (r == 2) proc.clearMidi (id);
        else if (r == 3) proc.clearMacroLinks (id);
        else if (r == 4) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->getDefaultValue()); }
        else if (r >= 100) { const float depths[] { 0.25f, 0.5f, 1.0f, -0.5f }; proc.assignMacro ((r - 100) / 10, id, depths[(r - 100) % 10]); }
        repaint();
    });
}

void CyborgEditor::applyTheme()
{
    loopBtn.setColour (juce::TextButton::buttonOnColourId, th.primary);
    flipBtn.setColour (juce::TextButton::buttonOnColourId, th.tertiary);
    for (auto* b : { &tipsBtn, &saveBtn, &skinBtn, &prevBtn, &nextBtn, &presetBtn, &undoBtn, &redoBtn, &helpBtn, &helpClose })
        b->setColour (juce::TextButton::buttonOnColourId, th.secondary);
    for (int i = 0; i < CyborgProcessor::numSlots; ++i)
    {
        auto& sl = slots[(size_t) i]; const auto c = th.fx[(size_t) (i % 6)];
        for (auto* b : { &sl.on, &sl.solo, &sl.seq, &sl.left, &sl.right }) b->setColour (juce::TextButton::buttonOnColourId, c);
        sl.solo.setColour (juce::TextButton::buttonOnColourId, th.tertiary);
        sl.amt.s.setColour (juce::Slider::rotarySliderFillColourId, c);
        sl.chr.s.setColour (juce::Slider::rotarySliderFillColourId, c.interpolatedWith (th.text, 0.35f));
        sl.mix.s.setColour (juce::Slider::rotarySliderFillColourId, c.interpolatedWith (th.dim, 0.4f));
        sl.pan.setColour (juce::Slider::trackColourId, c.withAlpha (0.55f));
        sl.pan.setColour (juce::Slider::backgroundColourId, th.bg.withAlpha (0.7f));
        sl.strip->accent = c;
    }
    for (int i = 0; i < CyborgProcessor::numPads; ++i) pads[(size_t) i]->accent = th.fx[(size_t) (i % 6)];
    for (auto* b : { &loadBtn, &ejectBtn, &sliceBtn, &remixBtn, &sliceReset }) b->setColour (juce::TextButton::buttonOnColourId, th.primary);
    for (auto* b : { &detectBtn, &newVarBtn, &mapBtn, &mapDoneBtn }) b->setColour (juce::TextButton::buttonOnColourId, th.secondary);
    evolveK.s.setColour (juce::Slider::rotarySliderFillColourId, th.quaternary);
    varyK.s.setColour (juce::Slider::rotarySliderFillColourId, th.tertiary);
    recBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff3b3b));
    for (auto* b : { &randomBtn, &storeA, &storeB }) b->setColour (juce::TextButton::buttonOnColourId, th.tertiary);
    morphK.s.setColour (juce::Slider::rotarySliderFillColourId, th.tertiary);
    panK.s.setColour (juce::Slider::rotarySliderFillColourId, th.secondary);
    widthK.s.setColour (juce::Slider::rotarySliderFillColourId, th.secondary);
    loopMix.s.setColour (juce::Slider::rotarySliderFillColourId, th.primary);
    loopVol.s.setColour (juce::Slider::rotarySliderFillColourId, th.primary);
    pitch.s.setColour (juce::Slider::rotarySliderFillColourId, th.tertiary);
    filterK.s.setColour (juce::Slider::rotarySliderFillColourId, th.secondary);
    mix.s.setColour (juce::Slider::rotarySliderFillColourId, th.secondary);
    outK.s.setColour (juce::Slider::rotarySliderFillColourId, th.text);
    for (auto& k : macros) k.s.setColour (juce::Slider::rotarySliderFillColourId, th.quaternary);
    for (auto& k : lfoDepth) k.s.setColour (juce::Slider::rotarySliderFillColourId, th.quaternary);
    help.setColour (juce::TextEditor::backgroundColourId, th.panel);
    help.setColour (juce::TextEditor::outlineColourId, th.secondary);
    for (auto* c : getChildren()) { c->sendLookAndFeelChange(); c->repaint(); }
    repaint();
}

void CyborgEditor::refreshPresetList()
{
    entries.clear();
    for (auto& f : CyborgProcessor::factoryPresets()) entries.add ({ f.name, f.tag, entries.size(), {} });
    auto files = proc.userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.cyborg");
    files.sort();
    for (auto& f : files) entries.add ({ f.getFileNameWithoutExtension(), "User", -1, f });
    browser.setEntries (entries);
}

void CyborgEditor::loadPresetEntry (int index)
{
    if (! juce::isPositiveAndBelow (index, entries.size())) return;
    const auto& e = entries.getReference (index);
    if (e.factoryIndex >= 0) proc.loadFactoryPreset (e.factoryIndex); else proc.loadUserPreset (e.file);
    currentEntry = index;
    presetBtn.setButtonText (e.name);
    loadSkinFromState();
    for (auto& s : slots) s.strip->repaint();
}

bool CyborgEditor::loadSampleFile (const juce::File& f) { const bool ok = proc.loadSample (f); repaint(); return ok; }

bool CyborgEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg")) return true;
    return false;
}

void CyborgEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragHover = false;
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg")) { loadSampleFile (juce::File (f)); break; }
    repaint();
}

void CyborgEditor::timerCallback()
{
    glow = std::fmod (glow + 0.025f, juce::MathConstants<float>::twoPi);
    spectrum.update();
    vu.update();
    if (proc.looping) loopBtn.repaint();

    for (int i = 0; i < CyborgProcessor::numSlots; ++i)
    {
        auto& sl = slots[(size_t) i];
        const int t = (int) proc.apvts.getRawParameterValue (CyborgProcessor::slotId (i, "type"))->load();
        if (t != sl.shownType)
        {
            sl.shownType = t;
            sl.chr.l.setText (cyfx::characterLabels()[t], juce::dontSendNotification);
            sl.type.setTooltip (cyfx::descriptions()[t]);
            sl.chr.s.setTooltip (cyfx::descriptions()[t] + "\nRight-click: MIDI Learn / Assign to Macro");
            for (auto* c : std::initializer_list<juce::Component*> { &sl.on, &sl.solo, &sl.seq, &sl.amt.s, &sl.chr.s, &sl.mix.s, &sl.amt.l, &sl.chr.l, &sl.mix.l, sl.strip.get() })
                c->setAlpha (t == 0 ? 0.3f : 1.0f);
            repaint();
        }
        if (sl.seq.getToggleState()) sl.strip->repaint();
    }
    for (auto& pd : pads) pd->repaint();
    if (proc.looping.load()) sliceStrip.repaint();
    {
        const bool mapping = proc.quickMapStage.load() >= 0;
        mapBtn.setButtonText (mapping ? "SKIP" : "MAP");
        mapDoneBtn.setVisible (mapping);
        if (mapping) for (auto& pd : pads) pd->repaint();
    }
    {
        const int ds = proc.detectStatus.load();
        detectBtn.setButtonText (ds == 1 ? "LISTEN " + juce::String (juce::roundToInt ((1.0f - proc.detectProgress.load()) * 8.0f)) + "s" : juce::String ("DETECT"));
        if (ds != lastDetect) { lastDetect = ds; detectShownAt = juce::Time::getMillisecondCounter(); }
    }

    // hint bar follows the mouse, like FL Studio's
    {
        juce::Component* under = hintOverride;
        if (under == nullptr)
        {
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            under = src.getComponentUnderMouse();
            if (under != nullptr && ! isParentOf (under)) under = nullptr;
        }
        const auto h = under != nullptr ? hintFor (under) : juce::String();
        if (h != hintText) hintText = h;
    }
    xy.repaint();
    recBtn.setButtonText (proc.recording ? juce::String (proc.recordedSeconds(), 1) + "s" : juce::String ("REC"));

    // group knob moves into one undo step about every half second
    if (++tickCount % 20 == 0 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) proc.undoManager.beginNewTransaction();
    undoBtn.setEnabled (proc.undoManager.canUndo()); redoBtn.setEnabled (proc.undoManager.canRedo());

    const float sc = (float) getWidth() / (float) baseW;
    auto Rv = [sc] (int x, int y, int w, int h) { return juce::Rectangle<int> (juce::roundToInt (x * sc), juce::roundToInt (y * sc), juce::roundToInt (w * sc), juce::roundToInt (h * sc)); };
    repaint (Rv (0, 0, baseW, 76));           // title glow, CPU, MIDI learn
    repaint (Rv (20, 286, 260, 24));          // loop status
    repaint (Rv (292, 752, 968, 130));        // LFO meters
}

void CyborgEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / (float) baseW;
    g.addTransform (juce::AffineTransform::scale (sc));
    const int W = baseW, H = baseH;

    g.fillAll (th.bg);
    if (skinImage.isValid())
    {
        g.drawImageWithin (skinImage, 0, 0, W, H, juce::RectanglePlacement::fillDestination);
        g.setColour (juce::Colours::black.withAlpha ((float) (double) ui ("skinDim", 0.5)));
        g.fillRect (0, 0, W, H);
    }
    else if (th.metal)
    {   // one big brushed-gunmetal faceplate with a darker lower deck
        metal::plate (g, juce::Rectangle<float> (0, 0, (float) W, (float) H), 0, juce::Colour (0xff2b2e33));
        g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRect (0, 744, W, H - 744);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRect (0, 743, W, 1);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (0, 744, W, 1);
    }
    else
    {
        g.setColour (th.line.withAlpha (0.45f));
        juce::Random rnd (42);
        for (int i = 0; i < 56; ++i)
        {
            float x = rnd.nextFloat() * W, y = rnd.nextFloat() * H, len = 30 + rnd.nextFloat() * 90;
            juce::Path p; p.startNewSubPath (x, y); p.lineTo (x + len, y); p.lineTo (x + len + 14, y + 14);
            g.strokePath (p, juce::PathStrokeType (1.0f)); g.fillEllipse (x + len + 11, y + 11, 6, 6);
        }
    }

    const float pulse = 0.6f + 0.4f * std::sin (glow);
    drawLogo (g, pulse);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (th.dim.brighter (0.2f)); g.drawText ("MULTI-FX LOOPER  //  30 EFFECTS  //  v4.0", 22, 50, 320, 16, juce::Justification::left);


    // CPU meter
    const float cpu = proc.cpuLoad.load();
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold)); g.setColour (th.dim.brighter (0.2f));
    g.drawText ("CPU", 1144, 22, 40, 12, juce::Justification::left);
    g.setColour (th.line); g.fillRoundedRectangle (1144, 38, 116, 8, 4);
    g.setColour (cpu > 0.7f ? juce::Colour (0xffff4040) : th.secondary);
    g.fillRoundedRectangle (1144, 38, 116 * juce::jlimit (0.02f, 1.0f, cpu), 8, 4);
    g.setColour (th.text); g.drawText (juce::String (juce::roundToInt (cpu * 100)) + "%", 1210, 22, 50, 12, juce::Justification::right);

    // ---- hint bar ----
    {
        const juce::Rectangle<float> bar (360, 54, 670, 19);
        g.setColour (th.bg.withAlpha (0.8f)); g.fillRoundedRectangle (bar, 4);
        g.setColour (th.line.brighter (0.15f)); g.drawRoundedRectangle (bar, 4, 1.0f);
        g.setColour (th.secondary); g.fillEllipse (bar.getX() + 7, bar.getCentreY() - 3, 6, 6);
        auto txt = bar.reduced (20, 0);
        if (proc.learnTarget.load() >= 0)
        {
            g.setColour (th.tertiary.withAlpha (0.5f + 0.5f * pulse)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText ("MIDI LEARN: move a knob on your controller now", txt, juce::Justification::centredLeft);
        }
        else if (const int qs = proc.quickMapStage.load(); qs >= 0)
        {
            static const char* knobNames[] { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4", "MORPH", "FILTER", "MIX", "EVOLVE" };
            juce::String msg = "QUICK MAP " + juce::String (qs + 1) + "/17:  ";
            if (qs < 8) msg << "turn the controller KNOB you want for " << knobNames[qs];
            else if (qs < 16) msg << "hit the PAD you want for " << CyborgProcessor::padNames[qs - 8];
            else msg << "press the KEY where slices should start (slice 1; slices go up from there)";
            msg << "     (SKIP keeps the current one, DONE to finish)";
            g.setColour (th.tertiary.withAlpha (0.6f + 0.4f * pulse)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (msg, txt, juce::Justification::centredLeft);
        }
        else if (lastDetect != 0 && proc.detectMessage.isNotEmpty() && juce::Time::getMillisecondCounter() - detectShownAt < 7000)
        {
            g.setColour (th.secondary); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (proc.detectMessage, txt, juce::Justification::centredLeft);
        }
        else if (hintText.isNotEmpty())
        {
            g.setColour (th.text); g.setFont (juce::FontOptions (12.0f));
            g.drawFittedText (hintText, txt.toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
        }
        else
        {
            const auto daw = Theme::dawStyles()[(int) ui ("theme", 12)];
            g.setColour (th.dim); g.setFont (juce::FontOptions (11.5f));
            g.drawText ("Hover over any control to see what it does" + (daw.isNotEmpty() ? "      |      Skin: " + daw : juce::String()), txt, juce::Justification::centredLeft);
        }
    }

    const float panelAlpha = skinImage.isValid() ? 0.72f : 1.0f;
    auto panel = [&] (juce::Rectangle<int> r, juce::String title, juce::Colour c)
    {
        if (th.metal && ! skinImage.isValid())
        {
            if (title.startsWith ("SPECTRUM")) metal::screen (g, r.toFloat(), th.primary);
            else metal::module (g, r.toFloat(), {}, th.primary, title.startsWith ("FX RACK"));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold)); g.setColour (title.startsWith ("SPECTRUM") ? th.primary.withAlpha (0.8f) : th.text);
            g.drawText (title, r.getX() + 14, r.getY() + 8, 300, 14, juce::Justification::left);
            return;
        }
        g.setColour (th.panel.withAlpha (panelAlpha)); g.fillRoundedRectangle (r.toFloat(), 10);
        g.setColour (c.withAlpha (0.6f)); g.drawRoundedRectangle (r.toFloat(), 10, 1.4f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold)); g.setColour (c);
        g.drawText (title, r.getX() + 12, r.getY() + 6, 260, 14, juce::Justification::left);
    };
    panel ({ 20, 78, 1240, 82 }, "SPECTRUM  //  OUTPUT", th.secondary);
    panel ({ 20, 172, 260, 460 }, "LOOPER  //  SAMPLER", th.primary);
    panel ({ 20, 644, 260, 238 }, "PERFORM", th.primary);
    panel ({ 292, 172, 968, 428 }, "FX RACK  //  8 SLOTS", th.secondary);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold)); g.setColour (th.dim.brighter (0.2f));
    g.drawText ("KEY / SCALE", 560, 180, 94, 14, juce::Justification::right);
    panel ({ 292, 612, 300, 128 }, "FILTER / MIX", th.secondary);
    panel ({ 604, 612, 460, 128 }, "MACROS  //  XY", th.quaternary);
    panel ({ 1076, 612, 184, 128 }, "SNAPSHOTS", th.tertiary);
    panel ({ 292, 752, 780, 130 }, "MODULATION  //  3 LFOs", th.quaternary);
    panel ({ 1084, 752, 176, 130 }, "EVOLVE  //  VARY", th.tertiary);
    {   // evolve progress bar + 4-bar variation map (lit = this bar gets a twist at the current VARY)
        const float vary = proc.apvts.getRawParameterValue ("vary")->load();
        const int bar = proc.currentBar.load();
        for (int b = 0; b < 4; ++b)
        {
            const juce::Rectangle<float> r (1176.0f + (float) b * 19.0f, 840.0f, 16.0f, 8.0f);
            const bool twist = b > 0 && proc.variationLabel (b) != "HOME" && vary > 0.001f && proc.variationRank (b) < vary;
            g.setColour (twist ? th.tertiary : th.line); g.fillRoundedRectangle (r, 2);
            if (b == bar) { g.setColour (th.text); g.drawRoundedRectangle (r.expanded (1.5f), 2, 1.2f); }
        }
        g.setColour (th.quaternary.withAlpha (0.9f));
        g.fillRoundedRectangle (1092.0f, 840.0f, 74.0f * proc.evolvePhase.load(), 8.0f, 2);
        g.setColour (th.line); g.drawRoundedRectangle (1092.0f, 840.0f, 74.0f, 8.0f, 2, 1.0f);
    }

    for (int i = 0; i < CyborgProcessor::numSlots; ++i)
    {
        const int x = 304 + (i % 4) * 238, y = 200 + (i / 4) * 198;
        const auto c = th.fx[(size_t) (i % 6)];
        const bool used = slots[(size_t) i].shownType > 0;
        if (th.metal && ! skinImage.isValid())
        {
            const juce::Rectangle<float> sr ((float) x, (float) y, 232, 192);
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (sr, 8);
            g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (sr, 8, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (sr.translated (0, 1), 8, 1.0f);
            if (used) { g.setColour (c); g.fillRoundedRectangle (sr.withHeight (3).reduced (12, 0), 1.5f); }
        }
        else
        {
        g.setColour (th.bg.withAlpha (0.55f * panelAlpha)); g.fillRoundedRectangle ((float) x, (float) y, 232, 192, 8);
        g.setColour (c.withAlpha (used ? 0.7f : 0.25f)); g.drawRoundedRectangle ((float) x, (float) y, 232, 192, 8, 1.2f);
        }
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold)); g.setColour (c.withAlpha (used ? 1.0f : 0.4f));
        g.drawText (juce::String (i + 1), x + 4, y + 8, 16, 20, juce::Justification::centred);
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold)); g.setColour (th.dim);
        g.drawText ("L     PAN     R", x + 84, y + 140, 84, 8, juce::Justification::centred);
    }

    const bool lp = proc.looping;
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (lp ? th.primary : th.dim.brighter (0.2f));
    if (lp) g.fillEllipse (100, 293, 10, 10); else g.drawEllipse (100, 293, 10, 10, 1.5f);
    g.drawText (lp ? (proc.hasSample() ? "PLAYING SAMPLE" : "LOOPING") : (proc.hasSample() ? "SAMPLE READY" : "LISTENING"), 116, 290, 160, 16, juce::Justification::left);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (proc.hasSample() ? th.text : th.dim);
    g.drawFittedText (proc.hasSample() ? "Sample: " + proc.getSampleName() : "No sample: LOOP grabs the last bars you played", 40, 380, 220, 18, juce::Justification::centred, 1);
    g.setColour (th.dim); g.setFont (juce::FontOptions (9.5f));
    g.drawFittedText ("MIDI " + daw::note (proc.sliceBase.load()) + "+ plays slices  |  drag audio onto CYBORG", 104, 604, 160, 20, juce::Justification::centredLeft, 2);

    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    for (int k = 0; k < 2; ++k)
    {
        g.setColour (proc.hasSnapshot (k) ? th.tertiary : th.dim);
        g.drawText (proc.hasSnapshot (k) ? "SAVED" : "EMPTY", 1088, 668 + k * 48, 64, 12, juce::Justification::centred);
    }

    for (int k = 0; k < 3; ++k)
    {
        const int x = 306 + k * 256;
        const float v = proc.lfoView[k].load();
        g.setColour (th.line); g.fillRoundedRectangle ((float) x + 164, 830, 80, 6, 3);
        g.setColour (th.quaternary);
        const float cx = (float) x + 204;
        g.fillRoundedRectangle (juce::jmin (cx, cx + v * 40), 830, std::abs (v * 40) + 2, 6, 3);
        g.setColour (th.dim.brighter (0.2f));
        g.drawText ("LFO " + juce::String (k + 1), x + 164, 806, 60, 14, juce::Justification::left);
    }

    if (dragHover)
    {
        g.setColour (th.primary.withAlpha (0.18f)); g.fillRect (0, 0, W, H);
        g.setColour (th.primary); g.drawRect (4, 4, W - 8, H - 8, 3);
        g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
        g.drawText ("DROP TO LOAD SAMPLE", 0, H / 2 - 20, W, 40, juce::Justification::centred);
    }
}

void CyborgEditor::resized()
{
    const float sc = (float) getWidth() / (float) baseW;
    auto R = [sc] (int x, int y, int w, int h) { return juce::Rectangle<int> (juce::roundToInt (x * sc), juce::roundToInt (y * sc), juce::roundToInt (w * sc), juce::roundToInt (h * sc)); };
    auto place = [&] (Knob& k, int x, int y, int size)
    {
        k.l.setBounds (R (x - 16, y, size + 32, 14));
        k.s.setBounds (R (x, y + 14, size, size + 18));
        k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::roundToInt (60 * sc), juce::roundToInt (16 * sc));
        k.l.setFont (juce::FontOptions (10.0f * sc, juce::Font::bold));
    };

    spectrum.setBounds (R (34, 98, 960, 54));
    vu.setBounds (R (1022, 96, 226, 58));
    themeBox.setBounds (R (360, 22, 150, 28));
    skinBtn.setBounds (R (516, 22, 56, 28));
    prevBtn.setBounds (R (580, 22, 28, 28));
    presetBtn.setBounds (R (612, 22, 250, 28));
    nextBtn.setBounds (R (866, 22, 28, 28));
    saveBtn.setBounds (R (900, 22, 64, 28));
    undoBtn.setBounds (R (970, 22, 62, 28));
    redoBtn.setBounds (R (1036, 22, 62, 28));
    helpBtn.setBounds (R (1102, 22, 32, 28));
    tipsBtn.setBounds (R (1144, 54, 116, 19));
    dawBox.setBounds (R (1036, 53, 102, 21));
    mapBtn.setBounds (R (196, 647, 76, 18));
    mapDoneBtn.setBounds (R (116, 647, 76, 18));

    loopBtn.setBounds (R (40, 198, 220, 86));
    barsBox.setBounds (R (40, 314, 104, 26));
    flipBtn.setBounds (R (156, 314, 104, 26));
    loadBtn.setBounds (R (40, 350, 104, 26));
    ejectBtn.setBounds (R (156, 350, 104, 26));
    syncBox.setBounds (R (40, 404, 220, 26));
    place (loopMix, 40, 446, 60); place (loopVol, 120, 446, 60); place (pitch, 200, 446, 60);
    sliceBtn.setBounds (R (40, 546, 60, 22));
    slicesBox.setBounds (R (104, 546, 76, 22));
    remixBtn.setBounds (R (184, 546, 76, 22));
    sliceStrip.setBounds (R (40, 574, 220, 26));
    sliceReset.setBounds (R (40, 604, 58, 20));

    for (int i = 0; i < CyborgProcessor::numPads; ++i)
        pads[(size_t) i]->setBounds (R (32 + (i % 2) * 122, 668 + (i / 2) * 42, 114, 36));
    recBtn.setBounds (R (32, 840, 58, 30));
    dragTile.setBounds (R (96, 840, 172, 30));

    detectBtn.setBounds (R (660, 176, 78, 22));
    keyBox.setBounds (R (742, 176, 60, 22));
    scaleBox.setBounds (R (806, 176, 150, 22));
    randomBtn.setBounds (R (1004, 176, 120, 22));
    routingBox.setBounds (R (1130, 176, 120, 22));
    for (int i = 0; i < CyborgProcessor::numSlots; ++i)
    {
        auto& sl = slots[(size_t) i];
        const int x = 304 + (i % 4) * 238, y = 200 + (i / 4) * 198;
        sl.type.setBounds (R (x + 22, y + 6, 140, 24));
        sl.solo.setBounds (R (x + 166, y + 6, 26, 24));
        sl.on.setBounds (R (x + 196, y + 6, 32, 24));
        place (sl.amt, x + 16, y + 36, 50);
        place (sl.chr, x + 92, y + 36, 50);
        place (sl.mix, x + 168, y + 36, 50);
        sl.seq.setBounds (R (x + 8, y + 122, 48, 20));
        sl.pan.setBounds (R (x + 84, y + 124, 84, 16));
        sl.left.setBounds (R (x + 176, y + 122, 24, 20));
        sl.right.setBounds (R (x + 202, y + 122, 24, 20));
        sl.strip->setBounds (R (x + 8, y + 146, 216, 40));
    }

    place (filterK, 306, 630, 46); place (mix, 362, 630, 46); place (panK, 418, 630, 46); place (widthK, 474, 630, 46); place (outK, 530, 630, 46);
    for (int m = 0; m < CyborgProcessor::numMacros; ++m) place (macros[(size_t) m], 626 + m * 76, 628, 52);
    xy.setBounds (R (938, 630, 114, 100));

    storeA.setBounds (R (1088, 638, 64, 26));
    storeB.setBounds (R (1088, 686, 64, 26));
    place (morphK, 1180, 630, 52);

    for (int k = 0; k < 3; ++k)
    {
        const int x = 306 + k * 256;
        lfoRate[(size_t) k].setBounds (R (x, 778, 92, 24));
        lfoShape[(size_t) k].setBounds (R (x, 808, 92, 24));
        lfoTarget[(size_t) k].setBounds (R (x, 838, 92, 24));
        place (lfoDepth[(size_t) k], x + 104, 772, 50);
    }
    place (evolveK, 1106, 768, 40); place (varyK, 1190, 768, 40);
    evolveBarsBox.setBounds (R (1092, 852, 74, 22));
    newVarBtn.setBounds (R (1176, 852, 74, 22));

    browser.setBounds (R (290, 170, 700, 560));
    help.setBounds (R (240, 120, 800, 680));
    help.applyFontToAllText (juce::FontOptions (13.5f * sc), true);
    help.setIndents (juce::roundToInt (18 * sc), juce::roundToInt (14 * sc));
    helpClose.setBounds (R (940, 130, 84, 26));
}
