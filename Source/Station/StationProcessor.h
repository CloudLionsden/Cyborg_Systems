#pragma once
#include "../PluginProcessor.h"
#include "ChordEngine.h"
#include "StationSynth.h"
#include "SoundLibrary.h"

// CYBORG STATION: chord + melody instrument. Its sound runs through a full CYBORG FX rack built in.
class StationProcessor : public juce::AudioProcessor
{
public:
    static constexpr int maxChords = 8, ticksPerBeat = 24;
    StationProcessor();
    ~StationProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CYBORG STATION"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- actions (message thread) ----
    void loadProgression (int bankIndex);
    void generateProgression();
    void newMelody();
    juce::File exportMidi();
    void auditionChord (int slot, bool on);
    void loadSoundPreset (int libraryIndex, bool melody);   // sets the engine, its knobs and (for chords) the CYBORG FX chain
    std::atomic<int> chordPreset { -1 }, melPreset { -1 };
    std::atomic<float> chordGainDb { 0 }, melGainDb { 0 };

    // ---- info for the UI ----
    juce::String chordName (int slot) const;
    juce::String chordRoman (int slot) const;
    int numChords() const { return 4 << (int) p ("prog_len"); }
    std::atomic<int> playingChord { -1 };
    std::array<std::atomic<int>, 128> keyState {};     // 0 off, 1 chord note, 2 melody note
    std::array<std::array<std::atomic<int>, 8>, maxChords> chordView {};   // voiced notes per chord, for the UI
    juce::String progressionName;
    static constexpr int peakSize = 256;                // output peaks (one per 256 samples) for the SOUND page screen
    std::array<std::atomic<float>, peakSize> peakRing {};
    std::atomic<int> peakWrite { 0 };
    double getSr() const { return sr; }

    juce::AudioProcessorValueTreeState apvts;
    CyborgProcessor fx;   // the built-in CYBORG rack
    static juce::String slotParam (const char* what, int i) { return juce::String (what) + juce::String (i + 1); }

    static const juce::StringArray rhythmNames, arpNames, arpRates, chordLengths;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    float pi (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    void rebuildIfNeeded();
    struct Ev { double on = 0, off = 0; int note = 0; float vel = 0; bool melody = false; bool started = false, used = false; };
    int eventsAtTick (long long tick, const station::Chord& chord, int chordIdx, bool includeMelody, double strumBeats, const station::Melody& mel, Ev* out, int maxOut) const;
    void buildHarmony (std::array<station::Chord, maxChords>& outChords, station::Melody& outMel) const;
    void queue (const Ev& e);
    void flushAll (juce::MidiBuffer* midiOut, int offset);
    station::SoundParams soundParams (bool melody) const;

    station::Synth synth;
    std::array<station::Chord, maxChords> chords;
    station::Melody melody;
    juce::int64 melodySeed = 12345;
    std::atomic<juce::int64> settingsVersion { 1 }; juce::int64 builtVersion = 0;


    std::array<Ev, 512> pending;
    double sr = 44100.0, internalPpq = 0, lastPpq = -1;
    long long lastTick = -1;
    bool wasRunning = false;
    std::array<bool, 128> held {}; int heldCount = 0; station::Chord keysChord; bool keysChordOn = false;
    std::array<int, 16> auditionNotes {}; int auditionCount = 0; std::atomic<int> auditionSlot { -1 }; int auditionPlaying = -1;
    juce::AudioBuffer<float> fxBuf;
    float peakAcc = 0; int peakN = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StationProcessor)
};
