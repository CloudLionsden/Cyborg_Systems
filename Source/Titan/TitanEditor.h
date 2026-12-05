#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "TitanProcessor.h"
#include "../PluginEditor.h"

juce::PropertiesFile& titanSettings();

// ---------------- SOUND page: browse 2,888 sounds, layers, macros, envelope, quick modules ----------------
class TitanSoundPage : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    TitanSoundPage (TitanProcessor&, CyborgLook&);
    ~TitanSoundPage() override;
    static constexpr int W = 1280, H = 900;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    // used by the editor and tests
    void selectLayer (int layer);
    void step (int dir);
    void selectCategory (int tab);    // 0 = FAVES, then the library categories
    int categoryTab() const { return category; }
    void toggleFavourite();
    bool isFavourite (int preset) const;
    int shownPreset() const;          // Multi if one is loaded, else the selected layer's sound
    void applyColours();
    void tick() { timerCallback(); }
    juce::String hint;
    DragTile midiTile;
    std::function<void()> onOpenRack;

private:
    void timerCallback() override;
    void bindLayer();
    void showPresetMenu();
    juce::Array<int> presetsIn (int tab) const;
    juce::String pre() const { return Params::layerPrefix (layer); }
    juce::Rectangle<float> envArea() const { return { 712, 432, 540, 216 }; }
    juce::Point<float> envPoint (int i) const;
    juce::Rectangle<float> layerCard (int l) const { return { 20.0f + (float) l * 312.0f, 314.0f, 304.0f, 104.0f }; }

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<SA> a; };
    void setupKnob (Knob&, int size, const juce::String& label, const juce::String& tip);

    TitanProcessor& proc;
    CyborgLook& look;
    const Theme& th;
    int layer = 0, category = 1, hoverTab = -2, dragHandle = -1;

    juce::TextButton recBtn { "REC MIDI" }, prevBtn, nextBtn, starBtn, randBtn { "RANDOM" }, trDown { "-" }, trUp { "+" }, hearBtn { "HEAR" },
                     monoBtn { "MONO" }, fxOnBtn, fxTabBtn { "OPEN RACK" };
    std::unique_ptr<BA> monoAtt, fxOnAtt;
    juce::ComboBox chordBox; std::unique_ptr<CA> chordAtt;
    juce::Slider gain, glideSl; std::unique_ptr<SA> gainAtt, glideAtt;
    std::array<juce::TextButton, 4> powerBtn;
    std::array<std::unique_ptr<BA>, 4> powerAtt;
    std::array<juce::Slider, 4> volSl, panSl;
    std::array<std::unique_ptr<SA>, 4> volAtt, panAtt;
    std::array<Knob, 4> macroK;
    Knob cutoffK, resK, rateK, depthK, reverbK, delayK, fxFilterK, fxMixK;
    std::array<float, 220> bars {};
    juce::Rectangle<float> nameArea { 640, 22, 300, 34 };
    float glow = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TitanSoundPage)
};

// ---------------- EDIT page: every engine control for the selected layer ----------------
class TitanEditPage : public juce::Component
{
public:
    TitanEditPage (TitanProcessor&, CyborgLook&);
    ~TitanEditPage() override;
    static constexpr int W = 1280, H = 900;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showLayer (int layer);
    int shownLayer() const { return layer; }
    juce::String hint;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    struct Knob   { juce::String id; std::unique_ptr<juce::Slider> slider; std::unique_ptr<juce::Label> label; std::unique_ptr<SA> attach; };
    struct Choice { juce::String id; std::unique_ptr<juce::ComboBox> box; std::unique_ptr<juce::Label> label; std::unique_ptr<CA> attach; };
    struct Toggle { juce::String id; std::unique_ptr<juce::TextButton> button; std::unique_ptr<BA> attach; };
    struct Item { int kind, index; };
    struct Section { juce::String title; std::vector<Item> items; juce::Rectangle<int> bounds; };
    void addKnob (Section&, const juce::String& id, const juce::String& text, const juce::String& tip);
    void addChoice (Section&, const juce::String& id, const juce::String& text, const juce::StringArray& items, const juce::String& tip);
    void addToggle (Section&, const juce::String& id, const juce::String& text, const juce::String& tip);

    TitanProcessor& proc;
    CyborgLook& look;
    int layer = -1;
    std::vector<Knob> knobs; std::vector<Choice> choices; std::vector<Toggle> toggles; std::vector<Section> sections;
    std::array<juce::TextButton, 4> layerTabs;
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TitanEditPage)
};

// ---------------- the plugin window ----------------
class TitanEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TitanEditor (TitanProcessor&);
    ~TitanEditor() override;
    static constexpr int baseW = 1280, pageH = 900, tabH = 40, baseH = pageH + tabH;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int page);   // 0 SOUND, 1 EDIT, 2 CYBORG FX
    TitanSoundPage& soundPage() { return *sound; }
    TitanEditPage& editPage() { return *edit; }
    void tick() { timerCallback(); }
    juce::String hintFor (juce::Component*) const;

private:
    void timerCallback() override;
    void applyTheme();
    TitanProcessor& proc;
    CyborgLook look;
    std::unique_ptr<TitanSoundPage> sound;
    std::unique_ptr<TitanEditPage> edit;
    std::unique_ptr<juce::AudioProcessorEditor> fxEditor;
    juce::TextButton tabSound { "SOUND" }, tabEdit { "EDIT" }, tabFx { "CYBORG FX" }, helpBtn { "?" };
    juce::ComboBox themeBox, dawBox;
    juce::TextEditor help;
    juce::TextButton helpClose { "CLOSE" };
    int page = 0, shownLayer = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TitanEditor)
};
