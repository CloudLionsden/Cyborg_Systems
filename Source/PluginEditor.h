#pragma once
#include "PluginProcessor.h"
#include "Theme.h"
#include "Visuals.h"
#include "Metal.h"

// ---- DAW-aware note names: the same MIDI note is "C1" in Ableton but "C3" in FL Studio ----
namespace daw
{
    const juce::StringArray& names();          // FL Studio, Ableton Live, Reason, Maschine, Other
    int current();                             // saved choice (shared by CYBORG and STATION)
    void set (int index);
    juce::String note (int midiNote);          // note name in the chosen DAW's style
    juce::String guide (int index);            // setup steps for that DAW
}

class CyborgLook : public juce::LookAndFeel_V4
{
public:
    void applyTheme (const Theme&);
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    Theme theme = Theme::get (0);
};

// 16-step row for one rack slot: click to toggle, drag up/down to set level, right-click for patterns
class StepStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepStrip (CyborgProcessor& p, const Theme& t, int s) : proc (p), th (t), slot (s) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    juce::Colour accent;
private:
    int stepAt (float x) const { return juce::jlimit (0, CyborgProcessor::numSteps - 1, (int) (x / (float) getWidth() * CyborgProcessor::numSteps)); }
    void setFromMouse (const juce::MouseEvent&, bool toggle);
    CyborgProcessor& proc; const Theme& th; int slot; float dragValue = 1.0f;
};

// slice order display: click to hear a slice, right-click to change it
class SliceStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    SliceStrip (CyborgProcessor& p, const Theme& t) : proc (p), th (t) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { proc.getLooperRW().trigSlice = -1; }
private:
    int count() const { return 4 << (int) proc.apvts.getRawParameterValue ("slices")->load(); }
    CyborgProcessor& proc; const Theme& th;
};

// hold-to-play performance pad
class PerfPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    PerfPad (CyborgProcessor& p, const Theme& t, int i) : proc (p), th (t), index (i) {}
    void paint (juce::Graphics&) override;
    // pads are host parameters, so FL Studio can record and automate them
    void mouseDown (const juce::MouseEvent&) override { if (auto* p = param()) { p->beginChangeGesture(); p->setValueNotifyingHost (1.0f); } repaint(); }
    void mouseUp (const juce::MouseEvent&) override { if (auto* p = param()) { p->setValueNotifyingHost (0.0f); p->endChangeGesture(); } repaint(); }
    juce::RangedAudioParameter* param() const { return proc.apvts.getParameter ("pad" + juce::String (index + 1)); }
    juce::Colour accent;
private:
    CyborgProcessor& proc; const Theme& th; int index;
};

// X = Macro 1, Y = Macro 2
class XYPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    XYPad (CyborgProcessor& p, const Theme& t) : proc (p), th (t) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override { move (e); }
    void mouseUp (const juce::MouseEvent&) override;
private:
    void move (const juce::MouseEvent&);
    CyborgProcessor& proc; const Theme& th;
};

// drag the last recording straight into your DAW
class DragTile : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragTile (const Theme& t) : th (t) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (file.existsAsFile() && ! e.mouseWasDraggedSinceMouseDown()) file.revealToUser(); }
    juce::File file;
    juce::String emptyText { "REC, then drag out" }, label { "DRAG TO DAW" };
private:
    const Theme& th; bool dragging = false;
};

// tag-filtered, searchable preset browser with favorites
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    struct Entry { juce::String name, tag; int factoryIndex = -1; juce::File file; };
    PresetBrowser (const Theme& t);
    void setEntries (const juce::Array<Entry>& e) { all = e; refilter(); }
    std::function<void (const Entry&)> onLoad;
    std::function<void()> onClose;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refilter();
    juce::TextEditor search;
private:
    int getNumRows() override { return shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    bool isFavorite (const juce::String& n) const;
    void toggleFavorite (const juce::String& n);
    const Theme& th;
    juce::Array<Entry> all, shown;
    juce::String tag = "All";
    juce::OwnedArray<juce::TextButton> tagButtons;
    juce::TextButton close { "CLOSE" };
    juce::ListBox list { "presets", this };
};

class CyborgEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit CyborgEditor (CyborgProcessor&);
    ~CyborgEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    // used by the test harness
    void setThemeIndex (int index);
    bool importSkinImage (const juce::File& imageFile);
    void tick() { timerCallback(); }
    bool loadSampleFile (const juce::File& f);
    void showBrowser (bool show);
    void showHelp (bool show);
    void searchBrowser (const juce::String& q) { browser.search.setText (q, false); browser.refilter(); }
    juce::String hintFor (juce::Component* c) const;          // FL-style hint bar text for a control
    void setLogoStyle (int style);
    static juce::StringArray logoStyles() { return { "Circuit", "Chrome Stencil", "Glitch" }; }
    void showHintFor (juce::Component* c) { hintOverride = c; timerCallback(); }
    juce::Component* componentForParam (const juce::String& id) const;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragHover = false; repaint(); }
    static constexpr int baseW = 1280, baseH = 900;

