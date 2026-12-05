#include "TitanProcessor.h"
#include "TitanEditor.h"

TitanProcessor::TitanProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CyborgTitan", Params::createLayout())
{
    for (int l = 0; l < Params::numLayers; ++l)
        engines[(size_t) l] = std::make_unique<TitanEngine> (apvts, Params::layerPrefix (l));
    for (auto& c : ccMap) c = -1;
    for (auto& c : ccPending) c = -1.0f;
    // TITAN's own sound already has reverb/delay; the rack starts empty and clean
    fx.loadFactoryPreset (0);
    for (int s = 0; s < CyborgProcessor::numSlots; ++s)
        if (auto* t = fx.apvts.getParameter (CyborgProcessor::slotId (s, "type"))) t->setValueNotifyingHost (0.0f);
    loadPresetIntoLayer (0, 0);
    startTimerHz (30);
}

bool TitanProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void TitanProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    for (auto& e : engines) e->prepare (sampleRate, samplesPerBlock);
    fx.setPlayConfigDetails (2, 2, sampleRate, samplesPerBlock);
    fx.prepareToPlay (sampleRate, samplesPerBlock);
    fxBuf.setSize (2, samplesPerBlock);
    keyboardState.reset();
    masterGain.reset (sampleRate, 0.05);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (rawValue ("master_vol"), -35.9f));
}

void TitanProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (fxBuf.getNumSamples() < n) fxBuf.setSize (2, n, false, false, true);
    fxBuf.clear();

    double bpm = fallbackBpm;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto hostBpm = pos->getBpm()) bpm = *hostBpm;

    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // MIDI learn + capture
    const bool cap = capturing.load();
    const double base = capSample.load();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController())
        {
            const int cc = m.getControllerNumber();
            if (const int t = learnTarget.load(); t >= 0) { for (auto& c : ccMap) if (c.load() == cc) c = -1; ccMap[(size_t) t] = cc; learnTarget = -1; }
            for (int t = 0; t < 5; ++t) if (ccMap[(size_t) t].load() == cc) ccPending[(size_t) t] = (float) m.getControllerValue() / 127.0f;
        }
        if (cap && (m.isNoteOn() || m.isNoteOff()))
        {
            int s1, n1, s2, n2; capFifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) { capBuf[(size_t) s1] = { base + meta.samplePosition, m.getNoteNumber(), m.getFloatVelocity(), m.isNoteOn() }; capFifo.finishedWrite (1); }
        }
    }
    if (cap) capSample = base + n;

    juce::AudioBuffer<float> view (fxBuf.getArrayOfWritePointers(), 2, n);
    for (auto& e : engines) e->process (view, midi, bpm);

    if (rawValue ("fx_on") > 0.5f)
    {
        fx.setPlayHead (getPlayHead());
        juce::MidiBuffer none;
        fx.processBlock (view, none);
    }

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (rawValue ("master_vol"), -35.9f));
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float pl = 0, pr = 0;
    for (int i = 0; i < n; ++i)
    {
        const float g = masterGain.getNextValue();
        float l = view.getSample (0, i) * g, r = view.getSample (1, i) * g;
        if (! std::isfinite (l)) l = 0;
        if (! std::isfinite (r)) r = 0;
        l = std::tanh (l); r = std::tanh (r);
        if (R) { L[i] = l; R[i] = r; } else L[i] = 0.5f * (l + r);
        pl = juce::jmax (pl, std::abs (l)); pr = juce::jmax (pr, std::abs (r));
        peakAcc = juce::jmax (peakAcc, std::abs (l), std::abs (r));
        if (++peakN >= 256)
        {
            const int w = peakWrite.load (std::memory_order_relaxed);
            peakRing[(size_t) (w % peakSize)].store (peakAcc, std::memory_order_relaxed);
            peakWrite.store (w + 1, std::memory_order_release);
            peakAcc = 0; peakN = 0;
        }
    }
    meterL = juce::jmax (pl, meterL.load() * 0.9f); meterR = juce::jmax (pr, meterR.load() * 0.9f);
    if (cap) capBpm = bpm;
}

