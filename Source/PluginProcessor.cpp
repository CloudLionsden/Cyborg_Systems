#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

const juce::StringArray CyborgProcessor::lfoTargets { "Off", "Filter", "Slot 1", "Slot 2", "Slot 3", "Slot 4", "Slot 5", "Slot 6", "Slot 7", "Slot 8", "Loop Pitch", "Mix", "Pan" };
const juce::StringArray CyborgProcessor::lfoRates { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16" };
const juce::StringArray CyborgProcessor::lfoShapes { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Follower" };
const juce::StringArray CyborgProcessor::padNames { "STUTTER 1/8", "STUTTER 1/16", "TAPE STOP", "REVERSE", "GATE", "FREEZE", "SWEEP UP", "CRUSH" };
const juce::StringArray CyborgProcessor::quickMapKnobs { "macro1", "macro2", "macro3", "macro4", "morph", "filter", "mix", "evolve" };
const float CyborgProcessor::padChr[numPads] { 0.6f, 0.3f, 0.5f, 0.4f, 0.0f, 0.3f, 0.0f, 0.75f };
const float CyborgProcessor::padAmt[numPads] { 1.0f, 1.0f, 1.0f, 1.0f, 0.9f, 1.0f, 1.0f, 0.85f };
static const double lfoBeats[] { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25 };

juce::AudioProcessorValueTreeState::ParameterLayout CyborgProcessor::createLayout()
{
    using namespace juce;
    cyborg::LayoutBuilder l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + "%"; });
    auto panText = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
        const int p = roundToInt (v * 50); return p == 0 ? String ("C") : (p < 0 ? "L" + String (-p) : "R" + String (p)); });

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "loop", 1 }, "Loop", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Loop Length", StringArray { "1 bar", "2 bars", "4 bars" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Loop Pitch", NormalisableRange<float> (-12.f, 12.f, 1.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const int st = roundToInt (v); return (st > 0 ? "+" : "") + String (st) + " st"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "flip", 1 }, "Loop Flip", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "loopmix", 1 }, "Loop Dry/Wet", NormalisableRange<float> (0.f, 1.f), 1.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "loopvol", 1 }, "Loop Volume", NormalisableRange<float> (0.f, 1.5f), 1.f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sync", 1 }, "Sample Sync", StringArray { "Original speed", "Fit to bars" }, 1));

    for (int s = 0; s < numSlots; ++s)
    {
        const String n (s + 1);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { slotId (s, "type"), 1 }, "Slot " + n + " Effect", cyfx::names(), 0));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { slotId (s, "on"), 1 }, "Slot " + n + " On", true));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { slotId (s, "amt"), 1 }, "Slot " + n + " Amount", NormalisableRange<float> (0.f, 1.f), .5f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { slotId (s, "chr"), 1 }, "Slot " + n + " Character", NormalisableRange<float> (0.f, 1.f), .5f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { slotId (s, "mix"), 1 }, "Slot " + n + " Dry/Wet", NormalisableRange<float> (0.f, 1.f), 1.f, pct));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { slotId (s, "solo"), 1 }, "Slot " + n + " Solo", false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { slotId (s, "seq"), 1 }, "Slot " + n + " Step Sequencer", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { slotId (s, "pan"), 1 }, "Slot " + n + " Pan", NormalisableRange<float> (-1.f, 1.f), 0.f, panText));
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tune_key", 1 }, "Key", cyfx::keyNames(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tune_scale", 1 }, "Scale", cyfx::scaleNames(), 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "slice_on", 1 }, "Slice Mode", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "slices", 1 }, "Slices", StringArray { "4 slices", "8 slices", "16 slices" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "evolve", 1 }, "Evolve", NormalisableRange<float> (0.f, 1.f), 0.f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "evolve_bars", 1 }, "Evolve Speed", StringArray { "4 bars", "8 bars", "16 bars", "32 bars" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "vary", 1 }, "Bar Variation", NormalisableRange<float> (0.f, 1.f), 0.f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "routing", 1 }, "Routing", StringArray { "Chain", "Parallel" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "filter", 1 }, "Filter", NormalisableRange<float> (-1.f, 1.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            if (std::abs (v) < 0.02f)
                return String ("Off");
            return v < 0 ? "LP " + String (roundToInt (-v * 100)) + "%" : "HP " + String (roundToInt (v * 100)) + "%"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "FX Mix", NormalisableRange<float> (0.f, 1.f), 1.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output", NormalisableRange<float> (-24.f, 12.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pan", 1 }, "Pan", NormalisableRange<float> (-1.f, 1.f), 0.f, panText));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Stereo Width", NormalisableRange<float> (0.f, 2.f), 1.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "morph", 1 }, "Morph A-B", NormalisableRange<float> (0.f, 1.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.02f ? String ("A") : v > 0.98f ? String ("B") : String (roundToInt (v * 100)) + "%"; })));
    for (int k = 0; k < numPads; ++k)
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "pad" + String (k + 1), 1 }, "Pad " + String (k + 1) + " " + padNames[k], false));
    for (int m = 1; m <= numMacros; ++m)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "macro" + String (m), 1 }, "Macro " + String (m), NormalisableRange<float> (0.f, 1.f), 0.f, pct));
    for (int k = 1; k <= 3; ++k)
    {
        String n (k);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lfo" + n + "_rate", 1 }, "LFO " + n + " Rate", lfoRates, 2));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfo" + n + "_depth", 1 }, "LFO " + n + " Depth", NormalisableRange<float> (0.f, 1.f), 0.f, pct));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lfo" + n + "_target", 1 }, "LFO " + n + " Target", lfoTargets, 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lfo" + n + "_shape", 1 }, "LFO " + n + " Shape", lfoShapes, 0));
    }
    // page 1 (8 knobs): macros + morph + filter + mix + evolve   page 2: performance
    return l.build ({ "macro1", "macro2", "macro3", "macro4", "morph", "filter", "mix", "evolve",
                      "loop", "vary", "pan", "width", "out", "pitch", "loopmix", "slice_on",
                      "pad1", "pad2", "pad3", "pad4", "pad5", "pad6", "pad7", "pad8" });
}

CyborgProcessor::CyborgProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "CYBORG", createLayout())
{
    for (auto& slot : fx)
        for (int t = 1; t < cyfx::numTypes; ++t) slot[(size_t) t] = cyfx::create (t);
    padFx = { std::make_unique<cyfx::Stutter>(), std::make_unique<cyfx::Stutter>(), std::make_unique<cyfx::TapeStopOnce>(), std::make_unique<cyfx::Reverse>(),
              std::make_unique<cyfx::TranceGate>(), std::make_unique<cyfx::Freeze>(), std::make_unique<cyfx::Sweep>(), std::make_unique<cyfx::Bitcrush>() };

    for (auto* p : getParameters()) allParams.add (dynamic_cast<juce::RangedAudioParameter*> (p));
    jassert (allParams.size() < (int) macroOffset.size());
    pLoop = bind ("loop"); pBars = bind ("bars"); pPitch = bind ("pitch"); pFlip = bind ("flip");
    pLoopMix = bind ("loopmix"); pLoopVol = bind ("loopvol"); pSync = bind ("sync");
    pRouting = bind ("routing"); pFilter = bind ("filter"); pMix = bind ("mix"); pOut = bind ("out");
    pKey = bind ("tune_key"); pScale = bind ("tune_scale");
    pSliceOn = bind ("slice_on"); pSlices = bind ("slices"); pEvolve = bind ("evolve"); pEvolveBars = bind ("evolve_bars"); pVary = bind ("vary");
    pPan = bind ("pan"); pWidth = bind ("width"); pMorph = bind ("morph");
    for (int k = 0; k < numPads; ++k) pPad[(size_t) k] = bind ("pad" + juce::String (k + 1));
    for (int m = 0; m < numMacros; ++m) pMacro[(size_t) m] = bind ("macro" + juce::String (m + 1));
    for (int s = 0; s < numSlots; ++s)
        sp[(size_t) s] = { bind (slotId (s, "type")), bind (slotId (s, "on")), bind (slotId (s, "amt")), bind (slotId (s, "chr")),
                           bind (slotId (s, "mix")), bind (slotId (s, "solo")), bind (slotId (s, "seq")), bind (slotId (s, "pan")) };
    for (int k = 0; k < 3; ++k)
    {
        const juce::String key ("lfo" + juce::String (k + 1));
        lp[(size_t) k] = { bind (key + "_rate"), bind (key + "_depth"), bind (key + "_target"), bind (key + "_shape") };
    }
    for (auto& c : ccMap) c = -1;
    for (int k = 0; k < numPads; ++k) padNote[(size_t) k] = padFirstNote + k;
    resetExtras();
    newVariation();
    startTimerHz (30);
}