private:
    void timerCallback() override;
    void refreshPresetList();
    void loadPresetEntry (int index);
    void showSkinMenu();
    void showParamMenu (const juce::String& paramId, juce::Component* target);
    void applyTheme();
    void loadSkinFromState();
    juce::var ui (const juce::Identifier& id, const juce::var& fallback) const;
    void setUi (const juce::Identifier& id, const juce::var& v);

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<SA> a; };
    void setupKnob (Knob&, const juce::String& id, const juce::String& label, const juce::String& tip = {});
    void toggleWithTip (juce::Button&, std::unique_ptr<BA>&, const juce::String& id, const juce::String& tip);

    CyborgProcessor& proc;
    CyborgLook look;
    Theme& th = look.theme;
    std::unique_ptr<juce::TooltipWindow> tips;   // optional pop-ups; the hint bar is the main help
    juce::TextButton tipsBtn { "POP-UPS" };
    juce::String hintText; juce::Component* hintOverride = nullptr;
    void setPopups (bool on);
    void drawLogo (juce::Graphics&, float pulse);
    std::map<juce::Component*, juce::String> paramOf;   // for the right-click menu

    LoopButton loopBtn { proc, th };
    juce::TextButton flipBtn { "FLIP" };
    SpectrumView spectrum { proc, th };
    VuMeter vu { proc, th };
    std::unique_ptr<BA> loopAtt, flipAtt;
    juce::ComboBox barsBox, routingBox, syncBox, keyBox, scaleBox;
    std::unique_ptr<CA> barsAtt, routingAtt, syncAtt, keyAtt, scaleAtt;

    struct SlotUI
    {
        juce::ComboBox type; juce::TextButton on { "ON" }, solo { "S" }, seq { "SEQ" }, left { "<" }, right { ">" };
        Knob amt, chr, mix; juce::Slider pan; std::unique_ptr<SA> panAtt; std::unique_ptr<CA> typeAtt; std::unique_ptr<BA> onAtt, soloAtt, seqAtt; int shownType = -1;
        std::unique_ptr<StepStrip> strip;
    };
    std::array<SlotUI, CyborgProcessor::numSlots> slots;
    Knob loopMix, loopVol, pitch, filterK, mix, outK, panK, widthK, morphK;
    std::array<Knob, CyborgProcessor::numMacros> macros;
    XYPad xy { proc, th };
    std::array<std::unique_ptr<PerfPad>, CyborgProcessor::numPads> pads;
    juce::TextButton mapBtn { "MAP" }, mapDoneBtn { "DONE" };
    juce::ComboBox dawBox;
    void refreshHelp();
    juce::TextButton detectBtn { "DETECT" }, sliceBtn { "SLICE" }, remixBtn { "REMIX" }, sliceReset { "RESET" }, newVarBtn { "NEW" };
    juce::ComboBox slicesBox, evolveBarsBox; std::unique_ptr<CA> slicesAtt, evolveBarsAtt; std::unique_ptr<BA> sliceAtt;
    Knob evolveK, varyK;
    SliceStrip sliceStrip { proc, th };
    int lastDetect = 0; juce::uint32 detectShownAt = 0;
    juce::TextButton loadBtn { "LOAD" }, ejectBtn { "EJECT" }, randomBtn { "RANDOMIZE" }, storeA { "SET A" }, storeB { "SET B" };
    juce::TextButton recBtn { "REC" }, undoBtn { "UNDO" }, redoBtn { "REDO" }, helpBtn { "?" }, prevBtn { "<" }, nextBtn { ">" }, presetBtn { "Init" };
    DragTile dragTile { th };

    bool dragHover = false;

    std::array<juce::ComboBox, 3> lfoRate, lfoTarget, lfoShape;
    std::array<std::unique_ptr<CA>, 3> lfoRateAtt, lfoTargetAtt, lfoShapeAtt;
    std::array<Knob, 3> lfoDepth;

    juce::ComboBox themeBox;
    juce::TextButton saveBtn { "SAVE" }, skinBtn { "SKIN" };
    juce::Array<PresetBrowser::Entry> entries;
    int currentEntry = 0;
    PresetBrowser browser { th };
    juce::TextEditor help;
    juce::TextButton helpClose { "CLOSE" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Image skinImage;
    float glow = 0.0f;
    int tickCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CyborgEditor)
};
