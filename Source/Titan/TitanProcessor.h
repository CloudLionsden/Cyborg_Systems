#pragma once
#include "../PluginProcessor.h"
#include "TitanEngine.h"
#include "Params.h"
#include "Presets.h"

// CYBORG TITAN: 4-layer synth (2,888 sounds) with the full CYBORG FX rack built in.
class TitanProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    TitanProcessor();
    ~TitanProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CYBORG TITAN"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- sounds ----
    void loadPresetIntoLayer (int presetIndex, int layer);
    int getLayerPreset (int layer) const { return layerPreset[(size_t) juce::jlimit (0, 3, layer)]; }
    int getMulti() const { return currentMulti; }   // -1 unless the last thing loaded was a Multi
    std::atomic<int> selectedLayer { 0 };
    float rawValue (const juce::String& id) const { auto* v = apvts.getRawParameterValue (id); return v ? v->load() : 0.0f; }
    void setParam (const juce::String& id, float realValue);

    // ---- global macros drive the same macro on every layer ----
    void pushMacros();   // also called by tests
    void tick() { timerCallback(); }

    // ---- MIDI capture: records what you play, saves a .mid to drag into your DAW ----
    void startCapture();
    juce::File stopCapture();
    std::atomic<bool> capturing { false };
    int capturedNotes() const { return capturedCount.load(); }

    // ---- MIDI learn for the 4 macros + master (right-click a macro) ----
    std::atomic<int> learnTarget { -1 };
    std::array<std::atomic<int>, 5> ccMap {};
    static juce::String learnParam (int t) { return t < 4 ? "g_" + Params::macroIds()[t] : juce::String ("master_vol"); }

    // ---- UI feeds ----
    static constexpr int peakSize = 256;
    std::array<std::atomic<float>, peakSize> peakRing {};
    std::atomic<int> peakWrite { 0 };
    std::atomic<float> meterL { 0 }, meterR { 0 };
    double getSr() const { return sr; }
    juce::MidiKeyboardState keyboardState;

    juce::AudioProcessorValueTreeState apvts;
    CyborgProcessor fx;   // the built-in CYBORG rack
    double fallbackBpm = 120.0;

private:
    void timerCallback() override;

    std::array<std::unique_ptr<TitanEngine>, Params::numLayers> engines;
    std::array<int, Params::numLayers> layerPreset { 0, -1, -1, -1 };
    std::array<float, 4> lastMacro { 0, 0, 0, 0 };
    int currentProgram = 0, currentMulti = -1;
    juce::SmoothedValue<float> masterGain;
    juce::AudioBuffer<float> fxBuf;
    double sr = 44100.0;
    float peakAcc = 0; int peakN = 0;

    // capture: audio thread -> FIFO -> message thread
    struct NoteEv { double sample; int note; float vel; bool on; };
    std::array<NoteEv, 4096> capBuf {};
    juce::AbstractFifo capFifo { 4096 };
    std::atomic<double> capSample { 0 };
    std::atomic<int> capturedCount { 0 };
    juce::MidiMessageSequence captured;
    double capBpm = 120.0;
    void drainCapture();

    std::array<std::atomic<float>, 5> ccPending;   // CC values waiting for the message thread (-1 = none)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TitanProcessor)
};