void CyborgProcessor::balance (float* L, float* R, int n, float pan)
{
    if (std::abs (pan) < 0.005f) return;
    const float gl = pan > 0 ? 1.0f - pan : 1.0f, gr = pan < 0 ? 1.0f + pan : 1.0f;
    // the side being turned down folds a little into the other, so hard pans don't just lose half the sound
    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = R[i];
        L[i] = l * gl + (pan < 0 ? r * -pan * 0.5f : 0.0f);
        R[i] = r * gr + (pan > 0 ? l * pan * 0.5f : 0.0f);
    }
}

void CyborgProcessor::pollMorph()
{
    if (detectStatus.load() == 1 && ! detectArmed.load() && detectPos.load() >= (int) detectBuf.size() && ! detectBuf.empty())
        finishKeyDetect (detectBuf.data(), (int) detectBuf.size(), sr);
    const float m = pMorph.raw->load();
    if (std::abs (m - lastMorph) < 1.0e-4f) return;
    lastMorph = m;
    applyMorph (m);
}

CyborgProcessor::Prm CyborgProcessor::bind (const juce::String& id)
{
    Prm x; x.raw = apvts.getRawParameterValue (id); x.p = apvts.getParameter (id); x.idx = indexOf (id);
    jassert (x.raw != nullptr && x.p != nullptr && x.idx >= 0);
    return x;
}

int CyborgProcessor::indexOf (const juce::String& id) const
{
    for (int i = 0; i < allParams.size(); ++i) if (allParams[i]->getParameterID() == id) return i;
    return -1;
}

float CyborgProcessor::val (const Prm& x) const
{
    const float raw = x.raw->load(), off = macroOffset[(size_t) x.idx];
    if (off == 0.0f) return raw;
    return x.p->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, x.p->convertTo0to1 (raw) + off));
}

void CyborgProcessor::resetExtras()
{
    for (auto& row : steps) for (auto& st : row) st = 1.0f;
    for (auto& l : links) { l.param = -1; l.macro = 0; l.depth = 0; }   // (MIDI mappings are controller setup: presets don't clear them)
}

bool CyborgProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || in.isDisabled();
}

void CyborgProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    looper.prepare (sampleRate);
    for (auto& slot : fx) for (auto& f : slot) if (f) f->prepare (sampleRate);
    for (auto& f : padFx) f->prepare (sampleRate);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    filter.prepare (spec); filter.reset();
    for (auto* b : { &dryBuf, &wetBuf, &tmpBuf, &workBuf, &slotIn }) b->setSize (2, juce::jmax (samplesPerBlock, 64));
    recBuf.setSize (2, (int) (sampleRate * 60)); recLen = 0;
    detectBuf.assign ((size_t) (sampleRate * 8), 0.0f); detectPos = 0;
    outGain.reset (sampleRate, 0.05); mixSm.reset (sampleRate, 0.05);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut.raw->load()));
    mixSm.setCurrentAndTargetValue (pMix.raw->load());
    lastLoopState = false; seqGain.fill (1.0f); padLevel.fill (0.0f);
    pushSampleToLooper();
    prepared = true;
}

void CyborgProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const auto t0 = juce::Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    if (n == 0 || ! prepared || buffer.getNumChannels() == 0) return;
    if (workBuf.getNumSamples() < n) for (auto* b : { &dryBuf, &wetBuf, &tmpBuf, &workBuf, &slotIn }) b->setSize (2, n, false, false, true);

    // ---- MIDI: pads on notes C1..G1, MIDI-learned CCs ----
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int qs = quickMapStage.load();
        if (qs >= 0 && learnTarget.load() < 0)
        {   // QUICK MAP: knobs, then pads, then the slice key
            if (qs < 8 && m.isController() && m.getControllerNumber() != quickLastCC)
            {
                const int idx = indexOf (quickMapKnobs[qs]), cc = m.getControllerNumber();
                for (auto& c : ccMap) if (c.load() == idx) c = -1;
                ccMap[(size_t) cc] = idx; quickLastCC = cc; quickMapStage = qs + 1;
            }
            else if (qs >= 8 && qs < 16 && m.isNoteOn())
            {
                for (auto& pn : padNote) if (pn.load() == m.getNoteNumber()) pn = -1;   // one note per pad
                padNote[(size_t) (qs - 8)] = m.getNoteNumber(); quickMapStage = qs + 1;
            }
            else if (qs == 16 && m.isNoteOn()) { sliceBase = m.getNoteNumber(); quickMapStage = -1; }
            continue;
        }
        if (m.isNoteOnOrOff())
        {
            for (int k = 0; k < numPads; ++k) if (padNote[(size_t) k].load() == m.getNoteNumber()) midiHeld[(size_t) k] = m.isNoteOn();
            const int sl = m.getNoteNumber() - sliceBase.load();
            if (juce::isPositiveAndBelow (sl, cyborg::Looper::maxSlices))
            {
                if (m.isNoteOn()) { looper.trigPos = 0; looper.trigSlice = sl; }
                else if (looper.trigSlice.load() == sl) looper.trigSlice = -1;
            }
        }
        else if (m.isController())
        {
            const int cc = m.getControllerNumber();
            if (const int learn = learnTarget.exchange (-1); learn >= 0)
            {
                for (auto& c : ccMap) if (c.load() == learn) c = -1;
                ccMap[(size_t) cc] = learn;
            }
            if (const int idx = ccMap[(size_t) cc].load(); idx >= 0)
                allParams[idx]->setValueNotifyingHost ((float) m.getControllerValue() / 127.0f);
        }
    }
    midi.clear();

    // ---- macros -> parameter offsets ----
    macroOffset.fill (0.0f);
    for (auto& l : links)
        if (const int idx = l.param.load(); idx >= 0)
            macroOffset[(size_t) idx] += pMacro[(size_t) juce::jlimit (0, numMacros - 1, l.macro.load())].raw->load() * l.depth.load();

    juce::AudioBuffer<float> work (workBuf.getArrayOfWritePointers(), 2, n);
    if (getTotalNumInputChannels() > 0) { work.copyFrom (0, 0, buffer, 0, 0, n); work.copyFrom (1, 0, buffer, buffer.getNumChannels() > 1 ? 1 : 0, 0, n); }
    else work.clear();

    double bpm = 120.0, ppq = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    bpm = juce::jlimit (40.0, 300.0, bpm);
    const double beatPos = ppq >= 0 ? ppq : seqPos / 4.0;

    // ---- key detection: record 8 s of input ----
    if (detectArmed.load())
    {
        int pos = detectPos.load(); const int room = juce::jmin (n, (int) detectBuf.size() - pos);
        for (int i = 0; i < room; ++i) detectBuf[(size_t) (pos + i)] = 0.5f * (work.getSample (0, i) + work.getSample (1, i));
        pos += juce::jmax (0, room); detectPos = pos;
        detectProgress = (float) pos / (float) juce::jmax (1, (int) detectBuf.size());
        if (pos >= (int) detectBuf.size()) detectArmed = false;   // the message thread analyses it
    }

    // ---- EVOLVE: every slot slowly drifts to new settings over 4-32 bars ----
    if (const float depth = val (pEvolve); depth > 0.001f)
    {
        const double period = 4.0 * (double) (4 << (int) pEvolveBars.raw->load());   // beats
        const long long c = (long long) std::floor (beatPos / period);
        if (c != evoCycle) { evoFrom = evoCycle < 0 ? decltype (evoFrom) {} : evoTo; for (auto& v : evoTo) v = audioRnd.nextFloat() * 2.0f - 1.0f; evoCycle = c; }
        const float fr = (float) ((beatPos - (double) c * period) / period), w = fr * fr * (3.0f - 2.0f * fr);
        evolvePhase = fr;
        auto ev = [&] (int k) { return (evoFrom[(size_t) k] + (evoTo[(size_t) k] - evoFrom[(size_t) k]) * w) * depth; };
        for (int s = 0; s < numSlots; ++s)
            if ((int) sp[(size_t) s].type.raw->load() > 0)
            {
                macroOffset[(size_t) sp[(size_t) s].amt.idx] += ev (s * 3) * 0.35f;
                macroOffset[(size_t) sp[(size_t) s].chr.idx] += ev (s * 3 + 1) * 0.45f;
                macroOffset[(size_t) sp[(size_t) s].pan.idx] += ev (s * 3 + 2) * 0.35f;
            }
        macroOffset[(size_t) pFilter.idx] += ev (evoN - 1) * 0.12f;
    }

    // ---- per-bar VARIATION: bars 2-4 of every 4 get their own twist (played by the pad effects) ----
    {
        const int bar = (int) (((long long) std::floor (beatPos / 4.0)) % 4 + 4) % 4;
        const int step = juce::jlimit (0, 15, (int) ((beatPos - 4.0 * std::floor (beatPos / 4.0)) * 4.0));
        currentBar = bar;
        varHeld.fill (false);
        const float vary = val (pVary);
        const auto& v = varPlan[(size_t) bar];
        if (vary > 0.001f && v.pad.load() >= 0 && v.rank.load() < vary && step >= v.start.load() && step < v.start.load() + v.len.load())
            varHeld[(size_t) v.pad.load()] = true;
    }

    // ---- envelope follower (input level) ----
    {
        const float lvl = juce::jmax (work.getMagnitude (0, 0, n), work.getMagnitude (1, 0, n));
        follower += (lvl > follower ? 0.6f : 0.08f) * (lvl - follower);
    }

    // ---- LFOs ----
    float mod[13] {};
    for (int k = 0; k < 3; ++k)
    {
        const auto& L = lp[(size_t) k];
        const int target = (int) L.target.raw->load();
        const float depth = val (L.depth);
        const double periodSec = lfoBeats[(int) L.rate.raw->load()] * 60.0 / bpm;
        const double prev = lfoPhase[k];
        lfoPhase[k] = ppq >= 0 ? std::fmod (ppq * 60.0 / bpm / periodSec, 1.0) : std::fmod (lfoPhase[k] + n / (sr * periodSec), 1.0);
        if (lfoPhase[k] < prev) lfoHold[k] = audioRnd.nextFloat() * 2.0f - 1.0f;
        const float ph = (float) lfoPhase[k];
        float v = 0;
        switch ((int) L.shape.raw->load())
        {
            case 1:  v = 1.0f - 4.0f * std::abs (ph - 0.5f); break;
            case 2:  v = 2.0f * ph - 1.0f; break;
            case 3:  v = 1.0f - 2.0f * ph; break;
            case 4:  v = ph < 0.5f ? 1.0f : -1.0f; break;
            case 5:  v = lfoHold[k]; break;
            case 6:  v = juce::jlimit (0.0f, 1.0f, follower * 2.0f); break;
            default: v = std::sin (2.0f * cyfx::kPi * ph); break;
        }
        lfoView[k] = target > 0 ? v * depth : 0.0f;
        if (target > 0) mod[target] += v * depth;
    }

    // ---- Looper / sample ----
    const bool loopOn = pLoop.raw->load() > 0.5f;
    if (loopOn && ! lastLoopState) looper.trigger (bpm, (int) std::pow (2, (int) pBars.raw->load()));
    if (! loopOn && lastLoopState) looper.release();
    lastLoopState = loopOn; looping = loopOn;

    looper.sliceOn = pSliceOn.raw->load() > 0.5f;
    looper.numSlices = 4 << (int) pSlices.raw->load();
    looper.rateMultiplier = 1.0;
    if (looper.hasSample() && pSync.raw->load() > 0.5f)
    {
        const double barSamples = 4.0 * 60.0 / bpm * sr, bars = (double) looper.sampleLength() / barSamples;
        double target = 1; for (double b : { 1.0, 2.0, 4.0, 8.0, 16.0 }) if (std::abs (std::log2 (bars / b)) < std::abs (std::log2 (bars / target))) target = b;
        looper.rateMultiplier = bars / target;
    }
    looper.process (work, juce::jlimit (-12.f, 12.f, val (pPitch) + mod[10] * 12.f), pFlip.raw->load() > 0.5f, val (pLoopMix), val (pLoopVol));
    for (int ch = 0; ch < 2; ++ch) dryBuf.copyFrom (ch, 0, work, ch, 0, n);

    // ---- FX rack, in 64-sample chunks so the step sequencer is tight ----
    const bool parallel = pRouting.raw->load() > 0.5f;
    int types[numSlots]; bool use[numSlots]; float amt[numSlots], chr[numSlots], smix[numSlots], span[numSlots]; bool seqOn[numSlots];
    bool anySolo = false; int active = 0;
    for (int s = 0; s < numSlots; ++s) anySolo |= sp[(size_t) s].solo.raw->load() > 0.5f;
    for (int s = 0; s < numSlots; ++s)
    {
        const auto& P = sp[(size_t) s];
        types[s] = (int) P.type.raw->load();
        if (types[s] != lastType[s]) { if (auto& f = fx[(size_t) s][(size_t) types[s]]) f->reset(); lastType[s] = types[s]; }
        use[s] = types[s] > 0 && P.on.raw->load() > 0.5f && (! anySolo || P.solo.raw->load() > 0.5f);
        amt[s] = juce::jlimit (0.f, 1.f, val (P.amt) + mod[s + 2] * 0.5f);
        chr[s] = val (P.chr); smix[s] = val (P.mix); span[s] = val (P.pan); seqOn[s] = P.seq.raw->load() > 0.5f;
        if (use[s]) ++active;
    }
    {   // Hard Tune + Talkbox follow the song's KEY and SCALE
        const int key = (int) pKey.raw->load(), scale = (int) pScale.raw->load();
        for (int s = 0; s < numSlots; ++s) if (types[s] > 0) fx[(size_t) s][(size_t) types[s]]->setTuning (key, scale);
    }
    const double stepsPerSample = bpm / 60.0 * 4.0 / sr;   // 16th notes
    if (ppq >= 0) seqPos = ppq * 4.0;
    if (parallel) wetBuf.clear();
    for (int off = 0; off < n; off += 64)
    {
        const int len = juce::jmin (64, n - off);
        const int step = (int) std::floor (seqPos) % numSteps;
        currentStep = step;
        seqPos += stepsPerSample * len;
        if (active == 0) continue;
        for (int s = 0; s < numSlots; ++s)
        {
            const float target = seqOn[s] ? steps[(size_t) s][(size_t) step].load() : 1.0f;
            seqGain[(size_t) s] += 0.45f * (target - seqGain[(size_t) s]);
            if (! use[s]) continue;
            auto* f = fx[(size_t) s][(size_t) types[s]].get();
            const float a = amt[s] * seqGain[(size_t) s], m = smix[s];
            if (parallel)
            {
                for (int ch = 0; ch < 2; ++ch) tmpBuf.copyFrom (ch, off, dryBuf, ch, off, len);
                f->process (tmpBuf.getWritePointer (0, off), tmpBuf.getWritePointer (1, off), len, a, chr[s], bpm);
                balance (tmpBuf.getWritePointer (0, off), tmpBuf.getWritePointer (1, off), len, span[s]);
                const float g = 1.0f / std::sqrt ((float) active);
                for (int ch = 0; ch < 2; ++ch)
                {
                    wetBuf.addFrom (ch, off, tmpBuf, ch, off, len, g * m);
                    wetBuf.addFrom (ch, off, dryBuf, ch, off, len, g * (1.0f - m));
                }
            }
            else if (m >= 0.999f)
            {
                f->process (work.getWritePointer (0, off), work.getWritePointer (1, off), len, a, chr[s], bpm);
                balance (work.getWritePointer (0, off), work.getWritePointer (1, off), len, span[s]);
            }
            else
            {
                for (int ch = 0; ch < 2; ++ch) slotIn.copyFrom (ch, off, work, ch, off, len);
                f->process (work.getWritePointer (0, off), work.getWritePointer (1, off), len, a, chr[s], bpm);
                balance (work.getWritePointer (0, off), work.getWritePointer (1, off), len, span[s]);
                for (int ch = 0; ch < 2; ++ch) { work.applyGain (ch, off, len, m); work.addFrom (ch, off, slotIn, ch, off, len, 1.0f - m); }
            }
        }
    }
    if (parallel && active > 0) for (int ch = 0; ch < 2; ++ch) work.copyFrom (ch, 0, wetBuf, ch, 0, n);

    // ---- performance pads (after the rack, so they grab everything) ----
    for (int pd = 0; pd < numPads; ++pd)
    {
        const bool held = padHeld[(size_t) pd].load() || midiHeld[(size_t) pd] || pPad[(size_t) pd].raw->load() > 0.5f || varHeld[(size_t) pd];
        if (held && ! wasHeld[(size_t) pd]) padFx[(size_t) pd]->reset();
        wasHeld[(size_t) pd] = held;
        float& lv = padLevel[(size_t) pd];
        const float target = held ? 1.0f : 0.0f;
        lv += (target - lv) * juce::jmin (1.0f, (float) n / (float) (sr * 0.01));
        if (lv < 0.001f) lv = 0;
        // pads always listen (at zero amount when idle) so Freeze, Stutter and Reverse have the moment before you press
        padFx[(size_t) pd]->process (work.getWritePointer (0), work.getWritePointer (1), n, padAmt[pd] * lv, padChr[pd], bpm);
        padLevelView[(size_t) pd] = lv;
    }

    // ---- Filter ----
    const float fv = juce::jlimit (-1.f, 1.f, val (pFilter) + mod[1]);
    if (std::abs (fv) > 0.02f)
    {
        if (fv < 0) { filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);  filter.setCutoffFrequency (20000.f * std::pow (0.01f, -fv)); }
        else        { filter.setType (juce::dsp::StateVariableTPTFilterType::highpass); filter.setCutoffFrequency (20.f * std::pow (250.f, fv)); }
        filter.setResonance (0.9f);
        juce::dsp::AudioBlock<float> blk (work);
        filter.process (juce::dsp::ProcessContextReplacing<float> (blk));
    }

    // ---- Mix, soft limiter, output ----
    mixSm.setTargetValue (juce::jlimit (0.f, 1.f, val (pMix) + mod[11] * 0.5f));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (val (pOut)));
    const float width = val (pWidth), pan = juce::jlimit (-1.0f, 1.0f, val (pPan) + mod[12]);
    const float gl = pan > 0 ? 1.0f - pan : 1.0f, gr = pan < 0 ? 1.0f + pan : 1.0f;
    for (int i = 0; i < n; ++i)
    {
        const float m = mixSm.getNextValue(), g = outGain.getNextValue();
        float s[2];
        for (int ch = 0; ch < 2; ++ch) s[ch] = (dryBuf.getSample (ch, i) * (1.0f - m) + work.getSample (ch, i) * m) * g;
        const float mid = 0.5f * (s[0] + s[1]), side = 0.5f * (s[0] - s[1]) * width;     // stereo width (mid/side)
        s[0] = mid + side; s[1] = mid - side;
        const float l = s[0], r = s[1];                                                    // pan / balance
        s[0] = l * gl + (pan < 0 ? r * -pan * 0.5f : 0.0f);
        s[1] = r * gr + (pan > 0 ? l * pan * 0.5f : 0.0f);
        for (int ch = 0; ch < 2; ++ch)
        {
            float v = std::isfinite (s[ch]) ? s[ch] : 0.0f;
            const float a = std::abs (v);
            if (a > 0.8f) v = std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), v);
            work.setSample (ch, i, v);
        }
    }
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) buffer.copyFrom (ch, 0, work, juce::jmin (ch, 1), 0, n);

    // ---- recorder ----
    if (recording.load())
    {
        const int pos = recLen.load(), room = juce::jmin (n, recBuf.getNumSamples() - pos);
        if (room > 0) { for (int ch = 0; ch < 2; ++ch) recBuf.copyFrom (ch, pos, work, ch, 0, room); recLen = pos + room; }
    }

    // ---- visual taps ----
    int w = scopeWrite.load(); float pkL = 0, pkR = 0, sqL = 0, sqR = 0;
    for (int i = 0; i < n; ++i)
    {
        const float l = work.getSample (0, i), r = work.getSample (1, i);
        scope[(size_t) w] = 0.5f * (l + r); w = (w + 1) % scopeSize;
        pkL = juce::jmax (pkL, std::abs (l)); pkR = juce::jmax (pkR, std::abs (r)); sqL += l * l; sqR += r * r;
    }
    scopeWrite.store (w);
    auto atomicMax = [] (std::atomic<float>& a, float v) { float cur = a.load(); while (v > cur && ! a.compare_exchange_weak (cur, v)) {} };
    atomicMax (peakL, pkL); atomicMax (peakR, pkR);
    atomicMax (rmsL, std::sqrt (sqL / (float) n)); atomicMax (rmsR, std::sqrt (sqR / (float) n));

    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    cpuLoad = 0.9f * cpuLoad.load() + 0.1f * (float) (used / (n / sr));
}