// ---------------- message-thread housekeeping ----------------
void TitanProcessor::timerCallback()
{
    for (int t = 0; t < 5; ++t)
        if (const float v = ccPending[(size_t) t].exchange (-1.0f); v >= 0.0f)
            if (auto* p = apvts.getParameter (learnParam (t))) p->setValueNotifyingHost (v);
    pushMacros();
    if (capturing.load()) drainCapture();
}

void TitanProcessor::pushMacros()
{
    for (int i = 0; i < 4; ++i)
    {
        const float v = rawValue ("g_" + Params::macroIds()[i]);
        if (std::abs (v - lastMacro[(size_t) i]) < 1.0e-4f) continue;
        lastMacro[(size_t) i] = v;
        for (int l = 0; l < Params::numLayers; ++l) setParam (Params::layerPrefix (l) + Params::macroIds()[i], v);
    }
}

void TitanProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (realValue));
}

// ---------------- presets ----------------
int TitanProcessor::getNumPrograms() { return (int) getFactoryPresets().size(); }

const juce::String TitanProcessor::getProgramName (int index)
{
    const auto& p = getFactoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? p[(size_t) index].category + " - " + p[(size_t) index].name : juce::String();
}

void TitanProcessor::loadPresetIntoLayer (int presetIndex, int layer)
{
    const auto& presets = getFactoryPresets();
    if (! juce::isPositiveAndBelow (presetIndex, (int) presets.size()) || ! juce::isPositiveAndBelow (layer, Params::numLayers)) return;
    const auto& p = presets[(size_t) presetIndex];
    if (p.isMulti) { setCurrentProgram (presetIndex); return; }
    const auto prefix = Params::layerPrefix (layer);
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            const auto id = rp->getParameterID();
            if (id.startsWith (prefix) && ! Params::isMixerParam (id.substring (prefix.length())))
                rp->setValueNotifyingHost (rp->getDefaultValue());
        }
    for (const auto& [id, value] : p.values) setParam (prefix + id, value);
    setParam (prefix + "on", 1.0f);
    layerPreset[(size_t) layer] = presetIndex;
    currentProgram = presetIndex;
    currentMulti = -1;
    // the global macro knobs show this sound's macro settings
    if (layer == selectedLayer.load())
        for (int i = 0; i < 4; ++i)
        {
            const float v = rawValue (prefix + Params::macroIds()[i]);
            lastMacro[(size_t) i] = v; setParam ("g_" + Params::macroIds()[i], v);
        }
}

void TitanProcessor::setCurrentProgram (int index)
{
    const auto& presets = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;
    const auto& p = presets[(size_t) index];
    if (! p.isMulti) { loadPresetIntoLayer (index, selectedLayer.load()); return; }
    for (int l = 0; l < Params::numLayers; ++l)
    {
        const auto prefix = Params::layerPrefix (l);
        const auto& lp = p.layers[(size_t) l];
        if (lp.preset >= 0)
        {
            loadPresetIntoLayer (lp.preset, l);
            setParam (prefix + "vol", lp.vol); setParam (prefix + "pan", lp.pan); setParam (prefix + "transpose", (float) lp.transpose);
        }
        else { setParam (prefix + "on", 0.0f); layerPreset[(size_t) l] = -1; }
    }
    currentProgram = index;
    currentMulti = index;
}

// ---------------- MIDI capture ----------------
void TitanProcessor::startCapture()
{
    capFifo.reset(); captured.clear(); capSample = 0; capturedCount = 0;
    capturing = true;
}

