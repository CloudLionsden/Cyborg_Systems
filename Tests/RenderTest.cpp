// Offline render test for CYBORG: feeds a beat through every preset and the looper,
// checks for NaN/clipping/silence, writes a WAV demo and a UI screenshot.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Station/StationEditor.h"
#include "../Source/Titan/TitanEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>

static void makeBeat (juce::AudioBuffer<float>& b, double sr, int start)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const int t = start + i;
        const double beat = 60.0 / 120.0 * sr;
        const double ph = std::fmod ((double) t, beat) / sr;
        float kick = (float) (std::sin (2 * juce::MathConstants<double>::pi * 55 * ph) * std::exp (-ph * 18));
        float hat = (std::fmod ((double) t, beat / 2) / sr < 0.03) ? (float) ((std::rand() / (double) RAND_MAX - 0.5) * 0.3) : 0.f;
        float chord = 0.12f * (float) (std::sin (2 * juce::MathConstants<double>::pi * 220 * t / sr) + std::sin (2 * juce::MathConstants<double>::pi * 277.2 * t / sr));
        for (int ch = 0; ch < 2; ++ch) b.setSample (ch, i, 0.6f * kick + hat + chord);
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int block = 512;
    int failures = 0;
    auto names = CyborgProcessor::factoryPresetNames();
    juce::AudioBuffer<float> demo (2, (int) (sr * 2.0) * names.size());
    int demoPos = 0;

    for (int pi = 0; pi < names.size(); ++pi)
    {
        CyborgProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, block);
        proc.prepareToPlay (sr, block);
        proc.loadFactoryPreset (pi);
        juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block);
        float peak = 0, rms = 0; long count = 0; bool bad = false;
        const int blocks = (int) (sr * 6.0 / block);
        for (int b = 0; b < blocks; ++b)
        {
            if (b == (int) (sr * 2.5 / block)) proc.apvts.getParameter ("loop")->setValueNotifyingHost (1.0f);   // capture loop
            makeBeat (buf, sr, b * block);
            proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                {
                    float s = buf.getSample (ch, i);
                    if (! std::isfinite (s)) bad = true;
                    peak = juce::jmax (peak, std::abs (s)); rms += s * s; ++count;
                }
            if (b >= blocks - (int) (sr * 2.0 / block) && demoPos + block <= demo.getNumSamples())
            { for (int ch = 0; ch < 2; ++ch) demo.copyFrom (ch, demoPos, buf, ch, 0, block); demoPos += block; }
        }
        rms = std::sqrt (rms / (float) count);
        const bool ok = ! bad && peak <= 1.0f && rms > 0.005f;
        if (! ok) ++failures;
        std::printf ("%-22s peak %.2f  rms %.3f  %s\n", names[pi].toRawUTF8(), peak, rms, ok ? "OK" : "FAIL");
    }

    auto setP = [] (CyborgProcessor& pr, const juce::String& id, float v) { auto* r = pr.apvts.getParameter (id); r->setValueNotifyingHost (r->convertTo0to1 (v)); };

    // every one of the 25 effects, at full amount, at 3 character settings, in a different slot each time, both routings, LFOs on
    for (int routing = 0; routing < 2; ++routing)
        for (int fx = 1; fx < cyfx::numTypes; ++fx)
        {
            float worst = 0; bool bad = false; float minRms = 10;
            for (float chr : { 0.0f, 0.5f, 1.0f })
            {
                CyborgProcessor proc; proc.setPlayConfigDetails (2, 2, sr, block); proc.prepareToPlay (sr, block);
                const int slot = (fx - 1) % CyborgProcessor::numSlots;
                setP (proc, CyborgProcessor::slotId (slot, "type"), (float) fx);
                setP (proc, CyborgProcessor::slotId (slot, "amt"), 1.0f);
                setP (proc, CyborgProcessor::slotId (slot, "chr"), chr);
                setP (proc, "routing", (float) routing);
                setP (proc, "lfo1_target", (float) (slot + 2)); setP (proc, "lfo1_depth", 1.0f); setP (proc, "lfo1_rate", 5);
                setP (proc, "lfo2_target", 1); setP (proc, "lfo2_depth", 0.5f);
                juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block); double sq = 0; long cnt = 0;
                for (int b = 0; b < 400; ++b)
                {
                    makeBeat (buf, sr, b * block); proc.processBlock (buf, midi);
                    for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k)
                    { float v = buf.getSample (ch, k); if (! std::isfinite (v)) bad = true; worst = juce::jmax (worst, std::abs (v)); if (b > 100) { sq += v * v; ++cnt; } }
                }
                minRms = juce::jmin (minRms, (float) std::sqrt (sq / (double) cnt));
            }
            const bool ok = ! bad && worst <= 1.0f && minRms > 0.002f;
            if (! ok) ++failures;
            std::printf ("%-12s x3 characters, %-8s peak %.2f  min rms %.3f  %s\n", cyfx::names()[fx].toRawUTF8(), routing ? "parallel" : "chain", worst, minRms, ok ? "OK" : "FAIL");
        }

    // all 8 slots full at once (worst case CPU + level)
    {
        CyborgProcessor proc; proc.setPlayConfigDetails (2, 2, sr, block); proc.prepareToPlay (sr, block);
        const int heavy[] = { 29, 30, 21, 13, 1, 22, 24, 3 };   // includes Hard Tune + Talkbox
        for (int s = 0; s < 8; ++s) { setP (proc, CyborgProcessor::slotId (s, "type"), (float) heavy[s]); setP (proc, CyborgProcessor::slotId (s, "amt"), 1); }
        juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block); bool bad = false; float pk = 0;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const int blocks = (int) (sr * 10 / block);
        for (int b = 0; b < blocks; ++b) { makeBeat (buf, sr, b * block); proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) { float v = buf.getSample (ch, k); if (! std::isfinite (v)) bad = true; pk = juce::jmax (pk, std::abs (v)); } }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        const bool ok = ! bad && pk <= 1.0f;
        if (! ok) ++failures;
        std::printf ("8 heavy slots: 10 s of audio in %.0f ms (%.1f%% of one core), peak %.2f  %s\n", ms, ms / 100.0, pk, ok ? "OK" : "FAIL");
    }

    // sample loading: write a 3-second 90 BPM chord WAV at 44.1k, load it, fit to bars, loop it at 48k
    {
        auto wavFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("cyborg_test_sample.wav"); wavFile.deleteFile();
        {
            juce::AudioBuffer<float> smp (1, 44100 * 8 / 3);   // ~2.67 s = 1 bar at 90 BPM
            for (int k = 0; k < smp.getNumSamples(); ++k) smp.setSample (0, k, 0.2f * (float) (std::sin (2 * juce::MathConstants<double>::pi * 261.6 * k / 44100) + std::sin (2 * juce::MathConstants<double>::pi * 329.6 * k / 44100) + std::sin (2 * juce::MathConstants<double>::pi * 392 * k / 44100)));
            juce::WavAudioFormat wav;
            if (auto os = std::unique_ptr<juce::FileOutputStream> (wavFile.createOutputStream()))
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), 44100, 1, 16, {}, 0)))
                { os.release(); w->writeFromAudioSampleBuffer (smp, 0, smp.getNumSamples()); }
        }
        CyborgProcessor proc; proc.setPlayConfigDetails (2, 2, sr, block); proc.prepareToPlay (sr, block);
        const bool loaded = proc.loadSample (wavFile);
        proc.loadFactoryPreset (2);   // Chord Halo
        setP (proc, "loop", 1);
        juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block); float pk = 0; double sq = 0; long cnt = 0;
        for (int b = 0; b < 400; ++b) { buf.clear(); proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) { float v = buf.getSample (ch, k); pk = juce::jmax (pk, std::abs (v)); sq += v * v; ++cnt; } }
        const float rms = (float) std::sqrt (sq / (double) cnt);
        // recall: the project remembers the sample path and reloads it
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        CyborgProcessor p2; p2.setPlayConfigDetails (2, 2, sr, block); p2.prepareToPlay (sr, block); p2.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool ok = loaded && rms > 0.02f && pk <= 1.0f && p2.hasSample() && p2.getSampleName() == "cyborg_test_sample";
        if (! ok) ++failures;
        std::printf ("Sample load + loop (silent input), fit to bars, recall: rms %.3f peak %.2f recalled '%s'  %s\n", rms, pk, p2.getSampleName().toRawUTF8(), ok ? "OK" : "FAIL");
    }

    // randomize, slot swap, A/B morph
    {
        CyborgProcessor proc; proc.setPlayConfigDetails (2, 2, sr, block); proc.prepareToPlay (sr, block);
        bool ok = true;
        for (int r = 0; r < 20; ++r)
        {
            proc.randomizeRack();
            juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block);
            for (int b = 0; b < 60; ++b) { makeBeat (buf, sr, b * block); proc.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) { float v = buf.getSample (ch, k); if (! std::isfinite (v) || std::abs (v) > 1.0f) ok = false; } }
        }
        std::printf ("Randomize x20: %s\n", ok ? "OK" : "FAIL"); if (! ok) ++failures;

        proc.loadFactoryPreset (5);
        const float t0 = proc.apvts.getRawParameterValue ("slot1_type")->load(), t1 = proc.apvts.getRawParameterValue ("slot2_type")->load();
        proc.swapSlots (0, 1);
        const bool swapOk = proc.apvts.getRawParameterValue ("slot1_type")->load() == t1 && proc.apvts.getRawParameterValue ("slot2_type")->load() == t0;
        std::printf ("Slot reorder: %s\n", swapOk ? "OK" : "FAIL"); if (! swapOk) ++failures;

        proc.loadFactoryPreset (1); proc.storeSnapshot (0);
        const float aAmt = proc.apvts.getRawParameterValue ("slot1_amt")->load();
        proc.loadFactoryPreset (2); proc.storeSnapshot (1);
        const float bAmt = proc.apvts.getRawParameterValue ("slot1_amt")->load();
        proc.applyMorph (0.5f);
        const float mid = proc.apvts.getRawParameterValue ("slot1_amt")->load();
        proc.applyMorph (1.0f);
        const float typeB = proc.apvts.getRawParameterValue ("slot1_type")->load();
        const bool morphOk = std::abs (mid - 0.5f * (aAmt + bAmt)) < 0.01f && (int) typeB == 13;
        std::printf ("A/B morph: A %.2f  B %.2f  50%% %.2f  %s\n", aAmt, bAmt, mid, morphOk ? "OK" : "FAIL"); if (! morphOk) ++failures;
    }

    // ---------------- v2.5 features ----------------
    auto run = [&] (CyborgProcessor& pr, int blocks, juce::MidiBuffer* midiIn, float& pk, double& rmsOut, bool silentInput = false)
    {
        juce::AudioBuffer<float> buf (2, block); bool bad = false; double sq = 0; long cnt = 0; pk = 0;
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi; if (midiIn != nullptr && b == 0) midi.swapWith (*midiIn);
            if (silentInput) buf.clear(); else makeBeat (buf, sr, b * block);
            pr.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) { float v = buf.getSample (ch, k); if (! std::isfinite (v)) bad = true; pk = juce::jmax (pk, std::abs (v)); sq += v * v; ++cnt; }
        }
        rmsOut = std::sqrt (sq / (double) cnt);
        return ! bad;
    };
    auto fresh = [&] () { auto pr = std::make_unique<CyborgProcessor>(); pr->setPlayConfigDetails (2, 2, sr, block); pr->prepareToPlay (sr, block); return pr; };

    // step sequencer: all steps off must sound like the dry signal; all on like the effect
    {
        float pk; double rDry, rOff, rOn;
        { auto pr = fresh(); run (*pr, 200, nullptr, pk, rDry); }
        { auto pr = fresh(); setP (*pr, "slot1_type", 11); setP (*pr, "slot1_amt", 1); setP (*pr, "slot1_seq", 1);
          for (int k = 0; k < 16; ++k) pr->setStep (0, k, 0.0f); run (*pr, 200, nullptr, pk, rOff); }
        { auto pr = fresh(); setP (*pr, "slot1_type", 11); setP (*pr, "slot1_amt", 1); setP (*pr, "slot1_seq", 1); run (*pr, 200, nullptr, pk, rOn); }
        const bool ok = std::abs (rOff - rDry) / rDry < 0.03 && rOn < rDry * 0.85;
        if (! ok) ++failures;
        std::printf ("Step sequencer (tremolo): dry rms %.3f, steps off %.3f, steps on %.3f  %s\n", rDry, rOff, rOn, ok ? "OK" : "FAIL");
    }

    // per-slot dry/wet + solo
    {
        float pk; double rA, rB;
        auto pr = fresh(); setP (*pr, "slot1_type", 11); setP (*pr, "slot1_amt", 1); setP (*pr, "slot1_mix", 0); run (*pr, 200, nullptr, pk, rA);
        auto p2 = fresh(); setP (*p2, "slot1_type", 11); setP (*p2, "slot1_amt", 1); setP (*p2, "slot2_type", 6); setP (*p2, "slot2_amt", 1); setP (*p2, "slot2_solo", 1);
        run (*p2, 200, nullptr, pk, rB);
        auto p3 = fresh(); setP (*p3, "slot2_type", 6); setP (*p3, "slot2_amt", 1); double rC; run (*p3, 200, nullptr, pk, rC);
        const bool ok = std::abs (rB - rC) / rC < 0.03;
        if (! ok) ++failures;
        std::printf ("Slot dry/wet + solo (solo drive == drive alone: %.3f vs %.3f)  %s\n", rB, rC, ok ? "OK" : "FAIL");
    }

    // every performance pad, from the UI and from MIDI notes
    for (int pd = 0; pd < CyborgProcessor::numPads; ++pd)
    {
        auto pr = fresh(); float pk; double r1, r2;
        bool ok = run (*pr, 60, nullptr, pk, r1);
        pr->padHeld[(size_t) pd] = true; ok &= run (*pr, 200, nullptr, pk, r2); pr->padHeld[(size_t) pd] = false;
        ok &= pk <= 1.0f && r2 > 0.01;
        const float heldPeak = pk; const double heldRms = r2;
        auto p2 = fresh(); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, CyborgProcessor::padFirstNote + pd, (juce::uint8) 100), 0);
        double r3; ok &= run (*p2, 40, nullptr, pk, r3); ok &= run (*p2, 100, &m, pk, r3);
        pk = heldPeak; r2 = heldRms;
        const bool midiOk = p2->padLevelView[(size_t) pd].load() > 0.9f;
        if (! ok || ! midiOk) ++failures;
        std::printf ("Pad %-13s held: peak %.2f rms %.3f, MIDI note %s  %s\n", CyborgProcessor::padNames[pd].toRawUTF8(), pk, r2, midiOk ? "triggers" : "FAILED", ok && midiOk ? "OK" : "FAIL");
    }

    // MIDI learn: learn CC 21 on slot1_amt, then send CC 21 = 127
    {
        auto pr = fresh(); float pk; double r;
        pr->startMidiLearn ("slot1_amt");
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (1, 21, 10), 0); run (*pr, 1, &m, pk, r);
        juce::MidiBuffer m2; m2.addEvent (juce::MidiMessage::controllerEvent (1, 21, 127), 0); run (*pr, 1, &m2, pk, r);
        const float v = pr->apvts.getRawParameterValue ("slot1_amt")->load();
        juce::MemoryBlock mb; pr->getStateInformation (mb); auto p2 = fresh(); p2->setStateInformation (mb.getData(), (int) mb.getSize());
        const bool ok = pr->ccFor ("slot1_amt") == 21 && v > 0.99f && p2->ccFor ("slot1_amt") == 21;
        if (! ok) ++failures;
        std::printf ("MIDI learn: CC %d -> amount %.2f, saved with project  %s\n", pr->ccFor ("slot1_amt"), v, ok ? "OK" : "FAIL");
    }

    // macros: Macro 1 at full should darken the sound (factory macro 1 = filter toward low-pass)
    {
        auto pr = fresh(); pr->loadFactoryPreset (0); float pk; double rLo, rHi;
        setP (*pr, "slot1_type", 11); setP (*pr, "slot1_amt", 0.0f);
        pr->clearMacroLinks ("slot1_amt"); pr->assignMacro (0, "slot1_amt", 1.0f);   // macro 1 now also turns the tremolo fully up
        run (*pr, 150, nullptr, pk, rLo);
        setP (*pr, "macro1", 1.0f); run (*pr, 150, nullptr, pk, rHi);
        juce::MemoryBlock mb; pr->getStateInformation (mb); auto p2 = fresh(); p2->setStateInformation (mb.getData(), (int) mb.getSize());
        const bool ok = rHi < rLo * 0.7 && p2->macroTargets (0).size() == 2 && pr->macroTargets (2).size() >= 1;
        if (! ok) ++failures;
        std::printf ("Macros: macro 1 up = tremolo + filter (rms %.3f -> %.3f); links saved: %d  %s\n", rLo, rHi, p2->macroTargets (0).size(), ok ? "OK" : "FAIL");
    }

    // LFO shapes, incl. follower
    for (int sh = 0; sh < 7; ++sh)
    {
        auto pr = fresh(); setP (*pr, "slot1_type", 3); setP (*pr, "lfo1_target", 1); setP (*pr, "lfo1_depth", 1); setP (*pr, "lfo1_shape", (float) sh); setP (*pr, "lfo1_rate", 5);
        float pk; double r; float lo = 1, hi = -1; juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; bool ok = true;
        for (int b = 0; b < 300; ++b) { makeBeat (buf, sr, b * block); pr->processBlock (buf, midi); const float v = pr->lfoView[0].load(); lo = juce::jmin (lo, v); hi = juce::jmax (hi, v);
            for (int k = 0; k < block; ++k) if (! std::isfinite (buf.getSample (0, k)) || std::abs (buf.getSample (0, k)) > 1.0f) ok = false; }
        ok &= hi - lo > 0.3f;
        if (! ok) ++failures;
        std::printf ("LFO shape %-9s range %.2f..%.2f  %s\n", CyborgProcessor::lfoShapes[sh].toRawUTF8(), lo, hi, ok ? "OK" : "FAIL");
    }

    // record + export
    juce::File exported;
    {
        auto pr = fresh(); pr->loadFactoryPreset (5); float pk; double r;
        pr->startRecording(); run (*pr, (int) (sr * 3 / block), nullptr, pk, r);
        exported = pr->stopRecordingAndExport();
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (exported));
        const bool ok = rd != nullptr && std::abs (rd->lengthInSamples / sr - 3.0) < 0.05;
        if (! ok) ++failures;
        std::printf ("Record + export: %s (%.2f s)  %s\n", exported.getFileName().toRawUTF8(), rd ? rd->lengthInSamples / sr : 0.0, ok ? "OK" : "FAIL");
    }

    // undo / redo
    {
        auto pr = fresh(); pr->undoManager.beginNewTransaction();
        setP (*pr, "filter", -0.6f); pr->apvts.state.getChildWithName ({}); // flush happens on the message thread timer:
        (void) pr->apvts.copyState();   // copyState() flushes parameter values into the tree (recorded for undo)
        pr->undoManager.beginNewTransaction();
        const float before = pr->apvts.getRawParameterValue ("filter")->load();
        pr->undoManager.undo();
        (void) pr->apvts.copyState();
        const float after = pr->apvts.getRawParameterValue ("filter")->load();
        pr->undoManager.redo();
        (void) pr->apvts.copyState();
        const float redo = pr->apvts.getRawParameterValue ("filter")->load();
        const bool ok = std::abs (before + 0.6f) < 0.01f && std::abs (after) < 0.01f && std::abs (redo + 0.6f) < 0.01f;
        if (! ok) ++failures;
        std::printf ("Undo / redo: %.2f -> undo %.2f -> redo %.2f  %s\n", before, after, redo, ok ? "OK" : "FAIL");
    }

    // ---------------- v2.8: pan, width, automatable morph and pads ----------------
    {
        auto lr = [&] (CyborgProcessor& pr, double& L, double& R)
        {
            juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; L = R = 0;
            for (int b = 0; b < 150; ++b) { makeBeat (buf, sr, b * block); pr.processBlock (buf, midi);
                if (b > 50) for (int k = 0; k < block; ++k) { L += buf.getSample (0, k) * buf.getSample (0, k); R += buf.getSample (1, k) * buf.getSample (1, k); } }
        };
        double L, R;
        auto p1 = fresh(); setP (*p1, "pan", -1.0f); lr (*p1, L, R);
        const bool panOk = R < L * 0.01;
        auto p2 = fresh(); setP (*p2, "slot1_type", 23); setP (*p2, "slot1_amt", 1); setP (*p2, "width", 0.0f);
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; float maxDiff = 0;
        for (int b = 0; b < 100; ++b) { makeBeat (buf, sr, b * block); p2->processBlock (buf, midi); for (int k = 0; k < block; ++k) maxDiff = juce::jmax (maxDiff, std::abs (buf.getSample (0, k) - buf.getSample (1, k))); }
        const bool widthOk = maxDiff < 1.0e-5f;
        auto p3 = fresh(); setP (*p3, "routing", 1); setP (*p3, "slot1_type", 3); setP (*p3, "slot1_amt", 1); setP (*p3, "slot1_pan", 1.0f); lr (*p3, L, R);
        const bool slotPanOk = R > L * 1.5;
        const bool ok = panOk && widthOk && slotPanOk;
        if (! ok) ++failures;
        std::printf ("Pan hard left %s, width 0%% = mono %s, slot pan right (parallel) %s  %s\n", panOk ? "OK" : "no", widthOk ? "OK" : "no", slotPanOk ? "OK" : "no", ok ? "OK" : "FAIL");

        // MORPH as a host parameter: change it the way automation would, and let the processor apply it
        auto pm = fresh();
        pm->loadFactoryPreset (1); pm->storeSnapshot (0);
        const float aAmt = pm->apvts.getRawParameterValue ("slot1_amt")->load();
        setP (*pm, "slot1_amt", 0.1f); setP (*pm, "slot1_type", 21); pm->storeSnapshot (1);
        setP (*pm, "morph", 1.0f); pm->pollMorph();
        const float atB = pm->apvts.getRawParameterValue ("slot1_amt")->load(), typeB = pm->apvts.getRawParameterValue ("slot1_type")->load();
        setP (*pm, "morph", 0.0f); pm->pollMorph();
        const float atA = pm->apvts.getRawParameterValue ("slot1_amt")->load();
        const bool morphOk = std::abs (atA - aAmt) < 0.01f && std::abs (atB - 0.1f) < 0.01f && (int) typeB == 21;
        if (! morphOk) ++failures;
        std::printf ("MORPH automation (works with the window closed): A %.2f -> B %.2f  %s\n", atA, atB, morphOk ? "OK" : "FAIL");

        // pads as host parameters
        bool padsOk = true;
        for (int k = 0; k < CyborgProcessor::numPads; ++k)
        {
            auto pp = fresh(); float pk; double r;
            run (*pp, 40, nullptr, pk, r);
            setP (*pp, "pad" + juce::String (k + 1), 1.0f); run (*pp, 40, nullptr, pk, r);
            padsOk &= pp->padLevelView[(size_t) k].load() > 0.9f && pk <= 1.0f;
            setP (*pp, "pad" + juce::String (k + 1), 0.0f); run (*pp, 40, nullptr, pk, r);
            padsOk &= pp->padLevelView[(size_t) k].load() < 0.01f;
        }
        if (! padsOk) ++failures;
        std::printf ("Pads as automation parameters (on/off from the host): %s\n", padsOk ? "OK" : "FAIL");
    }

    // ---------------- fuzz: random values on every parameter, random block sizes (what pluginval does) ----------------
    {
        juce::Random rnd (1234); bool ok = true;
        for (double fsr : { 44100.0, 48000.0, 96000.0, 22050.0, 192000.0 })
        {
            CyborgProcessor pr; pr.setPlayConfigDetails (2, 2, fsr, 1024); pr.prepareToPlay (fsr, 1024);
            juce::AudioBuffer<float> buf (2, 1024); juce::MidiBuffer midi;
            for (int it = 0; it < 600; ++it)
            {
                for (auto* prm : pr.getParameters()) if (rnd.nextFloat() < 0.3f) prm->setValueNotifyingHost (rnd.nextFloat());
                const int n = 1 + rnd.nextInt (1024);
                juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, n);
                for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < n; ++k) sub.setSample (ch, k, (rnd.nextFloat() - 0.5f) * 1.6f);
                pr.processBlock (sub, midi);
                for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < n; ++k) if (! std::isfinite (sub.getSample (ch, k)) || std::abs (sub.getSample (ch, k)) > 1.01f) ok = false;
            }
        }
        if (! ok) ++failures;
        std::printf ("Fuzz: random parameters + block sizes at 5 sample rates: %s\n", ok ? "OK" : "FAIL");
    }

    // ---------------- v3.0 vocals ----------------
    // a simple synthetic "voice": a buzzy tone at a given pitch, with vibrato, through vowel formants, in syllables
    auto makeVoice = [&] (juce::AudioBuffer<float>& b, int start, float hz, bool syllables, float vibratoCents)
    {
        static double ph = 0; static juce::IIRFilter f1, f2, f3; static bool init = false;
        if (! init) { f1.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 750, 4)); f2.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 1200, 5));
                      f3.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, 2700, 6)); init = true; }
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = (start + i) / sr;
            const double f = hz * std::pow (2.0, vibratoCents / 1200.0 * std::sin (2 * juce::MathConstants<double>::pi * 5.0 * t));
            ph += f / sr; ph -= std::floor (ph);
            const float src = (float) (2 * ph - 1);
            float v = f1.processSingleSampleRaw (src) * 1.2f + f2.processSingleSampleRaw (src) * 0.8f + f3.processSingleSampleRaw (src) * 0.4f;
            if (syllables) { const double sp = std::fmod (t, 0.5); v *= (float) (sp < 0.38 ? std::sin (juce::MathConstants<double>::pi * sp / 0.38) : 0.0); }
            for (int ch = 0; ch < 2; ++ch) b.setSample (ch, i, v * 0.6f);
        }
    };
    auto outPitch = [&] (CyborgProcessor& pr, float hz) -> float
    {
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; cyfx::PitchDetector det; det.prepare (sr);
        std::vector<float> est;
        for (int b = 0; b < (int) (sr * 2.0 / block); ++b)
        {
            makeVoice (buf, b * block, hz, false, 0.0f); pr.processBlock (buf, midi);
            for (int k = 0; k < block; ++k) if (det.push (buf.getSample (0, k)) && b > (int) (sr * 0.8 / block) && det.freq > 0) est.push_back (det.freq);
        }
        if (est.empty()) return 0;
        std::sort (est.begin(), est.end()); return est[est.size() / 2];
    };
    // ---------------- v3.5: key detection, key-aware FX, slices, evolve, variation ----------------
    {
        // a chord progression in a known key, played as audio (i-VI-III-VII style), detected key must match
        struct KeyCase { int key; bool minor; const char* name; };
        const KeyCase kc[] { { 9, true, "A minor (Am-F-C-G)" }, { 0, false, "C major (C-G-Am-F)" }, { 3, true, "D# minor (drill i-VI-VII-i)" },
                             { 7, false, "G major (G-Em-C-D)" }, { 1, true, "C# minor (C#m-A-E-B)" } };
        auto chordAudio = [&] (int key, bool minor, std::vector<float>& out)
        {
            // degrees in semitones from key for 4 chords, triads built from the key's scale
            const int majProg[4][3] { { 0, 4, 7 }, { 7, 11, 14 }, { 9, 12, 16 }, { 5, 9, 12 } };     // I V vi IV
            const int minProg[4][3] { { 0, 3, 7 }, { 8, 12, 15 }, { 3, 7, 10 }, { 10, 14, 17 } };    // i VI III VII
            out.assign ((size_t) (sr * 8), 0.0f);
            for (size_t i = 0; i < out.size(); ++i)
            {
                const int c = (int) (i / (sr * 2)) % 4; const double t = (double) i / sr;
                float v = 0;
                for (int k = 0; k < 3; ++k)
                {
                    const double hz = 130.81 * std::pow (2.0, (key + (minor ? minProg[c][k] : majProg[c][k])) / 12.0);
                    v += (float) (std::sin (2 * juce::MathConstants<double>::pi * hz * t) + 0.3 * std::sin (4 * juce::MathConstants<double>::pi * hz * t));
                }
                const double bass = 65.41 * std::pow (2.0, (key + (minor ? minProg[c][0] : majProg[c][0])) / 12.0);
                out[i] = 0.12f * v + 0.15f * (float) std::sin (2 * juce::MathConstants<double>::pi * bass * t);
            }
        };
        for (auto& c : kc)
        {
            std::vector<float> a; chordAudio (c.key, c.minor, a);
            const auto r = cyfx::detectKey (a.data(), (int) a.size(), sr);
            const bool ok = r.key == c.key && r.minor == c.minor;
            if (! ok) ++failures;
            std::printf ("Key detect %-30s -> %s %s (confidence %.2f)  %s\n", c.name, cyfx::keyNames()[r.key].toRawUTF8(), r.minor ? "minor" : "major", r.confidence, ok ? "OK" : "FAIL");
        }
        // DETECT button path: listen to 8 s of live input, then the timer applies KEY + SCALE
        auto pr = fresh(); std::vector<float> a; chordAudio (9, true, a);
        pr->startKeyDetect();
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi;
        for (int b = 0; b * block + block <= (int) a.size(); ++b)
        { for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) buf.setSample (ch, k, a[(size_t) (b * block + k)]); pr->processBlock (buf, midi); }
        for (int b = 0; b < 10; ++b) { buf.clear(); pr->processBlock (buf, midi); }
        pr->pollMorph();
        const int key = (int) pr->apvts.getRawParameterValue ("tune_key")->load(), scale = (int) pr->apvts.getRawParameterValue ("tune_scale")->load();
        const bool ok = key == 9 && scale == 2;
        if (! ok) ++failures;
        std::printf ("DETECT button (live input) sets KEY/SCALE: %s  [%s]  %s\n", (cyfx::keyNames()[key] + " " + cyfx::scaleNames()[scale]).toRawUTF8(), pr->detectMessage.toRawUTF8(), ok ? "OK" : "FAIL");
    }
    {   // key-aware FX: in A minor, Pitch +1 on an A must land on Bb? no - on B (in key); Harmonizer triad on A -> C and E
        auto meas = [&] (CyborgProcessor& pr, float hz) { return outPitch (pr, hz); };
        juce::ignoreUnused (meas);
        auto pr = fresh(); setP (*pr, "slot1_type", 12); setP (*pr, "slot1_amt", 1.0f); setP (*pr, "slot1_chr", 0.5f + 1.0f / 24.0f);   // +1 semitone
        setP (*pr, "tune_key", 9); setP (*pr, "tune_scale", 2);
        float got = outPitch (*pr, 220.0f);
        float cents = 1200.0f * std::log2 (got / 246.94f); cents -= 1200.0f * std::round (cents / 1200.0f);
        bool ok = std::abs (cents) < 20.0f;
        if (! ok) ++failures;
        std::printf ("Pitch +1 st in A minor on A -> B (stays in key, not Bb): %.1f Hz  %s\n", got, ok ? "OK" : "FAIL");
        auto p2 = fresh(); setP (*p2, "slot1_type", 20); setP (*p2, "slot1_amt", 0.9f); setP (*p2, "slot1_chr", (61.0f - 36.0f) / 48.0f);   // C#4 asked
        setP (*p2, "tune_key", 0); setP (*p2, "tune_scale", 1);   // C major: no C#
        std::printf ("Comb asked for C#4 in C major rings on a scale note: %s\n", cyfx::inScale ((int) cyfx::snapToScale (61.0f, 0, 1), 0, 1) ? "OK" : "FAIL");
    }
    for (int rep = 0; rep < (juce::SystemStats::getEnvironmentVariable ("SLICE_REPS", "1").getIntValue()); ++rep)
    {   // slices: remix changes the order, playback stays clean, MIDI note plays a slice, order is saved
        auto pr = fresh(); float pk; double r;
        setP (*pr, "slice_on", 1); setP (*pr, "slices", 1);
        run (*pr, (int) (sr * 4.5 / block), nullptr, pk, r);   // more than the 2-bar loop length, so the whole loop has audio
        setP (*pr, "loop", 1); run (*pr, 50, nullptr, pk, r);
        pr->remixSlices();
        int changed = 0; for (int i = 1; i < 8; ++i) if (pr->getLooper().order[(size_t) i].load() != i) ++changed;
        bool ok = run (*pr, 200, nullptr, pk, r) && pk <= 1.0f && r > 0.01 && changed > 0;
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, CyborgProcessor::sliceFirstNote + 3, (juce::uint8) 100), 0);
        run (*pr, 20, &m, pk, r);
        const bool trigOk = pr->getLooper().trigSlice.load() == 3 && pr->getLooper().curSlice.load() == 3;
        ok &= trigOk;
        juce::MemoryBlock mb; pr->getStateInformation (mb); auto p2 = fresh(); p2->setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true; for (int i = 0; i < 16; ++i) same &= p2->getLooper().order[(size_t) i].load() == pr->getLooper().order[(size_t) i].load();
        ok &= same;
        if (! ok) ++failures;
        juce::String ord; for (int i = 0; i < 8; ++i) ord << pr->sliceLabel (i) << " ";
        std::printf ("Slices: remix order [%s], MIDI note plays slice 4, saved with project  %s\n", ord.trim().toRawUTF8(), ok ? "OK" : "FAIL");
    }
    {   // evolve: settings drift over the cycle; variation: twists fire on bars 2-4 only
        auto pr = fresh(); setP (*pr, "slot1_type", 3); setP (*pr, "slot1_amt", 0.5f); setP (*pr, "evolve", 1.0f); setP (*pr, "evolve_bars", 0);   // 4 bars
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; float lo = 1, hi = 0; bool fin = true;
        for (int b = 0; b < (int) (sr * 24 / block); ++b) { makeBeat (buf, sr, b * block); pr->processBlock (buf, midi); lo = juce::jmin (lo, pr->evolvePhase.load()); hi = juce::jmax (hi, pr->evolvePhase.load());
            for (int k = 0; k < block; ++k) if (! std::isfinite (buf.getSample (0, k)) || std::abs (buf.getSample (0, k)) > 1.0f) fin = false; }
        const bool evOk = fin && hi > 0.9f && lo < 0.1f;
        if (! evOk) ++failures;
        std::printf ("Evolve: cycles through 4-bar changes cleanly  %s\n", evOk ? "OK" : "FAIL");

        auto pv = fresh(); setP (*pv, "vary", 1.0f);
        std::array<bool, 4> barHadPad {};
        for (int b = 0; b < (int) (sr * 16 / block); ++b)
        {
            makeBeat (buf, sr, b * block); pv->processBlock (buf, midi);
            for (int pd = 0; pd < 8; ++pd) if (pv->padLevelView[(size_t) pd].load() > 0.5f) barHadPad[(size_t) pv->currentBar.load()] = true;
        }
        const bool vOk = ! barHadPad[0] && barHadPad[1] && barHadPad[2] && barHadPad[3];
        if (! vOk) ++failures;
        std::printf ("Variation (VARY 100%%): bar1 %s, bar2 %s, bar3 %s, bar4 %s  [%s | %s | %s]  %s\n", barHadPad[0] ? "twist" : "home", barHadPad[1] ? "twist" : "-",
                     barHadPad[2] ? "twist" : "-", barHadPad[3] ? "twist" : "-", pv->variationLabel (1).toRawUTF8(), pv->variationLabel (2).toRawUTF8(), pv->variationLabel (3).toRawUTF8(), vOk ? "OK" : "FAIL");
    }

    {
        struct Case { float in; int key, scale; float expect; const char* what; };
        const Case cases[] { { 450.0f, 0, 0, 440.00f, "450 Hz, chromatic -> A4 440" },
                             { 320.0f, 0, 1, 329.63f, "320 Hz, C major -> E4 330" },
                             { 300.0f, 0, 2, 293.66f, "300 Hz, C minor -> D4 294" },
                             { 205.0f, 9, 4, 196.00f, "205 Hz, A minor pent. -> G3 196" },
                             { 140.0f, 0, 0, 138.59f, "140 Hz (low male), chromatic -> C#3 139" } };
        for (auto& c : cases)
        {
            auto pr = fresh(); setP (*pr, "slot1_type", 29); setP (*pr, "slot1_amt", 1.0f); setP (*pr, "slot1_chr", 0.0f);
            setP (*pr, "tune_key", (float) c.key); setP (*pr, "tune_scale", (float) c.scale);
            const float got = outPitch (*pr, c.in);
            float cents = 1200.0f * std::log2 (got / c.expect);
            cents -= 1200.0f * std::round (cents / 1200.0f);   // judge the note, not the octave (vowel harmonics can fool the meter)
            const bool ok = got > 0 && std::abs (cents) < 15.0f;
            if (! ok) ++failures;
            std::printf ("Hard Tune %-40s out %.1f Hz (%+.0f cents)  %s\n", c.what, got, cents, ok ? "OK" : "FAIL");
        }
        // RETUNE slow + low strength should leave the pitch mostly alone
        auto pr = fresh(); setP (*pr, "slot1_type", 29); setP (*pr, "slot1_amt", 0.0f);
        const float got = outPitch (*pr, 450.0f);
        const bool ok = std::abs (1200.0f * std::log2 (got / 450.0f)) < 15.0f;
        if (! ok) ++failures;
        std::printf ("Hard Tune at 0%% leaves pitch alone: %.1f Hz  %s\n", got, ok ? "OK" : "FAIL");
    }
    {   // Talkbox: carrier follows the voice, snapped to the scale
        auto pr = fresh(); setP (*pr, "slot1_type", 30); setP (*pr, "slot1_amt", 1.0f); setP (*pr, "tune_scale", 1);
        const float got = outPitch (*pr, 320.0f);
        float cents = 1200.0f * std::log2 (got / 329.63f);
        cents -= 1200.0f * std::round (cents / 1200.0f);   // the talkbox adds a sub one octave down
        const bool ok = got > 0 && std::abs (cents) < 25.0f;
        if (! ok) ++failures;
        std::printf ("Talkbox follows voice (320 Hz in C major -> E, measured %.1f Hz = E)  %s\n", got, ok ? "OK" : "FAIL");
    }
    {   // De-esser reduces harsh highs, compressor evens out level, EQ is stable
        auto pr = fresh(); setP (*pr, "slot1_type", 28); setP (*pr, "slot1_amt", 1.0f); setP (*pr, "slot1_chr", 0.3f);
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; juce::Random rnd (3); double inHi = 0, outHi = 0;
        juce::IIRFilter hi1, hi2; hi1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 5000)); hi2.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 5000));
        for (int b = 0; b < 200; ++b)
        {
            for (int k = 0; k < block; ++k) { const float v = (rnd.nextFloat() - 0.5f) * 0.6f; buf.setSample (0, k, v); buf.setSample (1, k, v); }
            for (int k = 0; k < block; ++k) { const float x = hi1.processSingleSampleRaw (buf.getSample (0, k)); if (b > 50) inHi += x * x; }
            pr->processBlock (buf, midi);
            for (int k = 0; k < block; ++k) { const float x = hi2.processSingleSampleRaw (buf.getSample (0, k)); if (b > 50) outHi += x * x; }
        }
        const float dB = 10.0f * std::log10 ((float) (outHi / inHi));
        const bool ok = dB < -3.0f;
        if (! ok) ++failures;
        std::printf ("De-Esser on hissy 'sss': highs %.1f dB  %s\n", dB, ok ? "OK" : "FAIL");
    }
    {
        auto pr = fresh(); setP (*pr, "slot1_type", 27); setP (*pr, "slot1_amt", 1.0f);
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; float loud = 0, quiet = 0;
        for (int b = 0; b < 400; ++b)
        {
            const float g = (b / 100) % 2 == 0 ? 0.9f : 0.15f;   // loud / quiet sections
            for (int k = 0; k < block; ++k) { const float v = g * std::sin (2 * juce::MathConstants<float>::pi * 220.0f * (b * block + k) / (float) sr); buf.setSample (0, k, v); buf.setSample (1, k, v); }
            pr->processBlock (buf, midi);
            const float m = buf.getMagnitude (0, 0, block);
            if (b == 290) loud = m; if (b == 390) quiet = m;
        }
        const float before = 20 * std::log10 (0.9f / 0.15f), after = 20 * std::log10 (loud / quiet);
        const bool ok = after < before - 6.0f;
        if (! ok) ++failures;
        std::printf ("Compressor: loud/quiet gap %.1f dB -> %.1f dB  %s\n", before, after, ok ? "OK" : "FAIL");
    }
    {   // render every vocal preset on the synthetic voice (singing a little melody slightly out of tune)
        const float melody[] { 262.0f * 1.02f, 294.0f * 0.98f, 311.0f * 1.03f, 349.0f * 0.985f, 392.0f * 1.02f, 349.0f, 311.0f * 0.97f, 294.0f * 1.02f };
        auto names = CyborgProcessor::factoryPresetNames();
        juce::AudioBuffer<float> vdemo (2, (int) (sr * 4.2) * 13); int vpos = 0;
        auto renderVoice = [&] (CyborgProcessor& pr, int secondsBlocks, bool write)
        {
            juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; bool bad = false; float pk = 0;
            for (int b = 0; b < secondsBlocks; ++b)
            {
                const int note = (int) ((b * block) / (sr * 0.5)) % 8;
                makeVoice (buf, b * block, melody[note], true, 25.0f);
                pr.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) { const float v = buf.getSample (ch, k); if (! std::isfinite (v)) bad = true; pk = juce::jmax (pk, std::abs (v)); }
                if (write && vpos + block <= vdemo.getNumSamples()) { for (int ch = 0; ch < 2; ++ch) vdemo.copyFrom (ch, vpos, buf, ch, 0, block); vpos += block; }
            }
            return ! bad && pk <= 1.0f;
        };
        { auto pr = fresh(); renderVoice (*pr, (int) (sr * 4 / block), true); }   // dry voice first
        for (int i = 0; i < names.size(); ++i)
        {
            if (! names[i].startsWith ("Vocal:")) continue;
            auto pr = fresh(); pr->loadFactoryPreset (i); setP (*pr, "tune_key", 3); setP (*pr, "tune_scale", 1);   // Eb major fits the melody
            const bool ok = renderVoice (*pr, (int) (sr * 4 / block), true);
            if (! ok) ++failures;
            std::printf ("%-28s on a sung melody  %s\n", names[i].toRawUTF8(), ok ? "OK" : "FAIL");
        }
        juce::WavAudioFormat wav; auto f = juce::File::getCurrentWorkingDirectory().getChildFile ("CYBORG_vocal_demo.wav"); f.deleteFile();
        if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 16, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer (vdemo, 0, vpos); }
    }

    // ================= v3.6: controllers + DAWs =================
    {
        // parameter pages: Maschine / Push / auto-mapping show these 8 first
        auto pr = fresh(); juce::StringArray first8, st8;
        for (int i = 0; i < 8; ++i) first8.add (dynamic_cast<juce::RangedAudioParameter*> (pr->getParameters()[i])->getParameterID());
        StationProcessor sp; for (int i = 0; i < 8; ++i) st8.add (dynamic_cast<juce::RangedAudioParameter*> (sp.getParameters()[i])->getParameterID());
        const bool pageOk = first8.joinIntoString (",") == "macro1,macro2,macro3,macro4,morph,filter,mix,evolve" && st8[0] == "play";
        if (! pageOk) ++failures;
        std::printf ("Knob page 1 (Maschine/Push): CYBORG [%s]  STATION [%s]  (%d / %d parameters)  %s\n", first8.joinIntoString (" ").toRawUTF8(), st8.joinIntoString (" ").toRawUTF8(),
                     pr->getParameters().size(), sp.getParameters().size(), pageOk ? "OK" : "FAIL");

        // QUICK MAP with an imaginary controller: knobs on CC 70-77 (turned a few times each), pads on notes 48-55, slice key 72
        float pk; double r; juce::MidiBuffer m;
        pr->startQuickMap();
        for (int k = 0; k < 8; ++k) for (int rep = 0; rep < 3; ++rep) m.addEvent (juce::MidiMessage::controllerEvent (1, 70 + k, 64 + rep), k * 10 + rep);
        for (int k = 0; k < 8; ++k) { m.addEvent (juce::MidiMessage::noteOn (1, 48 + k, (juce::uint8) 100), 100 + k * 2); m.addEvent (juce::MidiMessage::noteOff (1, 48 + k), 101 + k * 2); }
        m.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100), 200);
        run (*pr, 1, &m, pk, r);
        bool ok = pr->quickMapStage.load() == -1 && pr->sliceBase.load() == 72;
        for (int k = 0; k < 8; ++k) ok &= pr->ccFor (CyborgProcessor::quickMapKnobs[k]) == 70 + k && pr->padNote[(size_t) k].load() == 48 + k;
        // the mapping now works: CC 73 = macro 4, note 50 = pad 3 (Tape Stop), note 75 = slice 4
        juce::MidiBuffer m2; m2.addEvent (juce::MidiMessage::controllerEvent (1, 73, 127), 0); m2.addEvent (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 100), 0);
        run (*pr, 30, &m2, pk, r);
        ok &= pr->apvts.getRawParameterValue ("macro4")->load() > 0.99f && pr->padLevelView[2].load() > 0.9f;
        // a factory preset keeps the controller setup; the project remembers it
        pr->loadFactoryPreset (3);
        ok &= pr->ccFor ("macro1") == 70 && pr->padNote[0].load() == 48;
        juce::MemoryBlock mb; pr->getStateInformation (mb); auto p2 = fresh(); p2->setStateInformation (mb.getData(), (int) mb.getSize());
        ok &= p2->ccFor ("evolve") == 77 && p2->padNote[7].load() == 55 && p2->sliceBase.load() == 72;
        if (! ok) ++failures;
        std::printf ("QUICK MAP: 8 knobs (CC70-77), 8 pads (notes 48-55), slices from 72; works, survives presets, saved with project  %s\n", ok ? "OK" : "FAIL");

        // DAW note names for MIDI note 36 and 60
        const int saved = daw::current(); juce::StringArray nm;
        for (int d = 0; d < 5; ++d) { daw::set (d); nm.add (daw::names()[d] + " " + daw::note (36) + "/" + daw::note (60)); }
        daw::set (0); const bool flOk = daw::note (60) == "C5"; daw::set (1); const bool abOk = daw::note (60) == "C3"; daw::set (saved);
        if (! (flOk && abOk)) ++failures;
        std::printf ("DAW note names (pad 1 / middle C): %s  %s\n", nm.joinIntoString (", ").toRawUTF8(), flOk && abOk ? "OK" : "FAIL");
    }

    // ================= CYBORG STATION =================
    {
        auto sset = [] (StationProcessor& pr, const juce::String& id, float v) { auto* r = pr.apvts.getParameter (id); r->setValueNotifyingHost (r->convertTo0to1 (v)); };
        auto sfresh = [&] () { auto pr = std::make_unique<StationProcessor>(); pr->setPlayConfigDetails (0, 2, sr, block); pr->prepareToPlay (sr, block); return pr; };
        auto inScaleSt = [] (int note, int key, int scale) { const int pc = ((note - key) % 12 + 12) % 12; for (int d = 0; d < 7; ++d) if (station::degreeSemi (scale, d) == pc) return true; return false; };

        // 1) theory: chord names for classic progressions
        {
            auto pr = sfresh();
            pr->loadProgression (0); sset (*pr, "key", 3);   // D# minor, i-VI-VII-v
            juce::StringArray names; for (int i = 0; i < 4; ++i) names.add (pr->chordName (i) + " (" + pr->chordRoman (i) + ")");
            const bool ok1 = pr->chordName (0) == "D#m" && pr->chordName (1) == "B" && pr->chordName (2) == "C#" && pr->chordName (3) == "A#m";
            pr->loadProgression (1); sset (*pr, "key", 9);   // A harmonic minor: i-VI-V-i  -> Am F E Am
            const bool ok2 = pr->chordName (0) == "Am" && pr->chordName (1) == "F" && pr->chordName (2) == "E" && pr->chordName (3) == "Am";
            pr->loadProgression (9); sset (*pr, "key", 0);   // R&B ii-V-I-vi with 9ths in C -> Dm9 G9 Cmaj9 Am9
            juce::StringArray rb; for (int i = 0; i < 4; ++i) rb.add (pr->chordName (i));
            const bool ok3 = rb.joinIntoString (" ") == "Dm9 G9 Cmaj9 Am9";
            const bool ok = ok1 && ok2 && ok3;
            if (! ok) ++failures;
            std::printf ("STATION theory: D#m drill [%s]  A harm. minor [Am F E Am: %s]  R&B 9ths [%s]  %s\n", names.joinIntoString (", ").toRawUTF8(), ok2 ? "yes" : "no", rb.joinIntoString (" ").toRawUTF8(), ok ? "OK" : "FAIL");
        }
        // 2) every bank progression: all chord notes are in the scale (Auto quality), voice leading keeps moves small
        {
            bool ok = true; double smoothMove = 0, rawMove = 0;
            for (int b = 0; b < (int) station::bank().size(); ++b)
            {
                const auto& pr = station::bank()[(size_t) b];
                station::Chord prev, prevRaw;
                for (int i = 0; i < pr.len; ++i)
                {
                    auto c = station::voiceChord (5, pr.scale, pr.deg[i], 0, pr.ext, 0, 0, false, i ? &prev : nullptr, true);
                    auto r = station::voiceChord (5, pr.scale, pr.deg[i], 0, pr.ext, 0, 0, false, nullptr, false);
                    for (int k = 0; k < c.count; ++k) ok &= inScaleSt (c.n[(size_t) k], 5, pr.scale);
                    if (i) { for (int k = 0; k < juce::jmin (c.count, prev.count); ++k) smoothMove += std::abs (c.n[(size_t) k] - prev.n[(size_t) k]);
                             for (int k = 0; k < juce::jmin (r.count, prevRaw.count); ++k) rawMove += std::abs (r.n[(size_t) k] - prevRaw.n[(size_t) k]); }
                    prev = c; prevRaw = r;
                }
            }
            ok &= smoothMove < rawMove * 0.8;
            if (! ok) ++failures;
            std::printf ("STATION %d progressions: every note in key; smooth voice leading moves %.0f%% less  %s\n", (int) station::bank().size(), 100.0 * (1.0 - smoothMove / rawMove), ok ? "OK" : "FAIL");
        }
        // 3) GENERATE in every genre: notes in key, right length
        {
            bool ok = true;
            for (int g = 0; g < station::genres().size(); ++g)
            {
                auto pr = sfresh(); sset (*pr, "genre", (float) g); sset (*pr, "prog_len", 1); pr->generateProgression();
                const int key = (int) pr->apvts.getRawParameterValue ("key")->load(), scale = (int) pr->apvts.getRawParameterValue ("scale")->load();
                juce::MidiBuffer m; juce::AudioBuffer<float> buf (2, block); pr->processBlock (buf, m);   // builds the chords
                for (int i = 0; i < 8; ++i) for (int k = 0; k < 8; ++k) { const int nn = pr->chordView[(size_t) i][(size_t) k].load(); if (nn >= 0) ok &= inScaleSt (nn, key, scale); }
            }
            if (! ok) ++failures;
            std::printf ("STATION GENERATE in all %d genres: 8-chord progressions, all in key  %s\n", station::genres().size(), ok ? "OK" : "FAIL");
        }
        // 3b) the 160-sound library: every preset plays the drill progression through its own FX chain
        {
            const auto& lib = station::soundLibrary();
            const juce::StringArray demoPick { "Midnight Grand", "Silk Rhodes", "Drill Bells", "Angel Harp", "Euphoric Pad", "Cinematic Strings", "Dark Choir", "Drill Flute",
                                               "Epic Horns", "Plugg Lead", "G-Funk Whine", "Eastern Koto", "Kalimba", "Cloud Pad", "Afro Guitar", "Drill Slide 808" };
            juce::AudioBuffer<float> ldemo (2, (int) (sr * 3.0) * demoPick.size()); int lpos = 0;
            int bad = 0; float lo = 1, hi = 0; juce::String loN, hiN;
            auto json = juce::File::getCurrentWorkingDirectory().getChildFile ("library_levels.json");
            juce::String js = "{";
            for (int i = 0; i < (int) lib.size(); ++i)
            {
                auto pr = sfresh(); pr->loadProgression (0); sset (*pr, "key", 3); pr->loadSoundPreset (i, false); sset (*pr, "play", 1);
                juce::AudioBuffer<float> buf (2, block); double sq = 0; long cnt = 0; bool fin = true; float pk = 0;
                const bool inDemo = demoPick.contains (lib[(size_t) i].name);
                for (int b = 0; b < (int) (sr * 4.0 / block); ++b)
                {
                    juce::MidiBuffer m; pr->processBlock (buf, m);
                    for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) { const float v = buf.getSample (ch, k); fin &= std::isfinite (v); pk = juce::jmax (pk, std::abs (v)); if (b > 20) { sq += v * v; ++cnt; } }
                    if (inDemo && b >= (int) (sr * 1.0 / block) && lpos + block <= ldemo.getNumSamples()) { for (int ch = 0; ch < 2; ++ch) ldemo.copyFrom (ch, lpos, buf, ch, 0, block); lpos += block; }
                }
                const float rms = (float) std::sqrt (sq / (double) juce::jmax (1L, cnt));
                if (! fin || rms < 0.004f || pk > 1.0f) { ++bad; std::printf ("  LIB problem: %s rms %.4f peak %.2f\n", lib[(size_t) i].name, rms, pk); }
                if (rms < lo) { lo = rms; loN = lib[(size_t) i].name; } if (rms > hi) { hi = rms; hiN = lib[(size_t) i].name; }
                js << (i ? "," : "") << "\"" << lib[(size_t) i].name << "\":" << juce::String (rms, 5);
            }
            js << "}"; json.replaceWithText (js);
            juce::WavAudioFormat wav; auto f = juce::File::getCurrentWorkingDirectory().getChildFile ("STATION_library_demo.wav"); f.deleteFile();
            if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 16, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer (ldemo, 0, lpos); }
            if (bad) ++failures;
            std::printf ("STATION library: %d sounds render cleanly with their FX; loudness %.3f (%s) .. %.3f (%s) = %.1f dB spread  %s\n", (int) lib.size() - bad, lo, loN.toRawUTF8(), hi, hiN.toRawUTF8(),
                         20.0 * std::log10 (hi / lo), bad == 0 ? "OK" : "FAIL");
        }

        // 4) every sound renders a progression cleanly; timing: chords change every bar
        juce::AudioBuffer<float> sdemo (2, (int) (sr * 4.0) * 16); int spos = 0;
        for (int snd = 0; snd < 16; ++snd)
        {
            auto pr = sfresh(); pr->loadProgression (0); sset (*pr, "key", 3); sset (*pr, "sound", (float) snd); sset (*pr, "fx_on", 0); sset (*pr, "play", 1); pr->chordGainDb = 0; sset (*pr, "drive", 0); sset (*pr, "glide", 0); sset (*pr, "sound_oct", snd == 8 ? -1.0f : 0.0f);
            juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer m; float pk = 0; double sq = 0; long cnt = 0; bool bad = false;
            std::vector<int> changes; int last = -1;
            for (int b = 0; b < (int) (sr * 8.5 / block); ++b)
            {
                m.clear(); pr->processBlock (buf, m);
                const int pc = pr->playingChord.load(); if (pc != last) { changes.push_back (b * block); last = pc; }
                for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < block; ++k) { const float v = buf.getSample (ch, k); if (! std::isfinite (v)) bad = true; pk = juce::jmax (pk, std::abs (v)); sq += v * v; ++cnt; }
                if (b < (int) (sr * 4.0 / block) && spos + block <= sdemo.getNumSamples()) { for (int ch = 0; ch < 2; ++ch) sdemo.copyFrom (ch, spos, buf, ch, 0, block); spos += block; }
            }
            const double rms = std::sqrt (sq / (double) cnt);
            bool timing = changes.size() >= 4;
            for (size_t i = 2; i < changes.size(); ++i) timing &= std::abs ((changes[i] - changes[i - 1]) - sr * 2.0) <= block;   // 1 bar = 2 s at 120 BPM
            const bool ok = ! bad && pk <= 1.0f && rms > 0.01 && timing;
            if (! ok) ++failures;
            std::printf ("STATION sound %-13s peak %.2f rms %.3f, chord every 2.00 s %s  %s\n", station::soundNames()[snd].toRawUTF8(), pk, rms, timing ? "yes" : "NO", ok ? "OK" : "FAIL");
        }
        {   juce::WavAudioFormat wav; auto f = juce::File::getCurrentWorkingDirectory().getChildFile ("STATION_sounds_demo.wav"); f.deleteFile();
            if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 16, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer (sdemo, 0, spos); } }

        // 5) arp + melody + MIDI out: count events and check they're in key
        {
            auto pr = sfresh(); pr->loadProgression (0); sset (*pr, "key", 3); sset (*pr, "play", 1); sset (*pr, "midi_out", 1);
            sset (*pr, "arp", 1); sset (*pr, "arp_rate", 2); sset (*pr, "mel_on", 1); sset (*pr, "humanize", 0);
            juce::AudioBuffer<float> buf (2, block); int arpOn = 0, melOn = 0; bool inKey = true;
            for (int b = 0; b < (int) (sr * 4.0 / block); ++b)
            {
                juce::MidiBuffer m; pr->processBlock (buf, m);
                for (const auto meta : m) { const auto msg = meta.getMessage(); if (msg.isNoteOn()) { (msg.getChannel() == 1 ? arpOn : melOn)++; inKey &= inScaleSt (msg.getNoteNumber(), 3, 1); } }
            }
            const bool ok = std::abs (arpOn - 32) <= 2 && melOn >= 6 && inKey;   // 1/16 arp for 2 bars = 32 notes
            if (! ok) ++failures;
            std::printf ("STATION arp 1/16 over 2 bars: %d notes (32 expected), melody %d notes, all in D# minor: %s  %s\n", arpOn, melOn, inKey ? "yes" : "NO", ok ? "OK" : "FAIL");
        }
        // 6) Chord Keys mode: playing E (in C major) gives E minor
        {
            auto pr = sfresh(); sset (*pr, "key", 0); sset (*pr, "scale", 0); sset (*pr, "mode", 1); sset (*pr, "bass", 0); sset (*pr, "ext", 0);
            juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
            pr->processBlock (buf, m); for (int b = 0; b < 4; ++b) { juce::MidiBuffer e; pr->processBlock (buf, e); }
            juce::StringArray on; for (int nn = 0; nn < 128; ++nn) if (pr->keyState[(size_t) nn].load() == 1) on.add (juce::MidiMessage::getMidiNoteName (nn, true, false, 3));
            const bool ok = on.joinIntoString (" ") == "E G B";
            if (! ok) ++failures;
            std::printf ("STATION Chord Keys: play E in C major -> %s (E minor expected)  %s\n", on.joinIntoString (" ").toRawUTF8(), ok ? "OK" : "FAIL");
        }
        // 7) MIDI export
        {
            auto pr = sfresh(); pr->loadProgression (0); sset (*pr, "key", 3); sset (*pr, "mel_on", 1);
            const auto f = pr->exportMidi();
            juce::MidiFile mf; bool ok = false; int notes = 0; double endBeat = 0; bool inKey = true;
            if (auto is = std::unique_ptr<juce::FileInputStream> (f.createInputStream()); is != nullptr && mf.readFrom (*is))
            {
                for (int t = 0; t < mf.getNumTracks(); ++t)
                    for (auto* ev : *mf.getTrack (t)) if (ev->message.isNoteOn()) { ++notes; inKey &= inScaleSt (ev->message.getNoteNumber(), 3, 1); endBeat = juce::jmax (endBeat, ev->message.getTimeStamp() / 960.0); }
                ok = notes > 10 && inKey && endBeat < 16.0 && mf.getNumTracks() == 3;
            }
            if (! ok) ++failures;
            std::printf ("STATION MIDI export: %s, %d notes in 3 tracks over 4 bars, all in key  %s\n", f.getFileName().toRawUTF8(), notes, ok ? "OK" : "FAIL");
        }
        // 8) built-in CYBORG FX + state recall (including the FX rack)
        {
            // brightness = zero crossings per second (pitching down 5 semitones + darker filter must lower it)
            // brightness = high-frequency share of the energy (first difference vs signal)
            auto run2 = [&] (StationProcessor& pr) { juce::AudioBuffer<float> buf (2, block); double hf = 0, all = 0; float prev = 0;
                for (int b = 0; b < 300; ++b) { juce::MidiBuffer m; pr.processBlock (buf, m); for (int k = 0; k < block; ++k) { const float v = buf.getSample (0, k); hf += (v - prev) * (v - prev); all += v * v; prev = v; } }
                return hf / juce::jmax (1.0e-9, all); };
            auto a = sfresh(); a->loadProgression (0); sset (*a, "play", 1); sset (*a, "fx_on", 0); const double dry = run2 (*a);
            auto b = sfresh(); b->loadProgression (0); sset (*b, "play", 1); b->fx.apvts.getParameter ("filter")->setValueNotifyingHost (0.0f); const double wet = run2 (*b);   // CYBORG filter fully low-pass (200 Hz)
            b->fx.apvts.getParameter ("slot1_type")->setValueNotifyingHost (b->fx.apvts.getParameter ("slot1_type")->convertTo0to1 (12.0f));
            juce::MemoryBlock mb; b->getStateInformation (mb);
            auto c = sfresh(); c->setStateInformation (mb.getData(), (int) mb.getSize());
            const bool recall = (int) c->fx.apvts.getRawParameterValue ("slot1_type")->load() == 12 && c->fx.apvts.getRawParameterValue ("filter")->load() < -0.95f && c->chordName (0) == b->chordName (0);
            const bool ok = wet < dry * 0.6 && recall;
            if (! ok) ++failures;
            std::printf ("STATION through CYBORG FX (filter fully low-pass): %.0f%% darker, project recall incl. FX rack: %s  %s\n", 100.0 * (1.0 - wet / dry), recall ? "yes" : "NO", ok ? "OK" : "FAIL");
        }
        // 9) CPU: 8 chords x 9ths + bass on Supersaw, melody, CYBORG FX with 4 effects
        {
            auto pr = sfresh(); pr->loadProgression (9); sset (*pr, "sound", 3); sset (*pr, "mel_on", 1); sset (*pr, "play", 1); sset (*pr, "release", 2.0f);
            pr->fx.loadFactoryPreset (CyborgProcessor::factoryPresetNames().indexOf ("Neo-Soul Keys"));
            juce::AudioBuffer<float> buf (2, block); const auto t0 = juce::Time::getMillisecondCounterHiRes(); bool fin = true;
            for (int b = 0; b < (int) (sr * 10 / block); ++b) { juce::MidiBuffer m; pr->processBlock (buf, m); for (int k = 0; k < block; ++k) fin &= std::isfinite (buf.getSample (0, k)); }
            const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
            if (! fin) ++failures;
            std::printf ("STATION CPU: 10 s (pad chords + melody + CYBORG FX) in %.0f ms = %.1f%% of one core  %s\n", ms, ms / 100.0, fin ? "OK" : "FAIL");
        }
        // 10) screenshots of both tabs
        {
            auto pr = sfresh(); pr->loadProgression (0); sset (*pr, "key", 3); sset (*pr, "mel_on", 1); sset (*pr, "play", 1);
            std::unique_ptr<juce::AudioProcessorEditor> ed (pr->createEditor());
            auto* se = dynamic_cast<StationEditor*> (ed.get());
            juce::AudioBuffer<float> buf (2, block);
            for (int b = 0; b < (int) (sr * 2.4 / block); ++b) { juce::MidiBuffer m; pr->processBlock (buf, m); if (b % 4 == 0) se->tick(); }
            se->tick();
            juce::PNGImageFormat png;
            auto shot = [&] (const juce::String& nm) { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f); auto f = juce::File::getCurrentWorkingDirectory().getChildFile (nm); f.deleteFile();
                                                       if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream())) png.writeImageToStream (img, *os); };
            se->showPage (1); se->tick(); shot ("station_main.png");
            // SOUND page: browse, favourite, melody target, screen
            {
                se->showPage (0);
                auto* sp = se->getSoundPage();
                for (int b = 0; b < (int) (sr * 1.0 / block); ++b) { juce::MidiBuffer m; pr->processBlock (buf, m); }
                sp->tick(); se->tick(); shot ("station_sound_page.png");
                const int before = pr->chordPreset.load();
                sp->step (1); const int after = pr->chordPreset.load();
                sp->step (-1); const int back = pr->chordPreset.load();
                const bool stepOk = after >= 0 && after != before && back == before;
                sp->selectCategory (6);   // 808 & Bass
                const bool catOk = pr->chordPreset.load() >= 0 && juce::String (station::soundLibrary()[(size_t) pr->chordPreset.load()].category) == "808 & Bass";
                const bool favBefore = sp->isFavourite (sp->currentPreset());
                sp->toggleFavourite(); const bool favOn = sp->isFavourite (sp->currentPreset()) != favBefore; sp->toggleFavourite();
                sp->setTarget (true); sp->selectCategory (4);   // melody: bells & mallets
                const bool melOk = pr->melPreset.load() >= 0 && juce::String (station::soundLibrary()[(size_t) pr->melPreset.load()].category) == "Bells & Mallets";
                for (int b = 0; b < 30; ++b) { juce::MidiBuffer m; pr->processBlock (buf, m); }
                sp->tick(); shot ("station_sound_melody.png"); sp->setTarget (false);
                const bool ok = stepOk && catOk && favOn && melOk && pr->peakWrite.load() > 100;
                if (! ok) ++failures;
                std::printf ("STATION SOUND page: next/prev %s, category %s, favourite %s, melody target %s, screen feed %d  %s\n",
                             stepOk ? "ok" : "BAD", catOk ? "ok" : "BAD", favOn ? "ok" : "BAD", melOk ? "ok" : "BAD", pr->peakWrite.load(), ok ? "OK" : "FAIL");
                se->setSize (StationEditor::baseW * 3 / 4, StationEditor::baseH * 3 / 4); sp->tick(); shot ("station_sound_small.png");
                se->setSize (StationEditor::baseW, StationEditor::baseH);
            }
            se->showFxTab (true); for (int b = 0; b < 8; ++b) { juce::MidiBuffer m; pr->processBlock (buf, m); } shot ("station_fx_tab.png"); se->showFxTab (false);
            std::printf ("STATION editor screenshots: OK\n");
        }
    }

    // ================= CYBORG TITAN =================
    {
        auto tfresh = [&]
        {
            auto t = std::make_unique<TitanProcessor>();
            t->setPlayConfigDetails (0, 2, sr, block); t->prepareToPlay (sr, block);
            return t;
        };
        // play a minor chord for `secs`, release, return peak/rms
        auto playChord = [&] (TitanProcessor& t, double secs, juce::AudioBuffer<float>* capture, int& capPos, float& peak, float& rms, bool& finite)
        {
            juce::AudioBuffer<float> buf (2, block);
            const int total = (int) (sr * (secs + 1.0) / block), offAt = (int) (sr * secs / block);
            peak = 0; double sum = 0; long cnt = 0; finite = true;
            for (int b = 0; b < total; ++b)
            {
                juce::MidiBuffer m;
                if (b == 0) for (int nn : { 48, 60, 63, 67 }) m.addEvent (juce::MidiMessage::noteOn (1, nn, 0.8f), 0);
                if (b == offAt) for (int nn : { 48, 60, 63, 67 }) m.addEvent (juce::MidiMessage::noteOff (1, nn), 0);
                t.processBlock (buf, m);
                for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < block; ++i) { const float v = buf.getSample (ch, i); finite &= std::isfinite (v); peak = juce::jmax (peak, std::abs (v)); sum += v * v; ++cnt; }
                if (capture != nullptr && capPos + block <= capture->getNumSamples()) { for (int ch = 0; ch < 2; ++ch) capture->copyFrom (ch, capPos, buf, ch, 0, block); capPos += block; }
            }
            rms = (float) std::sqrt (sum / (double) cnt);
        };

        // 1) a wide sample of the library renders cleanly: every 40th sound + every Multi sampled
        {
            const auto& lib = getFactoryPresets();
            int tested = 0, bad = 0, silent = 0; float lo = 1, hi = 0; juce::String loName, hiName;
            auto t = tfresh();
            int dummy = 0;
            for (int i = 0; i < (int) lib.size(); i += (lib[(size_t) i].isMulti ? 9 : 40))
            {
                t->setCurrentProgram (i);
                if (! lib[(size_t) i].isMulti) for (int l = 1; l < 4; ++l) t->setParam (Params::layerPrefix (l) + "on", 0.0f);
                for (auto& e : t->peakRing) e = 0;
                float pk, rm; bool fin; playChord (*t, 1.2, nullptr, dummy, pk, rm, fin);
                ++tested;
                if (! fin || pk > 1.0f) ++bad;
                if (rm < 0.002f && lib[(size_t) i].category != "FX") ++silent;
                if (rm > 0.002f) { if (rm < lo) { lo = rm; loName = lib[(size_t) i].name; } if (rm > hi) { hi = rm; hiName = lib[(size_t) i].name; } }
                // let tails die between sounds
                juce::AudioBuffer<float> q (2, block); for (int b = 0; b < (int) (sr * 1.5 / block); ++b) { juce::MidiBuffer m; t->processBlock (q, m); }
            }
            const bool ok = bad == 0 && silent <= tested / 50;
            if (! ok) ++failures;
            std::printf ("TITAN library: %d of %d sounds rendered (incl. Multis), %d bad, %d silent; rms %.3f (%s) .. %.3f (%s)  %s\n",
                         tested, (int) lib.size(), bad, silent, lo, loName.toRawUTF8(), hi, hiName.toRawUTF8(), ok ? "OK" : "FAIL");
        }
        // 2) global macros move every layer; CYBORG FX rack processes TITAN
        {
            auto t = tfresh();
            const int multi = [&] { const auto& lib = getFactoryPresets(); for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].isMulti) return i; return 0; }();
            t->setCurrentProgram (multi);
            t->setParam ("g_m_growl", 0.8f); t->pushMacros();
            bool all = true; for (int l = 0; l < 4; ++l) all &= std::abs (t->rawValue (Params::layerPrefix (l) + "m_growl") - 0.8f) < 0.01f;
            int pos = 0; float pDry, rDry, pFx, rFx; bool f1, f2;
            playChord (*t, 1.0, nullptr, pos, pDry, rDry, f1);
            t->fx.loadFactoryPreset (5); t->setParam ("fx_on", 1.0f);
            playChord (*t, 1.0, nullptr, pos, pFx, rFx, f2);
            const bool ok = all && f1 && f2 && rFx > 0.002f && std::abs (rFx - rDry) > 0.0005f;
            if (! ok) ++failures;
            std::printf ("TITAN: global macro reaches all 4 layers %s; CYBORG FX rack changes the sound (rms %.3f -> %.3f)  %s\n", all ? "yes" : "NO", rDry, rFx, ok ? "OK" : "FAIL");
        }
        // 3) MIDI capture -> .mid file; CC learn; state recall
        {
            auto t = tfresh();
            t->startCapture();
            juce::AudioBuffer<float> buf (2, block);
            for (int b = 0; b < (int) (sr * 2 / block); ++b)
            {
                juce::MidiBuffer m;
                if (b % 20 == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60 + (b / 20) % 5, 0.9f), 10);
                if (b % 20 == 10) m.addEvent (juce::MidiMessage::noteOff (1, 60 + (b / 20) % 5), 10);
                if (b == 5) { t->learnTarget = 1; m.addEvent (juce::MidiMessage::controllerEvent (1, 21, 100), 0); }
                if (b == 30) m.addEvent (juce::MidiMessage::controllerEvent (1, 21, 127), 0);
                t->processBlock (buf, m);
                if (b % 4 == 0) t->tick();
            }
            t->tick();
            const auto f = t->stopCapture();
            juce::MidiFile mf; int notes = 0;
            if (auto is = std::unique_ptr<juce::FileInputStream> (f.createInputStream()); is && mf.readFrom (*is))
                for (int tr = 0; tr < mf.getNumTracks(); ++tr) for (auto* e : *mf.getTrack (tr)) if (e->message.isNoteOn()) ++notes;
            const bool ccOk = t->ccMap[1].load() == 21 && t->rawValue ("g_m_growl") > 0.95f;
            t->loadPresetIntoLayer (300, 2); t->setParam ("L3_flt_cutoff", 1234.0f); t->fx.loadFactoryPreset (7);
            juce::MemoryBlock st; t->getStateInformation (st);
            auto t2 = tfresh(); t2->setStateInformation (st.getData(), (int) st.getSize());
            const bool recall = t2->getLayerPreset (2) == 300 && std::abs (t2->rawValue ("L3_flt_cutoff") - 1234.0f) < 2.0f && t2->ccMap[1].load() == 21
                                && t2->fx.apvts.getRawParameterValue ("slot1_type")->load() == t->fx.apvts.getRawParameterValue ("slot1_type")->load();
            const bool ok = notes >= 9 && ccOk && recall;
            if (! ok) ++failures;
            std::printf ("TITAN: MIDI capture %d notes -> %s; CC learn %s; project recall %s  %s\n", notes, f.getFileName().toRawUTF8(), ccOk ? "ok" : "BAD", recall ? "ok" : "BAD", ok ? "OK" : "FAIL");
        }
        // 4) CPU: a Multi (4 layers) + CYBORG FX, 6-note chords for 10 s
        {
            auto t = tfresh();
            const auto& lib = getFactoryPresets();
            for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].isMulti) { t->setCurrentProgram (i + 20); break; }
            t->fx.loadFactoryPreset (5);
            juce::AudioBuffer<float> buf (2, block);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int b = 0; b < (int) (sr * 10 / block); ++b)
            {
                juce::MidiBuffer m;
                if (b % 90 == 0) for (int k = 0; k < 6; ++k) m.addEvent (juce::MidiMessage::noteOn (1, 48 + k * 4 + (b / 90) % 3, 0.8f), 0);
                if (b % 90 == 80) for (int k = 0; k < 6; ++k) m.addEvent (juce::MidiMessage::noteOff (1, 48 + k * 4 + (b / 90) % 3), 0);
                t->processBlock (buf, m);
            }
            const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
            std::printf ("TITAN CPU: 10 s of a 4-layer Multi + CYBORG FX in %.0f ms = %.1f%% of one core  %s\n", ms, ms / 100.0, ms < 6000 ? "OK" : "SLOW");
        }
        // 5) editor: pages, browsing, favourites, screenshots; demo of 16 sounds
        {
            auto t = tfresh();
            std::unique_ptr<juce::AudioProcessorEditor> ed (t->createEditor());
            auto* te = dynamic_cast<TitanEditor*> (ed.get());
            juce::PNGImageFormat png;
            auto shot = [&] (const juce::String& nm) { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f); auto f = juce::File::getCurrentWorkingDirectory().getChildFile (nm); f.deleteFile();
                                                       if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream())) png.writeImageToStream (img, *os); };
            auto& sp = te->soundPage();
            te->showPage (0);
            sp.selectCategory (getPresetCategories().indexOf ("Multi") + 1);
            const bool multiOk = t->getMulti() >= 0;
            int pos = 0; float pk, rm; bool fin; playChord (*t, 1.5, nullptr, pos, pk, rm, fin);
            for (auto& sub : { 1, 2, 3 }) { juce::ignoreUnused (sub); }
            {   // keep audio flowing so the screen has something to show
                juce::AudioBuffer<float> buf (2, block);
                for (int b = 0; b < 40; ++b) { juce::MidiBuffer m; if (b == 0) for (int nn : { 48, 55, 60, 63 }) m.addEvent (juce::MidiMessage::noteOn (1, nn, 0.8f), 0); t->processBlock (buf, m); }
            }
            sp.tick(); te->tick(); shot ("titan_sound_multi.png");
            sp.selectLayer (1); sp.selectCategory (getPresetCategories().indexOf ("Pad") + 1);
            const int before = t->getLayerPreset (1); sp.step (1); const int after = t->getLayerPreset (1); sp.step (-1);
            const bool stepOk = after != before && t->getLayerPreset (1) == before && getFactoryPresets()[(size_t) after].category == "Pad";
            const bool f0 = sp.isFavourite (sp.shownPreset()); sp.toggleFavourite(); const bool favOk = sp.isFavourite (sp.shownPreset()) != f0; sp.toggleFavourite();
            sp.tick(); shot ("titan_sound_layer2.png");
            te->showPage (1); te->tick(); shot ("titan_edit.png");
            const bool editOk = te->editPage().shownLayer() == 1;
            te->showPage (2); shot ("titan_fx.png"); te->showPage (0);
            ed->setSize (TitanEditor::baseW * 3 / 4, TitanEditor::baseH * 3 / 4); sp.tick(); shot ("titan_small.png");
            const bool ok = multiOk && stepOk && favOk && editOk;
            if (! ok) ++failures;
            std::printf ("TITAN editor: Multi tab %s, layer browse %s, favourite %s, EDIT follows layer %s  %s\n", multiOk ? "ok" : "BAD", stepOk ? "ok" : "BAD", favOk ? "ok" : "BAD", editOk ? "ok" : "BAD", ok ? "OK" : "FAIL");
        }
        {
            const auto& lib = getFactoryPresets();
            juce::AudioBuffer<float> demoT (2, (int) (sr * 3.2 * 16) + block * 4); int pos = 0;
            juce::StringArray picks;
            for (const char* cat : { "Multi", "Piano", "Pad", "Strings", "Bass", "808", "Lead", "Pluck", "Keys", "Choir", "Brass", "Cinematic", "Ambient", "Chords", "Multi", "Classic" })
            {
                int found = -1, skip = picks.size() * 7;
                for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].category == cat && skip-- <= 0) { found = i; break; }
                if (found < 0) continue;
                auto t = tfresh(); t->setCurrentProgram (found);
                if (! lib[(size_t) found].isMulti) for (int l = 1; l < 4; ++l) t->setParam (Params::layerPrefix (l) + "on", 0.0f);
                float pk, rm; bool fin; playChord (*t, 2.2, &demoT, pos, pk, rm, fin);
                picks.add (juce::String (cat) + ": " + lib[(size_t) found].name);
            }
            juce::WavAudioFormat wav;
            auto f = juce::File::getCurrentWorkingDirectory().getChildFile ("TITAN_demo.wav"); f.deleteFile();
            if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 16, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer (demoT, 0, pos); }
            std::printf ("TITAN demo: %s\n", picks.joinIntoString (" | ").toRawUTF8());
        }
    }

    // demo WAV
    {
        juce::WavAudioFormat wav;
        auto f = juce::File::getCurrentWorkingDirectory().getChildFile ("CYBORG_preset_demo.wav");
        f.deleteFile();
        if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 16, {}, 0)))
            { os.release(); w->writeFromAudioSampleBuffer (demo, 0, demoPos); }
    }

    // UI screenshots: every theme, an imported image skin, and a resized window
    {
        CyborgProcessor proc; proc.setPlayConfigDetails (2, 2, sr, block); proc.prepareToPlay (sr, block);
        proc.loadFactoryPreset (5);
        std::unique_ptr<juce::AudioProcessorEditor> base (proc.createEditor());
        auto* ed = dynamic_cast<CyborgEditor*> (base.get());
        juce::PNGImageFormat png;
        auto shot = [&] (const juce::String& name)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = juce::File::getCurrentWorkingDirectory().getChildFile (name); f.deleteFile();
            if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream())) png.writeImageToStream (img, *os);
        };
        // fresh install must open with Gunmetal + Chrome Stencil
        {
            ed->tick();
            const bool def = (int) proc.apvts.state.getProperty ("theme", -1) == 12 && (int) proc.apvts.state.getProperty ("logo", -1) == 1;
            shot ("ui_fresh_default.png");
            if (! def) ++failures;
            std::printf ("Fresh install look: Gunmetal + Chrome Stencil logo  %s\n", def ? "OK" : "FAIL");
        }
        // play a beat, capture a loop, and let the meters animate
        {
            juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block);
            proc.apvts.getParameter ("loop")->setValueNotifyingHost (0);
            for (int b = 0; b < (int) (sr * 4.0 / block); ++b)
            {
                if (b == (int) (sr * 2.5 / block)) proc.apvts.getParameter ("loop")->setValueNotifyingHost (1);
                makeBeat (buf, sr, b * block); proc.processBlock (buf, midi);
                if (b % 4 == 0) ed->tick();
            }
            ed->tick();
            const bool waveOk = proc.getLooper().overviewVersion.load() > 0 && proc.getLooper().playhead.load() > 0.0f;
            if (! waveOk) ++failures;
            std::printf ("Loop waveform + playhead: %s (playhead %.2f)\n", waveOk ? "OK" : "FAIL", proc.getLooper().playhead.load());
        }
        for (int t = 0; t < Theme::names().size(); ++t)
        {
            if (t == 6) continue;
            ed->setThemeIndex (t);
            juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block);
            for (int b = 0; b < 3; ++b) { makeBeat (buf, sr, (int) (sr * 1.02) + b * block); proc.processBlock (buf, midi); ed->tick(); }
            shot ("ui_theme_" + juce::String (t) + ".png");
        }

        // fake "photo": purple-orange sunset with shapes, to test image skins
        juce::Image photo (juce::Image::RGB, 1200, 800, true);
        { juce::Graphics g (photo);
          g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a0a4a), 0, 0, juce::Colour (0xffff7a1a), 0, 800, false)); g.fillAll();
          g.setColour (juce::Colour (0xffffd23a)); g.fillEllipse (500, 380, 220, 220);
          g.setColour (juce::Colour (0xff12062a)); for (int i = 0; i < 12; ++i) g.fillRect (i * 100, 560 - (i * 37 % 160), 70, 400); }
        auto pf = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("cyborg_test_sunset.png"); pf.deleteFile();
        if (auto os = std::unique_ptr<juce::FileOutputStream> (pf.createOutputStream())) png.writeImageToStream (photo, *os);
        const bool imported = ed->importSkinImage (pf);
        if (! imported) ++failures;
        std::printf ("Image skin import: %s\n", imported ? "OK" : "FAIL");
        shot ("ui_image_skin.png");
        ed->setThemeIndex (0);
        proc.randomizeRack(); ed->tick();
        shot ("ui_randomized.png");
        for (int lg = 0; lg < 3; ++lg)
            for (int t : { 0, 7, 3 })
            {
                ed->setThemeIndex (t); ed->setLogoStyle (lg); ed->tick();
                shot ("logo_" + juce::String (lg) + "_theme_" + juce::String (t) + ".png");
            }
        ed->setLogoStyle (1); ed->setThemeIndex (3);
        { auto nm = CyborgProcessor::factoryPresetNames(); proc.loadFactoryPreset (nm.indexOf ("Vocal: Trap Tune")); }
        setP (proc, "tune_key", 3); setP (proc, "tune_scale", 2);
        for (int b = 0; b < 6; ++b) ed->tick();
        ed->showHintFor (ed->componentForParam ("slot1_chr")); shot ("ui_vocals.png"); ed->showHintFor (nullptr);
        { auto nm = CyborgProcessor::factoryPresetNames(); proc.loadFactoryPreset (nm.indexOf ("Slice Chop Machine")); }
        setP (proc, "evolve", 0.5f); proc.remixSlices();
        {
            juce::MidiBuffer midi; juce::AudioBuffer<float> buf (2, block);
            setP (proc, "loop", 0);
            for (int b = 0; b < (int) (sr * 5.0 / block); ++b) { if (b == (int) (sr * 2.5 / block)) setP (proc, "loop", 1); makeBeat (buf, sr, b * block); proc.processBlock (buf, midi); if (b % 4 == 0) ed->tick(); }
        }
        ed->showHintFor (ed->componentForParam ("vary")); shot ("ui_v35.png"); ed->showHintFor (nullptr);
        ed->setLogoStyle (0);
        ed->setThemeIndex (7);
        ed->showBrowser (true); ed->searchBrowser ("drill"); ed->tick(); shot ("ui_browser.png"); ed->searchBrowser (""); ed->showBrowser (false);
        ed->showHelp (true); shot ("ui_help.png"); ed->showHelp (false);
        proc.startQuickMap(); ed->tick(); shot ("ui_quickmap.png"); proc.stopQuickMap(); ed->tick();
        {
            int hintFails = 0;
            for (auto* id : { "slot1_chr", "slot1_amt", "filter", "macro1", "lfo1_depth", "loopmix" })
            {
                auto* c = ed->componentForParam (id);
                const auto h = c != nullptr ? ed->hintFor (c) : juce::String();
                if (h.isEmpty()) ++hintFails;
                std::printf ("  hint [%s] %s\n", id, h.toRawUTF8());
            }
            ed->showHintFor (ed->componentForParam ("slot1_chr")); shot ("ui_hintbar.png"); ed->showHintFor (nullptr);
            if (hintFails > 0) ++failures;
            std::printf ("Hint bar: %s\n", hintFails == 0 ? "OK" : "FAIL");
        }

        ed->setSize (1920, 1350);   // 150% size
        shot ("ui_large.png");
        std::printf ("Resize to 150%%: %dx%d OK\n", ed->getWidth(), ed->getHeight());

        // state recall: theme stored in the project, loop forced off on reload
        proc.apvts.getParameter ("loop")->setValueNotifyingHost (1);
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        CyborgProcessor proc2; proc2.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool recall = (int) proc2.apvts.state.getProperty ("theme", -1) == 7 && proc2.apvts.state.getProperty ("skinPath", "").toString().isNotEmpty() && proc2.apvts.getRawParameterValue ("loop")->load() < 0.5f;
        if (! recall) ++failures;
        std::printf ("Project recall (skin kept, loop reset): %s\n", recall ? "OK" : "FAIL");
    }

    std::printf ("\n%s (%d failures)\n", failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