// ---------- samples ----------
bool CyborgProcessor::loadSample (const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 64) return false;
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 55));
    juce::AudioBuffer<float> b (2, len);
    reader->read (&b, 0, len, 0, true, true);
    if (reader->numChannels == 1) b.copyFrom (1, 0, b, 0, 0, len);
    const float pk = b.getMagnitude (0, len);
    if (pk > 0.0001f) b.applyGain (juce::jmin (4.0f, 0.89f / pk));
    sampleOriginal = std::move (b); sampleOriginalRate = reader->sampleRate;
    sampleName = file.getFileNameWithoutExtension();
    apvts.state.setProperty ("samplePath", file.getFullPathName(), nullptr);
    if (prepared) pushSampleToLooper();
    return true;
}

void CyborgProcessor::pushSampleToLooper()
{
    if (sampleOriginal.getNumSamples() == 0) return;
    const double ratio = sampleOriginalRate / sr;
    const int outLen = (int) (sampleOriginal.getNumSamples() / ratio);
    juce::AudioBuffer<float> rs (2, outLen);
    for (int ch = 0; ch < 2; ++ch)
    {
        juce::LagrangeInterpolator interp;
        interp.process (ratio, sampleOriginal.getReadPointer (ch), rs.getWritePointer (ch), outLen);
    }
    forceLoopOff();
    looper.setSample (rs);
}

void CyborgProcessor::ejectSample()
{
    forceLoopOff();
    looper.clearSample();
    sampleOriginal.setSize (2, 0); sampleName = {};
    apvts.state.removeProperty ("samplePath", nullptr);
}

// ---------- recorder ----------
void CyborgProcessor::startRecording() { recLen = 0; recording = true; }