void TitanProcessor::drainCapture()
{
    int s1, n1, s2, n2;
    const int ready = capFifo.getNumReady();
    capFifo.prepareToRead (ready, s1, n1, s2, n2);
    auto add = [this] (const NoteEv& e)
    {
        const double beats = e.sample / sr * capBpm / 60.0;
        captured.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, juce::jlimit (0.01f, 1.0f, e.vel)) : juce::MidiMessage::noteOff (1, e.note), beats * 960.0);
        if (e.on) ++capturedCount;
    };
    for (int i = 0; i < n1; ++i) add (capBuf[(size_t) (s1 + i)]);
    for (int i = 0; i < n2; ++i) add (capBuf[(size_t) (s2 + i)]);
    capFifo.finishedRead (n1 + n2);
}

juce::File TitanProcessor::stopCapture()
{
    capturing = false;
    drainCapture();
    if (captured.getNumEvents() == 0) return {};
    // start the clip at the first note, rounded down to the beat
    const double first = std::floor (captured.getStartTime() / 960.0) * 960.0;
    captured.addTimeToMessages (-first);
    // close any notes still held
    const double end = captured.getEndTime() + 240.0;
    std::array<bool, 128> on {};
    for (auto* e : captured) { auto& m = e->message; if (m.isNoteOn()) on[(size_t) m.getNoteNumber()] = true; else if (m.isNoteOff()) on[(size_t) m.getNoteNumber()] = false; }
    for (int k = 0; k < 128; ++k) if (on[(size_t) k]) captured.addEvent (juce::MidiMessage::noteOff (1, k), end);
    captured.sort(); captured.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (960);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / juce::jmax (20.0, capBpm))), 0);
    meta.addEvent (juce::MidiMessage::textMetaEvent (3, "CYBORG TITAN"), 0);
    mf.addTrack (meta); mf.addTrack (captured);
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("CYBORG Exports");
    folder.createDirectory();
    const auto f = folder.getNonexistentChildFile ("TITAN_take", ".mid");
    if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream())) { mf.writeTo (*os); return f; }
    return {};
}

// ---------------- state ----------------
void TitanProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("multi", currentMulti, nullptr);
    state.setProperty ("layer", selectedLayer.load(), nullptr);
    for (int l = 0; l < Params::numLayers; ++l) state.setProperty ("layerPreset" + juce::String (l), layerPreset[(size_t) l], nullptr);
    juce::StringArray cc; for (auto& c : ccMap) cc.add (juce::String (c.load()));
    state.setProperty ("ccMap", cc.joinIntoString (","), nullptr);
    juce::MemoryBlock fxState; fx.getStateInformation (fxState);
    state.setProperty ("cyborgfx", fxState.toBase64Encoding(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void TitanProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            currentMulti = tree.getProperty ("multi", -1);
            selectedLayer = juce::jlimit (0, 3, (int) tree.getProperty ("layer", 0));
            for (int l = 0; l < Params::numLayers; ++l) layerPreset[(size_t) l] = tree.getProperty ("layerPreset" + juce::String (l), l == 0 ? 0 : -1);
            const auto cc = juce::StringArray::fromTokens (tree.getProperty ("ccMap", "").toString(), ",", "");
            for (int t = 0; t < 5; ++t) ccMap[(size_t) t] = t < cc.size() ? cc[t].getIntValue() : -1;
            juce::MemoryBlock fxState;
            if (fxState.fromBase64Encoding (tree.getProperty ("cyborgfx", "").toString()) && fxState.getSize() > 0)
                fx.setStateInformation (fxState.getData(), (int) fxState.getSize());
            apvts.replaceState (tree);
            // push every saved value into its parameter (on/off switches holding an in-between value would otherwise be skipped)
            for (auto* param : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
                {
                    const auto child = tree.getChildWithProperty ("id", rp->getParameterID());
                    if (child.isValid() && child.hasProperty ("value"))
                        rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child.getProperty ("value")));
                }
            for (int i = 0; i < 4; ++i) lastMacro[(size_t) i] = rawValue ("g_" + Params::macroIds()[i]);
        }
}

juce::AudioProcessorEditor* TitanProcessor::createEditor() { return new TitanEditor (*this); }
#if CYBORG_TITAN
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TitanProcessor(); }
#endif
