#pragma once
#include "CyborgDSP.h"
#include "FXLib.h"

class CyborgProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    static constexpr int numSlots = 8, numSteps = 16, numPads = 8, numMacros = 4, maxMacroLinks = 64;
    CyborgProcessor();
    ~CyborgProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CYBORG"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- presets ----
    struct PresetInfo { juce::String name, tag; };
    static juce::Array<PresetInfo> factoryPresets();
    static juce::StringArray factoryPresetNames();
    void loadFactoryPreset (int index);
    juce::File userPresetFolder() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& file);

    // ---- samples ----
    bool loadSample (const juce::File& file);
    void ejectSample();
    juce::String getSampleName() const { return sampleName; }
    bool hasSample() const { return looper.hasSample(); }

    // ---- rack tools (message thread) ----
    void randomizeRack();
    void swapSlots (int a, int b);
    void storeSnapshot (int which);
    bool hasSnapshot (int which) const;
    void applyMorph (float amount);
    static juce::StringArray morphIds();
    void pollMorph();   // applies the (automatable) MORPH parameter; runs on a timer even with the window closed

    // ---- key detection (from the loop/sample, or 8 s of live input) ----
    void startKeyDetect();
    std::atomic<int> detectStatus { 0 };      // 0 idle, 1 listening, 2 found, 3 not sure
    std::atomic<float> detectProgress { 0 };
    juce::String detectMessage;

    // ---- slices ----
    void remixSlices();
    void resetSlices();
    juce::String sliceLabel (int step) const;
    cyborg::Looper& getLooperRW() { return looper; }
    static constexpr int sliceFirstNote = 60;   // MIDI notes C3 and up play slices

    // ---- per-bar variation ----
    void newVariation();
    juce::String variationLabel (int bar) const;
    float variationRank (int bar) const { return varPlan[(size_t) bar].rank.load(); }
    std::atomic<int> currentBar { 0 };
    std::atomic<float> evolvePhase { 0 };

    // ---- step sequencer (one 16-step row per slot) ----
    std::array<std::array<std::atomic<float>, numSteps>, numSlots> steps;
    std::atomic<int> currentStep { 0 };
    void setStep (int slot, int step, float value) { steps[(size_t) slot][(size_t) step] = juce::jlimit (0.0f, 1.0f, value); }

    // ---- performance pads (hold to play; MIDI notes C1..G1 also play them) ----
    static const juce::StringArray padNames;
    static constexpr int padFirstNote = 36;
    std::array<std::atomic<bool>, numPads> padHeld {};
    std::array<std::atomic<float>, numPads> padLevelView {};

    // ---- controller setup: learnable pad notes, slice start note, QUICK MAP (works with any controller) ----
    std::array<std::atomic<int>, numPads> padNote;
    std::atomic<int> sliceBase { 60 };
    std::atomic<int> quickMapStage { -1 };          // 0-7 knobs, 8-15 pads, 16 slice key, -1 off
    static constexpr int quickMapSteps = 17;
    static const juce::StringArray quickMapKnobs;   // parameter IDs for the 8 knobs
    void startQuickMap() { quickLastCC = -1; quickMapStage = 0; }
    void skipQuickMapStep() { const int s = quickMapStage.load(); if (s >= 0) quickMapStage = s + 1 >= quickMapSteps ? -1 : s + 1; }
    void stopQuickMap() { quickMapStage = -1; }

    // ---- MIDI learn ----
    void startMidiLearn (const juce::String& paramId);
    void clearMidi (const juce::String& paramId);
    int ccFor (const juce::String& paramId) const;
    std::atomic<int> learnTarget { -1 };

    // ---- macros (each can move up to 64 parameters) ----
    void assignMacro (int macro, const juce::String& paramId, float depth);
    void clearMacroLinks (const juce::String& paramId);
    juce::StringArray macroTargets (int macro) const;
    int macroFor (const juce::String& paramId) const;

    // ---- record + drag out ----
    void startRecording();
    juce::File stopRecordingAndExport();
    std::atomic<bool> recording { false };
    float recordedSeconds() const { return (float) recLen.load() / (float) juce::jmax (1.0, sr); }

    // ---- misc ----
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> lfoView[3] { 0, 0, 0 };
    std::atomic<bool> looping { false };
    std::atomic<float> cpuLoad { 0.0f };

    static const juce::StringArray lfoTargets, lfoRates, lfoShapes;
    static juce::String slotId (int slot, const char* what) { return "slot" + juce::String (slot + 1) + "_" + what; }

    // visual taps
    static constexpr int scopeSize = 4096;
    std::array<float, scopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<float> peakL { 0 }, peakR { 0 }, rmsL { 0 }, rmsR { 0 };
    const cyborg::Looper& getLooper() const { return looper; }