juce::File CyborgProcessor::stopRecordingAndExport()
{
    recording = false;
    juce::Thread::sleep (30);   // let the last audio block finish writing
    const int len = recLen.load();
    if (len < 64) return {};
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("CYBORG Exports");
    folder.createDirectory();
    auto f = folder.getChildFile ("CYBORG_" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S") + ".wav");
    juce::WavAudioFormat wav;
    if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
        {
            os.release();
            w->writeFromAudioSampleBuffer (recBuf, 0, len);
            return f;
        }
    return {};
}

// ---------- key detection ----------
void CyborgProcessor::startKeyDetect()
{
    std::vector<float> mono;
    if (looper.copyLoop (mono) > (int) (sr * 1.5) && (looper.isActive() || looper.hasSample()))
    {
        finishKeyDetect (mono.data(), (int) mono.size(), looper.getSampleRate());   // analyse the loop/sample right away
        return;
    }
    detectPos = 0; detectProgress = 0; detectStatus = 1; detectArmed = true;          // otherwise listen to 8 s of input
    detectMessage = "Listening: play your chords or melody...";
}

void CyborgProcessor::finishKeyDetect (const float* mono, int n, double rate)
{
    float pk = 0; for (int i = 0; i < n; ++i) pk = juce::jmax (pk, std::abs (mono[i]));
    if (pk < 0.003f) { detectStatus = 3; detectMessage = "Didn't hear anything: play something and press DETECT again"; return; }
    const auto r = cyfx::detectKey (mono, n, rate);
    auto set = [this] (const juce::String& id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("tune_key", (float) r.key); set ("tune_scale", r.minor ? 2.0f : 1.0f);
    detectStatus = r.confidence > 0.25f ? 2 : 3;
    detectMessage = "Key found: " + cyfx::keyNames()[r.key] + (r.minor ? " Minor" : " Major")
                  + (r.confidence > 0.25f ? "" : " (not sure: check by ear, or use the relative major/minor)");
}

// ---------- slices ----------
void CyborgProcessor::remixSlices()
{
    juce::Random rnd;
    const int ns = 4 << (int) pSlices.raw->load();
    looper.order[0] = 0;   // keep the downbeat
    for (int i = 1; i < cyborg::Looper::maxSlices; ++i)
    {
        int src = i % ns;
        const float r = rnd.nextFloat();
        if (r < 0.55f) src = rnd.nextInt (ns);
        else if (r < 0.75f) src = looper.order[(size_t) (i - 1)].load() & 0xFF;     // repeat the previous slice (stutter)
        const bool rev = rnd.nextFloat() < 0.15f;
        looper.order[(size_t) i] = src | (rev ? cyborg::Looper::reverseFlag : 0);
    }
    writeSliceOrder();
}
void CyborgProcessor::resetSlices() { looper.resetOrder(); writeSliceOrder(); }
juce::String CyborgProcessor::sliceLabel (int step) const
{
    const int o = looper.order[(size_t) step].load();
    return juce::String ((o & 0xFF) + 1) + ((o & cyborg::Looper::reverseFlag) ? "R" : "");
}
void CyborgProcessor::writeSliceOrder()
{
    juce::StringArray a; for (auto& o : looper.order) a.add (juce::String (o.load()));
    apvts.state.setProperty ("sliceorder", a.joinIntoString (","), nullptr);
}
void CyborgProcessor::readSliceOrder()
{
    juce::StringArray a; a.addTokens (apvts.state.getProperty ("sliceorder", "").toString(), ",", {});
    if (a.size() == cyborg::Looper::maxSlices) for (int i = 0; i < a.size(); ++i) looper.order[(size_t) i] = a[i].getIntValue();
    else looper.resetOrder();
}

// ---------- per-bar variation ----------
void CyborgProcessor::newVariation()
{
    struct Twist { int pad, start, len; bool lastBarOnly; };
    static const Twist twists[] { { 1, 12, 4, false }, { 0, 8, 8, false }, { 3, 8, 8, false }, { 4, 8, 8, false },
                                  { 5, 12, 4, false }, { 7, 4, 4, false }, { 2, 12, 4, true }, { 6, 0, 16, true } };
    juce::Random rnd;
    float ranks[3] { 0.15f, 0.45f, 0.75f };
    for (int i = 2; i > 0; --i) std::swap (ranks[i], ranks[rnd.nextInt (i + 1)]);
    varPlan[0].pad = -1; varPlan[0].rank = 1.0f;     // bar 1 is always "home"
    for (int bar = 1; bar < 4; ++bar)
    {
        Twist t;
        do { t = twists[rnd.nextInt (8)]; } while (t.lastBarOnly && bar != 3);
        varPlan[(size_t) bar].pad = t.pad; varPlan[(size_t) bar].start = t.start; varPlan[(size_t) bar].len = t.len;
        varPlan[(size_t) bar].rank = ranks[bar - 1];
    }
    writeVariation();
}
juce::String CyborgProcessor::variationLabel (int bar) const
{
    const auto& v = varPlan[(size_t) bar];
    if (v.pad.load() < 0) return "HOME";
    const juce::String when = v.len.load() >= 16 ? "whole bar" : v.start.load() == 12 ? "last beat" : v.start.load() == 8 ? "2nd half" : "beat " + juce::String (v.start.load() / 4 + 1);
    return padNames[v.pad.load()].upToFirstOccurrenceOf (" ", false, false) + juce::String (v.pad.load() == 0 ? " 1/8" : v.pad.load() == 1 ? " 1/16" : v.pad.load() == 2 ? " STOP" : v.pad.load() == 6 ? " UP" : "") + " (" + when + ")";
}
void CyborgProcessor::writeVariation()
{
    juce::StringArray a; for (auto& v : varPlan) a.add (juce::String (v.pad.load()) + ":" + juce::String (v.start.load()) + ":" + juce::String (v.len.load()) + ":" + juce::String (v.rank.load(), 3));
    apvts.state.setProperty ("varplan", a.joinIntoString (";"), nullptr);
}
void CyborgProcessor::readVariation()
{
    juce::StringArray a; a.addTokens (apvts.state.getProperty ("varplan", "").toString(), ";", {});
    if (a.size() != 4) return;
    for (int i = 0; i < 4; ++i)
    {
        juce::StringArray t; t.addTokens (a[i], ":", {});
        if (t.size() == 4) { varPlan[(size_t) i].pad = t[0].getIntValue(); varPlan[(size_t) i].start = t[1].getIntValue(); varPlan[(size_t) i].len = t[2].getIntValue(); varPlan[(size_t) i].rank = t[3].getFloatValue(); }
    }
}

// ---------- MIDI learn ----------
void CyborgProcessor::startMidiLearn (const juce::String& id) { learnTarget = indexOf (id); }
void CyborgProcessor::clearMidi (const juce::String& id) { const int idx = indexOf (id); for (auto& c : ccMap) if (c.load() == idx) c = -1; }
int CyborgProcessor::ccFor (const juce::String& id) const
{
    const int idx = indexOf (id);
    for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c].load() == idx) return c;
    return -1;
}

// ---------- macros ----------
void CyborgProcessor::assignMacro (int macro, const juce::String& id, float depth)
{
    const int idx = indexOf (id); if (idx < 0) return;
    for (auto& l : links) if (l.param.load() == idx && l.macro.load() == macro) { l.depth = depth; return; }
    for (auto& l : links) if (l.param.load() < 0) { l.macro = macro; l.depth = depth; l.param = idx; return; }
}
void CyborgProcessor::clearMacroLinks (const juce::String& id) { const int idx = indexOf (id); for (auto& l : links) if (l.param.load() == idx) l.param = -1; }
juce::StringArray CyborgProcessor::macroTargets (int macro) const
{
    juce::StringArray out;
    for (auto& l : links) if (l.param.load() >= 0 && l.macro.load() == macro) out.add (allParams[l.param.load()]->getName (40));
    return out;
}
int CyborgProcessor::macroFor (const juce::String& id) const
{
    const int idx = indexOf (id);
    for (auto& l : links) if (l.param.load() == idx) return l.macro.load();
    return -1;
}

