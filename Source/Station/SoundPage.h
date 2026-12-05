#pragma once
#include "StationProcessor.h"
#include "../PluginEditor.h"

// STATION's SOUND page: browse the 160-sound library by category, shape the sound with big knobs,
// see it on a glowing screen and drag its envelope. Laid out at 1280 x 900 and scaled by the editor.
juce::PropertiesFile& stationSettings();

class SoundPage : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    SoundPage (StationProcessor&, CyborgLook&);
    ~SoundPage() override;
    static constexpr int W = 1280, H = 900;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override {}
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    // also used by tests
    bool melodyTarget() const { return melTarget; }
    void setTarget (bool melody);
    void step (int dir);                 // previous / next sound in the current category
    void selectCategory (int cat);       // -1 = favourites
    int currentPreset() const;
    void toggleFavourite();
    bool isFavourite (int preset) const;
    juce::String hint;                   // set by the editor's hint system
    void tick() { timerCallback(); }
    void applyColours();

private:
    void timerCallback() override;
    void bind();                         // (re)attach knobs to chord or melody parameters
    void showPresetMenu();
    juce::Array<int> presetsIn (int cat) const;
    float prm (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void setPrm (const juce::String& id, float v);
    juce::Rectangle<float> envArea() const { return { 712, 356, 540, 214 }; }
    juce::Point<float> envPoint (int i) const;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<SA> a; };
    void setupKnob (Knob&, int size, juce::Colour);

    StationProcessor& proc;
    CyborgLook& look;
    const Theme& th;
    bool melTarget = false;
    int category = 0, hoverCat = -2;

    juce::TextButton chordsBtn { "CHORDS" }, melodyBtn { "MELODY" }, playBtn { "PLAY" }, prevBtn { "<" }, nextBtn { ">" },
                     starBtn { "*" }, octDown { "-" }, octUp { "+" }, auditionBtn { "HOLD TO HEAR" }, fxOnBtn { "FX" }, fxLockBtn { "FX LOCK" }, arpBtn { "ARP" };
    std::unique_ptr<BA> playAtt, fxOnAtt, fxLockAtt;
    juce::Slider gain; std::unique_ptr<SA> gainAtt;
    std::array<juce::TextButton, 5> rateBtn;
    juce::Slider gateSl; std::unique_ptr<SA> gateAtt;

    Knob attackK, releaseK, toneK, charK;              // big row
    Knob driveK, widthK, glideK, strumK, filterK, mixK; // modules
    std::array<Knob, 3> fxK;                            // the sound's own FX chain
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> filterAtt2, mixAtt2;

    juce::String presetName, engineName;
    int dragHandle = -1, lastEngine = -1;
    std::array<float, 220> bars {};
    float glow = 0;
    juce::Rectangle<float> nameArea { 640, 22, 300, 34 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoundPage)
};