private:
    struct Prm { std::atomic<float>* raw = nullptr; juce::RangedAudioParameter* p = nullptr; int idx = 0; };
    struct SlotPrm { Prm type, on, amt, chr, mix, solo, seq, pan; };
    struct MacroLink { std::atomic<int> param { -1 }, macro { 0 }; std::atomic<float> depth { 0 }; };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    Prm bind (const juce::String& id);
    float val (const Prm& x) const;        // parameter value including macro movement
    int indexOf (const juce::String& id) const;
    void forceLoopOff();
    void pushSampleToLooper();
    void writeExtrasToState();
    void readExtrasFromState (bool includeController = true);
    int quickLastCC = -1;
    void resetExtras();

    cyborg::Looper looper;
    std::array<std::array<std::unique_ptr<cyfx::FX>, cyfx::numTypes>, numSlots> fx;
    std::array<std::unique_ptr<cyfx::FX>, numPads> padFx;
    static const float padChr[numPads], padAmt[numPads];

    juce::Array<juce::RangedAudioParameter*> allParams;
    std::array<float, 256> macroOffset {};
    std::array<MacroLink, maxMacroLinks> links;
    std::array<std::atomic<int>, 128> ccMap;

    Prm pKey, pScale, pSliceOn, pSlices, pEvolve, pEvolveBars, pVary;
    std::vector<float> detectBuf; std::atomic<int> detectPos { 0 }; std::atomic<bool> detectArmed { false };
    void finishKeyDetect (const float* mono, int n, double rate);
    void writeSliceOrder();
    void readSliceOrder();
    static constexpr int evoN = numSlots * 3 + 1;
    std::array<float, evoN> evoFrom {}, evoTo {}; long long evoCycle = -1;
    struct VarStep { std::atomic<int> pad { -1 }, start { 0 }, len { 0 }; std::atomic<float> rank { 1.0f }; };
    std::array<VarStep, 4> varPlan;
    std::array<bool, numPads> varHeld {};
    void writeVariation(); void readVariation();
    Prm pLoop, pBars, pPitch, pFlip, pLoopMix, pLoopVol, pSync, pRouting, pFilter, pMix, pOut, pPan, pWidth, pMorph;
    std::array<Prm, numPads> pPad;
    float lastMorph = 0.0f;
    void timerCallback() override { pollMorph(); }
    static void balance (float* L, float* R, int n, float pan);
    std::array<Prm, numMacros> pMacro;
    std::array<SlotPrm, numSlots> sp;
    struct LfoPrm { Prm rate, depth, target, shape; }; std::array<LfoPrm, 3> lp;

    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::AudioBuffer<float> dryBuf, wetBuf, tmpBuf, workBuf, slotIn, recBuf;
    juce::AudioBuffer<float> sampleOriginal; double sampleOriginalRate = 44100.0; juce::String sampleName;
    double sr = 44100.0, lfoPhase[3] { 0, 0, 0 }, seqPos = 0;
    float lfoHold[3] { 0, 0, 0 }, follower = 0;
    std::array<float, numSlots> seqGain {};
    std::array<float, numPads> padLevel {};
    std::array<bool, numPads> midiHeld {}, wasHeld {};
    juce::Random audioRnd;
    std::atomic<int> recLen { 0 };
    bool lastLoopState = false, prepared = false;
    int lastType[numSlots] {};
    juce::SmoothedValue<float> outGain, mixSm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CyborgProcessor)
};