// ---------- randomize ----------
void CyborgProcessor::randomizeRack()
{
    juce::Random rnd;
    auto set = [this] (const juce::String& id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    const int count = 3 + rnd.nextInt (3);
    for (int s = 0; s < numSlots; ++s)
    {
        set (slotId (s, "type"), s < count ? (float) (1 + rnd.nextInt (25)) : 0.0f);
        set (slotId (s, "on"), 1.0f); set (slotId (s, "solo"), 0.0f);
        set (slotId (s, "amt"), 0.25f + 0.55f * rnd.nextFloat());
        set (slotId (s, "chr"), rnd.nextFloat());
        set (slotId (s, "mix"), rnd.nextFloat() < 0.7f ? 1.0f : 0.5f + 0.5f * rnd.nextFloat());
        const bool seq = s < count && rnd.nextFloat() < 0.3f;
        set (slotId (s, "seq"), seq ? 1.0f : 0.0f);
        for (int k = 0; k < numSteps; ++k) setStep (s, k, seq ? (rnd.nextFloat() < 0.55f ? 1.0f : 0.0f) : 1.0f);
    }
    set ("routing", rnd.nextFloat() < 0.25f ? 1.0f : 0.0f);
    set ("filter", rnd.nextFloat() < 0.4f ? (rnd.nextFloat() - 0.5f) * 0.6f : 0.0f);
    set ("lfo1_target", (float) (rnd.nextFloat() < 0.6f ? 2 + rnd.nextInt (count) : 1));
    set ("lfo1_depth", 0.2f + 0.5f * rnd.nextFloat());
    set ("lfo1_rate", (float) rnd.nextInt (7));
    set ("lfo1_shape", (float) rnd.nextInt (6));
}

// ---------- slot reorder ----------
void CyborgProcessor::swapSlots (int a, int b)
{
    if (! juce::isPositiveAndBelow (a, numSlots) || ! juce::isPositiveAndBelow (b, numSlots) || a == b) return;
    for (auto* what : { "type", "on", "amt", "chr", "mix", "solo", "seq", "pan" })
    {
        auto* pa = apvts.getParameter (slotId (a, what)); auto* pb = apvts.getParameter (slotId (b, what));
        const float va = pa->getValue(), vb = pb->getValue();
        pa->setValueNotifyingHost (vb); pb->setValueNotifyingHost (va);
    }
    for (int k = 0; k < numSteps; ++k)
    {
        const float t = steps[(size_t) a][(size_t) k].load();
        steps[(size_t) a][(size_t) k] = steps[(size_t) b][(size_t) k].load(); steps[(size_t) b][(size_t) k] = t;
    }
}

// ---------- A/B snapshots + morph ----------
juce::StringArray CyborgProcessor::morphIds()
{
    juce::StringArray ids { "loopmix", "loopvol", "pitch", "filter", "mix", "out", "routing" };
    ids.add ("pan"); ids.add ("width");
    for (int s = 0; s < numSlots; ++s) for (auto* w : { "type", "on", "amt", "chr", "mix", "seq", "pan" }) ids.add (slotId (s, w));
    for (int k = 1; k <= 3; ++k) for (auto* w : { "_rate", "_depth", "_target", "_shape" }) ids.add ("lfo" + juce::String (k) + w);
    return ids;
}

void CyborgProcessor::storeSnapshot (int which)
{
    juce::StringArray vals;
    for (auto& id : morphIds()) vals.add (juce::String (apvts.getParameter (id)->getValue(), 5));
    apvts.state.setProperty (which == 0 ? "snapA" : "snapB", vals.joinIntoString (","), nullptr);
}

bool CyborgProcessor::hasSnapshot (int which) const { return apvts.state.getProperty (which == 0 ? "snapA" : "snapB", "").toString().isNotEmpty(); }

void CyborgProcessor::applyMorph (float m)
{
    if (! hasSnapshot (0) || ! hasSnapshot (1)) return;
    juce::StringArray a, b;
    a.addTokens (apvts.state.getProperty ("snapA").toString(), ",", {});
    b.addTokens (apvts.state.getProperty ("snapB").toString(), ",", {});
    const auto ids = morphIds();
    if (a.size() != ids.size() || b.size() != ids.size()) return;
    for (int i = 0; i < ids.size(); ++i)
    {
        auto* prm = apvts.getParameter (ids[i]);
        const float va = a[i].getFloatValue(), vb = b[i].getFloatValue();
        const bool stepped = dynamic_cast<juce::AudioParameterChoice*> (prm) != nullptr || dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr;
        const float v = stepped ? (m < 0.5f ? va : vb) : va + (vb - va) * m;
        if (std::abs (prm->getValue() - v) > 1.0e-5f) prm->setValueNotifyingHost (v);
    }
}

// ---------- state: steps, MIDI map and macro links travel with the project ----------
void CyborgProcessor::writeExtrasToState()
{
    juce::StringArray st, mm, mc;
    for (auto& row : steps) for (auto& v : row) st.add (juce::String (v.load(), 2));
    for (int c = 0; c < 128; ++c) if (const int idx = ccMap[(size_t) c].load(); idx >= 0) mm.add (juce::String (c) + ":" + allParams[idx]->getParameterID());
    for (auto& l : links) if (const int idx = l.param.load(); idx >= 0)
        mc.add (juce::String (l.macro.load()) + ":" + allParams[idx]->getParameterID() + ":" + juce::String (l.depth.load(), 3));
    apvts.state.setProperty ("steps", st.joinIntoString (","), nullptr);
    apvts.state.setProperty ("midimap", mm.joinIntoString (";"), nullptr);
    apvts.state.setProperty ("macromap", mc.joinIntoString (";"), nullptr);
    writeSliceOrder(); writeVariation();
    juce::StringArray pn; for (auto& n : padNote) pn.add (juce::String (n.load()));
    apvts.state.setProperty ("padnotes", pn.joinIntoString (","), nullptr);
    apvts.state.setProperty ("slicebase", sliceBase.load(), nullptr);
}

void CyborgProcessor::readExtrasFromState (bool includeController)
{
    resetExtras();
    if (includeController)
    {
        for (auto& c : ccMap) c = -1;
        juce::StringArray pn; pn.addTokens (apvts.state.getProperty ("padnotes", "").toString(), ",", {});
        if (pn.size() == numPads) for (int k = 0; k < numPads; ++k) padNote[(size_t) k] = pn[k].getIntValue();
        sliceBase = (int) apvts.state.getProperty ("slicebase", 60);
    }
    juce::StringArray st; st.addTokens (apvts.state.getProperty ("steps", "").toString(), ",", {});
    if (st.size() == numSlots * numSteps)
        for (int i = 0; i < st.size(); ++i) steps[(size_t) (i / numSteps)][(size_t) (i % numSteps)] = st[i].getFloatValue();
    juce::StringArray mm; if (includeController) mm.addTokens (apvts.state.getProperty ("midimap", "").toString(), ";", {});
    for (auto& e : mm) { const int c = e.upToFirstOccurrenceOf (":", false, false).getIntValue(), idx = indexOf (e.fromFirstOccurrenceOf (":", false, false));
                         if (juce::isPositiveAndBelow (c, 128) && idx >= 0) ccMap[(size_t) c] = idx; }
    juce::StringArray mc; mc.addTokens (apvts.state.getProperty ("macromap", "").toString(), ";", {});
    for (auto& e : mc) { juce::StringArray t; t.addTokens (e, ":", {}); if (t.size() == 3) assignMacro (t[0].getIntValue(), t[1], t[2].getFloatValue()); }
    readSliceOrder(); readVariation();
}

void CyborgProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    writeExtrasToState();
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void CyborgProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            readExtrasFromState();
            forceLoopOff();
            lastMorph = pMorph.raw->load();
            const juce::File f (apvts.state.getProperty ("samplePath", "").toString());
            if (f.existsAsFile()) loadSample (f);
            undoManager.clearUndoHistory();
        }
}

void CyborgProcessor::forceLoopOff()
{
    if (auto* l = apvts.getParameter ("loop")) l->setValueNotifyingHost (0.0f);
}

