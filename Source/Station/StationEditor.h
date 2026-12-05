#pragma once
#include "StationProcessor.h"
#include "../PluginEditor.h"
#include "SoundPage.h"

// on-screen keyboard that lights up the notes STATION is playing
class KeyboardView : public juce::Component
{
public:
    KeyboardView (StationProcessor& p, const Theme& t) : proc (p), th (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    StationProcessor& proc; const Theme& th;
};

class StationEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StationEditor (StationProcessor&);
    ~StationEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    static constexpr int baseW = 1280, pageH = 900, tabH = 40, baseH = pageH + tabH;

    void showFxTab (bool fx);   // also used by tests
    void showPage (int page);   // 0 SOUND, 1 PROGRESSION, 2 CYBORG FX
    SoundPage* getSoundPage() { return soundPage.get(); }
    void tick() { timerCallback(); }
    juce::String hintFor (juce::Component*) const;

private:
    void timerCallback() override;
    void applyTheme();
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<SA> a; };
    void knob (Knob&, const juce::String& id, const juce::String& label, const juce::String& tip);
    void combo (juce::ComboBox&, std::unique_ptr<CA>&, const juce::String& id, const juce::StringArray& items, const juce::String& tip);
    void toggle (juce::Button&, std::unique_ptr<BA>&, const juce::String& id, const juce::String& tip);
    int cardAt (juce::Point<int>) const;

    StationProcessor& proc;
    CyborgLook look;
    Theme& th = look.theme;
    std::map<juce::Component*, juce::String> paramOf;

    juce::TextButton tabSound { "SOUND" }, tabStation { "PROGRESSION" }, tabFx { "CYBORG FX" };
    std::unique_ptr<juce::AudioProcessorEditor> fxEditor;
    std::unique_ptr<SoundPage> soundPage;
    bool fxTab = false; int page = 0;

    // header
    juce::TextButton playBtn { "PLAY" }, midiOutBtn { "MIDI OUT" }, fxOnBtn { "THROUGH CYBORG FX" }, openFxBtn { "OPEN CYBORG FX" };
    std::unique_ptr<BA> playAtt, midiOutAtt, fxOnAtt;
    juce::ComboBox modeBox, themeBox, dawBox; std::unique_ptr<CA> modeAtt;
    DragTile dragTile { th };
    juce::TextButton exportBtn { "MAKE MIDI" };

    // progression
    juce::ComboBox keyBox, scaleBox, genreBox, presetBox, lenBox, chordLenBox, extBox, voicingBox;
    std::unique_ptr<CA> keyAtt, scaleAtt, genreAtt, lenAtt, chordLenAtt, extAtt, voicingAtt;
    juce::TextButton generateBtn { "GENERATE" }, smoothBtn { "SMOOTH" }, bassBtn { "BASS" };
    std::unique_ptr<BA> smoothAtt, bassAtt;
    Knob octaveK;
    std::array<juce::ComboBox, StationProcessor::maxChords> degBox, qualBox;
    std::array<std::unique_ptr<CA>, StationProcessor::maxChords> degAtt, qualAtt;

    // play
    Knob strumK, gateK, swingK, humanK, arpOctK;
    juce::ComboBox rhythmBox, arpBox, arpRateBox; std::unique_ptr<CA> rhythmAtt, arpAtt, arpRateAtt;

    // sound
    juce::ComboBox soundBox; std::unique_ptr<CA> soundAtt;
    Knob toneK, charK, attackK, releaseK, widthK, volumeK;

    // melody
    juce::TextButton melOnBtn { "MELODY" }, newMelBtn { "NEW" }; std::unique_ptr<BA> melOnAtt;
    juce::ComboBox melSoundBox; std::unique_ptr<CA> melSoundAtt;
    Knob densityK, melOctK, melVolK;

    // output
    juce::ComboBox fxPresetBox;
    Knob masterK;

    KeyboardView keyboard { proc, th };
    juce::String hintText;
    int lastSound = -1, audition = -1;
    float glow = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StationEditor)
};