// ---------- presets ----------
struct Slot { int type; float amt, chr; };
struct FactoryPreset { const char* name; const char* tag; std::vector<Slot> slots; std::vector<std::pair<const char*, float>> extra; const char* seq = nullptr; int seqSlot = 0; };
static const std::vector<FactoryPreset>& factory()
{
    // types: 1 Grain 2 Echo 3 Space 4 Vinyl 5 Reverse 6 Drive 7 Chorus 8 Flanger 9 Phaser 10 AutoPan 11 Tremolo 12 Pitch
    // 13 Harmonizer 14 FreqShift 15 Gate 16 Stutter 17 TapeStop 18 Bitcrush 19 RingMod 20 Comb 21 Shimmer 22 Freeze 23 Widener 24 Multiband 25 Formant
    static const std::vector<FactoryPreset> f {
        { "Init", "Init", {}, {} },
        { "Lo-Fi Memories",     "Lo-Fi",   { { 4, .7f, .6f }, { 7, .3f, .3f }, { 3, .35f, .5f } }, { { "filter", -.35f } } },
        { "Chord Halo",         "Space",   { { 13, .6f, .1f }, { 21, .55f, .6f }, { 23, .5f, .4f } }, {} },
        { "Neo-Soul Keys",      "Lo-Fi",   { { 9, .4f, .25f }, { 7, .35f, .3f }, { 6, .25f, .4f }, { 3, .3f, .4f } }, {} },
        { "Trance Gate Pad",    "Rhythm",  { { 15, .8f, .0f }, { 2, .35f, .5f }, { 3, .4f, .6f } }, { { "filter", .15f } } },
        { "Cyborg Glitch",      "Glitch",  { { 1, .7f, .7f }, { 16, .5f, .4f }, { 18, .4f, .5f }, { 5, .4f, .3f } },
                                           { { "lfo1_target", 2 }, { "lfo1_depth", .6f }, { "lfo1_rate", 5 } } },
        { "Backwards Dreams",   "Space",   { { 5, .8f, .5f }, { 21, .5f, .7f }, { 2, .35f, .75f } }, {} },
        { "Underwater Melody",  "Texture", { { 25, .6f, .6f }, { 8, .45f, .2f }, { 3, .45f, .7f } }, { { "filter", -.4f } } },
        { "Tape Stop Drop",     "Glitch",  { { 17, .9f, .4f }, { 4, .45f, .5f } }, {} },
        { "Metal Bells",        "Texture", { { 19, .45f, .55f }, { 20, .4f, .6f }, { 3, .45f, .6f } }, {} },
        { "Frozen Choir",       "Space",   { { 22, .7f, .6f }, { 25, .5f, .2f }, { 21, .5f, .8f } }, {} },
        { "808 Crusher",        "Lo-Fi",   { { 6, .65f, .3f }, { 24, .5f, .3f } }, { { "filter", -.15f } } },
        { "Octave Down Loop",   "Pitch",   { { 12, .7f, .0f }, { 4, .4f, .5f }, { 3, .3f, .5f } }, {} },
        { "Spiral Phaser",      "Texture", { { 9, .7f, .6f }, { 10, .6f, .6f }, { 2, .3f, .25f } }, { { "lfo1_target", 1 }, { "lfo1_depth", .4f }, { "lfo1_rate", 1 } } },
        { "Parallel Chaos",     "Glitch",  { { 1, .7f, .5f }, { 2, .6f, .5f }, { 16, .6f, .3f }, { 6, .6f, .6f } }, { { "routing", 1 } } },
        { "Alien Transmission", "Pitch",   { { 14, .6f, .7f }, { 18, .3f, .6f }, { 2, .4f, .5f } }, {} },
        { "Wide OTT Shine",     "Texture", { { 24, .6f, .6f }, { 23, .6f, .4f }, { 3, .2f, .4f } }, {} },
        { "Step Chopper",       "Rhythm",  { { 16, .9f, .3f }, { 3, .3f, .5f } }, { { "slot1_seq", 1 } }, "x...x.x...x.xx.." },
        { "Dub Throws",         "Rhythm",  { { 2, .9f, .5f }, { 4, .35f, .4f } }, { { "slot1_seq", 1 } }, "....x.......x..x" },
        { "Pumping Space",      "Rhythm",  { { 3, .8f, .7f }, { 23, .4f, .3f } }, { { "lfo1_target", 2 }, { "lfo1_depth", .8f }, { "lfo1_shape", 6 } } },
        { "Harmonic Steps",     "Pitch",   { { 13, .8f, .5f }, { 2, .3f, .25f } }, { { "slot1_seq", 1 } }, "x.x.x.xx.x.x.x.x" },

        // ===== GENRE PACKS =====
        // Pitch CHARACTER: -12 = 0.0, -7 = .21, -5 = .29, -4 = .33, -3 = .375, -2 = .42, +5 = .71, +7 = .79, +12 = 1.0
        // Formant VOWEL: A 0, E .25, I .5, O .75, U 1.  Echo TIME: .1 = 1/16, .25 = 1/8, .5 = dotted 1/8, .7 = 1/4
        // ---- Drill (UK + NY) ----
        { "Drill: Dark Choir",          "Drill", { { 12, .9f, .29f }, { 25, .55f, .75f }, { 21, .45f, .7f }, { 4, .25f, .4f } }, { { "filter", -.2f } } },
        { "Drill: Eerie Bells",         "Drill", { { 13, .45f, .3f }, { 19, .18f, .7f }, { 2, .4f, .5f }, { 3, .5f, .8f }, { 23, .4f, .4f } }, {} },
        { "Drill: Slowed Piano",        "Drill", { { 12, .6f, 0.0f }, { 4, .35f, .45f }, { 3, .45f, .7f } }, { { "filter", -.25f } } },
        { "Drill: Reverse Strings Intro","Drill", { { 5, .8f, .9f }, { 21, .5f, .6f }, { 3, .4f, .7f }, { 23, .5f, .5f } }, {} },
        { "Drill: Haunted Pad",         "Drill", { { 22, .6f, .6f }, { 25, .4f, 1.0f }, { 3, .6f, .9f } }, { { "filter", -.3f } } },
        { "Drill: Tape Stop Outro",     "Drill", { { 17, .85f, .6f }, { 4, .4f, .5f }, { 3, .3f, .6f } }, {} },
        { "NY Drill: Chopped Choir",    "Drill", { { 25, .4f, 0.0f }, { 16, .8f, .3f }, { 3, .4f, .6f }, { 6, .2f, .5f } }, { { "slot2_seq", 1 } }, "x..x..x...x.x...", 1 },
        { "NY Drill: Sped-Up Sample",   "Drill", { { 12, 1.0f, .71f }, { 25, .25f, .25f }, { 16, .6f, .3f }, { 3, .3f, .5f } }, { { "slot3_seq", 1 } }, "x.....x...x.....", 2 },
        // ---- Trap / Rage ----
        { "Trap: Dark Keys",            "Trap", { { 13, .4f, .3f }, { 3, .45f, .6f }, { 2, .3f, .7f } }, { { "filter", -.15f } } },
        { "Trap: Flute Bounce",         "Trap", { { 7, .3f, .3f }, { 2, .35f, .25f }, { 23, .5f, .4f }, { 24, .3f, .5f } }, {} },
        { "Trap: Atlanta Bells",        "Trap", { { 13, .4f, 0.0f }, { 2, .3f, .25f }, { 3, .4f, .6f }, { 23, .4f, .4f } }, {} },
        { "Rage: Supersaw Glow",        "Trap", { { 6, .45f, .8f }, { 7, .5f, .4f }, { 23, .7f, .5f }, { 24, .5f, .6f }, { 3, .25f, .5f } }, {} },
        // ---- West Coast ----
        { "West Coast: G-Funk Glide",   "West Coast", { { 9, .35f, .15f }, { 7, .4f, .25f }, { 6, .2f, .3f }, { 3, .3f, .5f } },
                                                      { { "lfo1_target", 1 }, { "lfo1_depth", .25f }, { "lfo1_rate", 1 } } },
        { "West Coast: Talkbox Lead",   "West Coast", { { 25, .75f, .4f }, { 7, .3f, .3f }, { 6, .25f, .5f }, { 2, .2f, .5f } },
                                                      { { "lfo1_target", 2 }, { "lfo1_depth", .35f }, { "lfo1_rate", 4 } } },
        { "West Coast: Sunset Keys",    "West Coast", { { 10, .4f, .3f }, { 9, .3f, .2f }, { 7, .3f, .3f }, { 3, .35f, .5f } }, {} },
        // ---- NY (boom bap / soul) ----
        { "NY: Dusty Boom Bap",         "NY", { { 4, .7f, .7f }, { 18, .35f, .2f }, { 24, .35f, .3f } }, { { "filter", -.3f } } },
        { "NY: Jazz Loop Chop",         "NY", { { 4, .45f, .5f }, { 16, .7f, .4f }, { 6, .3f, .4f }, { 3, .2f, .4f } }, { { "slot2_seq", 1 } }, "....x.......x...", 1 },
        { "NY: Chipmunk Soul",          "NY", { { 12, 1.0f, .71f }, { 4, .4f, .5f }, { 6, .25f, .5f }, { 3, .2f, .4f } }, {} },
        // ---- South ----
        { "South: Chopped & Screwed",   "South", { { 12, 1.0f, .33f }, { 16, .5f, .6f }, { 2, .3f, .7f }, { 3, .3f, .6f } }, { { "slot2_seq", 1 } }, "........x.......", 1 },
        { "South: Memphis Haze",        "South", { { 18, .4f, .5f }, { 4, .6f, .7f }, { 6, .35f, .3f }, { 3, .4f, .6f } }, { { "filter", -.35f } } },
        { "South: Church Organ Trap",   "South", { { 7, .35f, .2f }, { 13, .35f, .1f }, { 3, .55f, .85f } }, { { "filter", -.1f } } },
        // ---- Afrobeats / Amapiano ----
        { "Afrobeats: Sunny Guitar",    "Afrobeats", { { 7, .45f, .3f }, { 10, .3f, .75f }, { 2, .3f, .25f }, { 3, .35f, .35f } }, {} },
        { "Afrobeats: Island Pluck",    "Afrobeats", { { 11, .25f, .6f }, { 9, .2f, .3f }, { 2, .3f, .5f }, { 23, .4f, .4f } }, {} },
        { "Afrobeats: Lagos Night",     "Afrobeats", { { 25, .25f, 0.0f }, { 7, .3f, .3f }, { 3, .4f, .6f } }, { { "filter", -.1f } } },
        { "Amapiano: Log Drum Space",   "Amapiano", { { 6, .3f, .3f }, { 2, .35f, .25f }, { 3, .5f, .7f }, { 24, .3f, .4f } }, {} },
        { "Amapiano: Jazzy Keys",       "Amapiano", { { 9, .2f, .2f }, { 7, .3f, .3f }, { 2, .35f, .5f }, { 3, .45f, .6f } }, {} },
        // ---- R&B ----
        { "R&B: Silk Pad",              "R&B", { { 7, .45f, .25f }, { 21, .4f, .5f }, { 23, .5f, .4f } }, { { "filter", -.2f } } },
        { "R&B: Late Night Keys",       "R&B", { { 11, .2f, .4f }, { 9, .2f, .2f }, { 3, .4f, .6f }, { 4, .15f, .3f } }, {} },
        // ---- Phonk ----
        { "Phonk: Cowbell Grit",        "Phonk", { { 6, .7f, .6f }, { 18, .35f, .5f }, { 24, .5f, .4f }, { 3, .25f, .4f } }, {} },
        { "Phonk: Drift Memphis",       "Phonk", { { 4, .5f, .6f }, { 12, .9f, .42f }, { 18, .35f, .45f }, { 3, .35f, .5f } }, { { "filter", -.2f } } },
        // ---- Jersey Club ----
        { "Jersey Club: Bounce Chop",   "Jersey", { { 16, .8f, .3f }, { 2, .2f, .25f }, { 24, .4f, .5f } }, { { "slot1_seq", 1 } }, "x..x..x.x..x..x." },
        { "Jersey Club: Pitched Vox",   "Jersey", { { 12, 1.0f, .79f }, { 25, .3f, .5f }, { 16, .7f, .2f } }, { { "slot3_seq", 1 } }, "x.x.x...x.x.x...", 2 },
        // ---- Latin / Reggaeton ----
        { "Reggaeton: Dembow Gate",     "Latin", { { 15, .7f, .4f }, { 7, .3f, .3f }, { 2, .25f, .25f }, { 3, .3f, .4f } }, {} },
        { "Latin: Tropical Guitar",     "Latin", { { 7, .4f, .35f }, { 10, .35f, .6f }, { 3, .35f, .4f } }, {} },

        // ---- v3.5 showcase: EVOLVE, VARY, SLICE ----
        { "Living Loop",                "Texture", { { 3, .3f, .6f }, { 7, .3f, .3f }, { 2, .25f, .5f }, { 23, .3f, .4f } }, { { "evolve", .6f }, { "evolve_bars", 1 }, { "vary", .5f } } },
        { "Slice Chop Machine",         "Glitch",  { { 16, .3f, .4f }, { 4, .3f, .5f }, { 3, .2f, .4f } }, { { "slice_on", 1 }, { "slices", 1 }, { "vary", .35f } } },
        { "Drill: Evolving Pad",        "Drill",   { { 21, .5f, .7f }, { 25, .3f, .75f }, { 3, .5f, .85f } }, { { "evolve", .8f }, { "evolve_bars", 2 }, { "filter", -.2f } } },

        // ---- Vocals: 26 Vocal EQ, 27 Compressor, 28 De-Esser, 29 Hard Tune, 30 Talkbox. Set KEY + SCALE for the tune / talkbox presets ----
        { "Vocal: Clean Chain",          "Vocals", { { 26, .6f, .55f }, { 27, .5f, .45f }, { 28, .5f, .5f }, { 3, .18f, .45f } }, {} },
        { "Vocal: Robot Hard Tune",      "Vocals", { { 29, 1.0f, 0.0f }, { 26, .5f, .65f }, { 27, .55f, .5f }, { 2, .2f, .25f }, { 3, .25f, .5f } }, {} },
        { "Vocal: Trap Tune",            "Vocals", { { 29, .95f, .06f }, { 28, .45f, .5f }, { 26, .55f, .7f }, { 27, .6f, .55f }, { 2, .25f, .5f }, { 3, .3f, .55f }, { 23, .3f, .4f } }, {} },
        { "Vocal: Trap Tune + Harmony",  "Vocals", { { 29, 1.0f, .04f }, { 13, .3f, .3f }, { 26, .5f, .65f }, { 27, .55f, .5f }, { 3, .35f, .6f } }, {} },
        { "Vocal: Natural Tune",         "Vocals", { { 29, .8f, .45f }, { 26, .5f, .55f }, { 27, .45f, .4f }, { 28, .4f, .5f }, { 3, .2f, .45f } }, {} },
        { "Vocal: Talkbox Funk",         "Vocals", { { 30, .9f, .45f }, { 7, .25f, .3f }, { 27, .45f, .5f }, { 3, .2f, .4f } }, {} },
        { "Vocal: Talkbox Bright Lead",  "Vocals", { { 30, .95f, .85f }, { 6, .2f, .7f }, { 2, .2f, .25f }, { 3, .25f, .5f } }, {} },
        { "Vocal: Echo Throws",          "Vocals", { { 26, .5f, .6f }, { 27, .5f, .5f }, { 2, .45f, .5f }, { 3, .3f, .6f } }, { { "slot3_mix", .6f } } },
        { "Vocal: Radio Voice",          "Vocals", { { 27, .7f, .7f }, { 6, .35f, .55f }, { 26, .8f, .9f } }, { { "filter", .35f } } },
        { "Vocal: Wide Hook",            "Vocals", { { 26, .5f, .65f }, { 27, .55f, .5f }, { 7, .3f, .25f }, { 23, .7f, .45f }, { 3, .35f, .6f } }, {} },
        { "Vocal: Haunted Double",       "Vocals", { { 13, .3f, 0.0f }, { 25, .25f, .75f }, { 21, .45f, .7f }, { 27, .4f, .4f } }, {} },
        { "Vocal: Chipmunk Chop",        "Vocals", { { 12, 1.0f, .79f }, { 16, .7f, .3f }, { 27, .5f, .6f } }, { { "slot2_seq", 1 } }, "x.x...x.x.x...x.", 1 },
    };
    return f;
}

juce::Array<CyborgProcessor::PresetInfo> CyborgProcessor::factoryPresets()
{
    juce::Array<PresetInfo> a; for (auto& f : factory()) a.add ({ f.name, f.tag }); return a;
}
juce::StringArray CyborgProcessor::factoryPresetNames() { juce::StringArray s; for (auto& f : factory()) s.add (f.name); return s; }

void CyborgProcessor::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) factory().size())) return;
    for (auto* r : allParams)
        if (! juce::StringArray { "loop", "morph", "tune_key", "tune_scale" }.contains (r->getParameterID())) r->setValueNotifyingHost (r->getDefaultValue());   // key/scale belong to your song
    resetExtras();
    lastMorph = pMorph.raw->load();   // keep A/B snapshots so you can morph between two presets
    auto set = [this] (const juce::String& id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    const auto& fp = factory()[(size_t) index];
    for (int s = 0; s < (int) fp.slots.size(); ++s)
    {
        set (slotId (s, "type"), (float) fp.slots[(size_t) s].type);
        set (slotId (s, "amt"), fp.slots[(size_t) s].amt);
        set (slotId (s, "chr"), fp.slots[(size_t) s].chr);
    }
    for (auto& [id, v] : fp.extra) set (id, v);
    // level-match the genre presets so switching presets doesn't jump in volume
    static const std::vector<std::pair<const char*, float>> trims {
        { "Drill: Dark Choir", 7.0f }, { "Drill: Haunted Pad", 4.0f }, { "Drill: Slowed Piano", 2.0f }, { "West Coast: Talkbox Lead", 3.0f },
        { "NY: Dusty Boom Bap", 3.0f }, { "Jersey Club: Pitched Vox", 5.0f }, { "Jersey Club: Bounce Chop", 2.0f }, { "Phonk: Drift Memphis", 2.0f },
        { "Afrobeats: Island Pluck", 2.0f }, { "Trap: Flute Bounce", 1.5f }, { "Phonk: Cowbell Grit", -6.0f }, { "Rage: Supersaw Glow", -3.0f },
        { "Amapiano: Log Drum Space", -3.0f }, { "South: Memphis Haze", -3.0f }, { "NY: Jazz Loop Chop", -1.5f }, { "West Coast: G-Funk Glide", -1.5f } };
    for (auto& [n, db] : trims) if (juce::String (fp.name) == n) set ("out", db);
    if (fp.seq != nullptr) for (int k = 0; k < numSteps; ++k) setStep (fp.seqSlot, k, fp.seq[k] == 'x' ? 1.0f : 0.0f);

    // every factory preset comes with useful macros: 1 = filter, 2 = intensity, 3 = character, 4 = motion
    assignMacro (0, "filter", -0.45f);
    for (int s = 0; s < juce::jmax (1, (int) fp.slots.size()); ++s) { assignMacro (1, slotId (s, "amt"), 0.5f); assignMacro (2, slotId (s, "chr"), 0.45f); }
    assignMacro (3, "lfo1_depth", 0.6f);
    if (fp.extra.empty() || std::none_of (fp.extra.begin(), fp.extra.end(), [] (auto& e) { return juce::String (e.first) == "lfo1_target"; }))
        set ("lfo1_target", 1);   // so MACRO 4 has something to move
    undoManager.clearUndoHistory();
}

juce::File CyborgProcessor::userPresetFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("CYBORG Presets");
    f.createDirectory(); return f;
}

bool CyborgProcessor::saveUserPreset (const juce::String& name)
{
    writeExtrasToState();
    if (auto xml = apvts.copyState().createXml())
        return xml->writeTo (userPresetFolder().getChildFile (juce::File::createLegalFileName (name) + ".cyborg"));
    return false;
}

bool CyborgProcessor::loadUserPreset (const juce::File& file)
{
    if (auto xml = juce::XmlDocument::parse (file))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml)); readExtrasFromState (false); forceLoopOff();   // keep your controller setup
            lastMorph = pMorph.raw->load();
            undoManager.clearUndoHistory();
            return true;
        }
    return false;
}

juce::AudioProcessorEditor* CyborgProcessor::createEditor() { return new CyborgEditor (*this); }
#if ! CYBORG_STATION && ! CYBORG_TITAN
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CyborgProcessor(); }
#endif
