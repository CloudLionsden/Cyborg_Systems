#include "StationProcessor.h"
#include "StationEditor.h"

const juce::StringArray StationProcessor::rhythmNames { "Hold", "Quarters", "Offbeat Stabs", "Trap Stabs", "Drill Bounce", "Afro Groove", "Half Notes", "Eighths" };
const juce::StringArray StationProcessor::arpNames { "Off", "Up", "Down", "Up-Down", "Random", "Chord Pulse" };
const juce::StringArray StationProcessor::arpRates { "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const juce::StringArray StationProcessor::chordLengths { "1/2 bar", "1 bar", "2 bars" };
static const int arpTicks[] { 12, 8, 6, 4, 3 };
static const char* rhythmPatterns[] { "x...............", "x...x...x...x...", "..x...x...x...x.", "x..x..x...x..x..", "x..x..x...x.x...",
                                      "x..x..x.x.x..x..", "x.......x.......", "x.x.x.x.x.x.x.x." };

juce::AudioProcessorValueTreeState::ParameterLayout StationProcessor::createLayout()
{
    using namespace juce;
    cyborg::LayoutBuilder l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + "%"; });
    auto secs = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? String (roundToInt (v * 1000)) + " ms" : String (v, 2) + " s"; });
    StringArray degreesList { "I", "II", "III", "IV", "V", "VI", "VII" };

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", station::noteNames(), 3));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", station::scaleNames(), 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "genre", 1 }, "Genre", station::genres(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "prog_len", 1 }, "Chords", StringArray { "4 chords", "8 chords" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "chord_len", 1 }, "Chord Length", chordLengths, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "ext", 1 }, "Chord Type", station::extNames(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "voicing", 1 }, "Voicing", station::voicingNames(), 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "smooth", 1 }, "Smooth Voice Leading", true));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "octave", 1 }, "Octave", -2, 2, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bass", 1 }, "Bass Note", true));
    for (int i = 0; i < maxChords; ++i)
    {
        static const int def[8] { 0, 5, 6, 4, 0, 3, 5, 4 };
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { slotParam ("deg", i), 1 }, "Chord " + String (i + 1) + " Degree", degreesList, def[i]));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { slotParam ("qual", i), 1 }, "Chord " + String (i + 1) + " Quality", station::qualityNames(), 0));
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Play Mode", StringArray { "Progression", "Chord Keys" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "play", 1 }, "Play", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "strum", 1 }, "Strum", NormalisableRange<float> (0.f, 1.f), 0.1f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rhythm", 1 }, "Rhythm", rhythmNames, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "arp", 1 }, "Arp", arpNames, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "arp_rate", 1 }, "Arp Rate", arpRates, 2));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "arp_oct", 1 }, "Arp Octaves", 1, 3, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Gate", NormalisableRange<float> (0.1f, 1.f), 0.9f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing", NormalisableRange<float> (0.f, 0.6f), 0.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "humanize", 1 }, "Humanize", NormalisableRange<float> (0.f, 1.f), 0.25f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sound", 1 }, "Sound", station::soundNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone", NormalisableRange<float> (0.f, 1.f), 0.55f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "character", 1 }, "Character", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack", NormalisableRange<float> (0.001f, 2.f, 0.0f, 0.35f), 0.005f, secs));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release", NormalisableRange<float> (0.02f, 4.f, 0.0f, 0.4f), 0.6f, secs));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width", NormalisableRange<float> (0.f, 1.f), 0.6f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Chord Volume", NormalisableRange<float> (0.f, 1.f), 0.8f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 }, "Drive", NormalisableRange<float> (0.f, 1.f), 0.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "glide", 1 }, "Glide", NormalisableRange<float> (0.f, 0.5f), 0.f, secs));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "sound_oct", 1 }, "Sound Octave", -2, 2, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "fx_lock", 1 }, "FX Lock", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mel_tone", 1 }, "Melody Tone", NormalisableRange<float> (0.f, 1.f), 0.6f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mel_char", 1 }, "Melody Character", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mel_release", 1 }, "Melody Release", NormalisableRange<float> (0.02f, 4.f, 0.0f, 0.4f), 0.4f, secs));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mel_drive", 1 }, "Melody Drive", NormalisableRange<float> (0.f, 1.f), 0.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mel_glide", 1 }, "Melody Glide", NormalisableRange<float> (0.f, 0.5f), 0.f, secs));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "mel_soct", 1 }, "Melody Sound Octave", -2, 2, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mel_on", 1 }, "Melody", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mel_sound", 1 }, "Melody Sound", station::soundNames(), 4));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mel_density", 1 }, "Melody Density", NormalisableRange<float> (0.f, 1.f), 0.45f, pct));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "mel_octave", 1 }, "Melody Octave", -1, 2, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mel_volume", 1 }, "Melody Volume", NormalisableRange<float> (0.f, 1.f), 0.7f, pct));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "fx_on", 1 }, "CYBORG FX", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "midi_out", 1 }, "MIDI Out", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master", NormalisableRange<float> (-24.f, 6.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    return l.build ({ "play", "tone", "character", "strum", "gate", "volume", "mel_volume", "master",
                      "key", "scale", "sound", "rhythm", "arp", "arp_rate", "swing", "humanize" });
}

StationProcessor::StationProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATION", createLayout())
{
    for (auto& k : keyState) k = 0;
    loadProgression (0);
    for (int i = 0; i < (int) station::soundLibrary().size(); ++i)
    {
        if (juce::String (station::soundLibrary()[(size_t) i].name) == "Midnight Grand") loadSoundPreset (i, false);
        if (juce::String (station::soundLibrary()[(size_t) i].name) == "Drill Bells") loadSoundPreset (i, true);
    }
}

bool StationProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void StationProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    synth.prepare (sampleRate);
    fx.setPlayConfigDetails (2, 2, sampleRate, samplesPerBlock);
    fx.prepareToPlay (sampleRate, samplesPerBlock);
    fxBuf.setSize (2, samplesPerBlock);
    for (auto& e : pending) e.used = false;
    lastTick = -1; wasRunning = false; internalPpq = 0; lastPpq = -1;
    builtVersion = 0;
}

station::SoundParams StationProcessor::soundParams (bool mel) const
{
    station::SoundParams sp;
    sp.sound = (int) p (mel ? "mel_sound" : "sound");
    sp.tone = p (mel ? "mel_tone" : "tone"); sp.character = p (mel ? "mel_char" : "character");
    sp.attack = mel ? 0.003f : p ("attack"); sp.release = p (mel ? "mel_release" : "release");
    sp.width = p ("width");
    sp.volume = (mel ? p ("mel_volume") : p ("volume")) * juce::Decibels::decibelsToGain ((mel ? melGainDb : chordGainDb).load());
    sp.drive = p (mel ? "mel_drive" : "drive"); sp.glide = p (mel ? "mel_glide" : "glide"); sp.octave = (int) p (mel ? "mel_soct" : "sound_oct");
    return sp;
}

void StationProcessor::loadSoundPreset (int idx, bool mel)
{
    const auto& lib = station::soundLibrary();
    if (! juce::isPositiveAndBelow (idx, (int) lib.size())) return;
    const auto& sp = lib[(size_t) idx];
    auto set = [this] (const juce::String& id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    if (mel)
    {
        set ("mel_sound", (float) sp.engine); set ("mel_tone", sp.tone); set ("mel_char", sp.character); set ("mel_release", juce::jmin (0.8f, sp.release));
        set ("mel_drive", sp.drive); set ("mel_glide", sp.glide); set ("mel_soct", (float) sp.octave);
        melPreset = idx; melGainDb = sp.gainDb;
        apvts.state.setProperty ("melPreset", idx, nullptr);
        return;
    }
    set ("sound", (float) sp.engine); set ("tone", sp.tone); set ("character", sp.character); set ("attack", sp.attack); set ("release", sp.release);
    set ("width", sp.width); set ("drive", sp.drive); set ("glide", sp.glide); set ("sound_oct", (float) sp.octave);
    chordPreset = idx; chordGainDb = sp.gainDb;
    apvts.state.setProperty ("chordPreset", idx, nullptr);
    if (p ("fx_lock") < 0.5f)
    {   // each sound comes with its own CYBORG FX chain (FX LOCK keeps yours)
        auto fset = [this] (const juce::String& id, float v) { if (auto* r = fx.apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
        for (int s = 0; s < CyborgProcessor::numSlots; ++s)
        {
            const bool used = s < 3 && sp.fx[(size_t) s].type > 0;
            fset (CyborgProcessor::slotId (s, "type"), used ? (float) sp.fx[(size_t) s].type : 0.0f);
            fset (CyborgProcessor::slotId (s, "amt"), used ? sp.fx[(size_t) s].amt : 0.5f);
            fset (CyborgProcessor::slotId (s, "chr"), used ? sp.fx[(size_t) s].chr : 0.5f);
            fset (CyborgProcessor::slotId (s, "on"), 1.0f); fset (CyborgProcessor::slotId (s, "mix"), 1.0f);
            fset (CyborgProcessor::slotId (s, "seq"), 0.0f); fset (CyborgProcessor::slotId (s, "solo"), 0.0f);
        }
        for (auto* id : { "filter", "evolve", "vary", "pan", "slice_on" }) fset (id, 0.0f);
        fset ("mix", 1.0f); fset ("width", 1.0f); fset ("out", 0.0f); fset ("routing", 0.0f);
    }
}

void StationProcessor::buildHarmony (std::array<station::Chord, maxChords>& outChords, station::Melody& outMel) const
{
    const int key = (int) p ("key"), scale = (int) p ("scale"), ext = (int) p ("ext"), voicing = (int) p ("voicing"), oct = (int) p ("octave");
    const bool smooth = p ("smooth") > 0.5f, bass = p ("bass") > 0.5f;
    const int n = numChords();
    for (int i = 0; i < maxChords; ++i)
    {
        const station::Chord* prev = i > 0 ? &outChords[(size_t) (i - 1)] : nullptr;
        if (i == 0 && smooth && n > 1)
        {   // voice chord 1 against the last chord so the loop point is smooth too
            const auto last = station::voiceChord (key, scale, (int) pi (slotParam ("deg", n - 1)), (int) pi (slotParam ("qual", n - 1)), ext, oct, 0, false, nullptr, false);
            outChords[0] = station::voiceChord (key, scale, (int) pi (slotParam ("deg", 0)), (int) pi (slotParam ("qual", 0)), ext, oct, voicing, bass, &last, true);
        }
        else outChords[(size_t) i] = station::voiceChord (key, scale, (int) pi (slotParam ("deg", i)), (int) pi (slotParam ("qual", i)), ext, oct, voicing, bass, prev, smooth);
    }
    static const int beatsPerChord[] { 2, 4, 8 };
    station::makeMelody (outMel, melodySeed, p ("mel_density"), beatsPerChord[(int) p ("chord_len")] * 4, n, outChords.data(), key, scale, (int) p ("mel_octave"));
}

void StationProcessor::rebuildIfNeeded()
{
    // cheap fingerprint of every setting that shapes the harmony
    juce::int64 h = melodySeed;
    for (auto* id : { "key", "scale", "prog_len", "chord_len", "ext", "voicing", "smooth", "octave", "bass", "mel_density", "mel_octave" })
        h = h * 31 + (juce::int64) (p (id) * 1000.0f);
    for (int i = 0; i < maxChords; ++i) h = h * 31 + (juce::int64) pi (slotParam ("deg", i)) * 7 + (juce::int64) pi (slotParam ("qual", i));
    if (h == builtVersion) return;
    builtVersion = h;
    buildHarmony (chords, melody);
    for (int i = 0; i < maxChords; ++i) for (int k = 0; k < 8; ++k) chordView[(size_t) i][(size_t) k] = k < chords[(size_t) i].count ? chords[(size_t) i].n[(size_t) k] : -1;
}

// Everything that starts on one 1/24-beat tick. Used live AND for MIDI export, so the export matches what you hear.
int StationProcessor::eventsAtTick (long long tick, const station::Chord& chord, int chordIdx, bool includeMelody, double strumBeats, const station::Melody& mel, Ev* out, int maxOut) const
{
    static const int beatsPerChord[] { 2, 4, 8 };
    const int chordTicks = beatsPerChord[(int) p ("chord_len")] * ticksPerBeat;
    const long long tInChord = tick % chordTicks;
    const int arp = (int) p ("arp"), rhythm = (int) p ("rhythm");
    const float gate = p ("gate"), swing = p ("swing"), human = p ("humanize");
    const double beat = (double) tick / ticksPerBeat;
    int count = 0;
    auto hashRnd = [] (long long a, int b) { juce::uint32 x = (juce::uint32) (a * 2654435761u) ^ (juce::uint32) (b * 40503u); x ^= x >> 13; x *= 0x5bd1e995; x ^= x >> 15; return (float) (x % 10000) / 10000.0f; };
    auto swingOf = [&] (long long t) { const long long s16 = t / 6; return (t % 6 == 0 && (s16 % 2) == 1) ? swing * 0.25 : 0.0; };   // late 16ths
    auto velOf = [&] (long long t, int k) { const bool down = (t % (ticksPerBeat * 4)) == 0; return juce::jlimit (0.2f, 1.0f, (down ? 0.92f : 0.8f) + (hashRnd (t, k) - 0.5f) * 0.3f * human); };
    auto timeJit = [&] (long long t, int k) { return (hashRnd (t, k + 99) - 0.5f) * 0.02 * human; };

    if (arp == 0)
    {
        const char* pat = rhythmPatterns[juce::jlimit (0, 7, rhythm)];
        bool hit = false; double len = 0;
        if (rhythm == 0) { hit = tInChord == 0; len = chordTicks / (double) ticksPerBeat * gate + (gate >= 0.99f ? 0.05 : 0.0); }
        else if (tick % 6 == 0)
        {
            const int step = (int) ((tick / 6) % 16);
            if (pat[step] == 'x')
            {
                hit = true; int nxt = 1; while (nxt < 16 && pat[(step + nxt) % 16] != 'x') ++nxt;
                len = nxt * 0.25 * gate;
            }
        }
        const int playCount = (int) p ("sound") == 8 ? juce::jmin (1, chord.count) : chord.count;   // 808: just the bass note
        if (hit)
            for (int i = 0; i < playCount && count < maxOut; ++i)
            {
                const double start = beat + swingOf (tick) + strumBeats * i + timeJit (tick, i);
                out[count++] = { juce::jmax (0.0, start), beat + len, chord.n[(size_t) i], velOf (tick, i) * (i == 0 && chord.count > 3 ? 0.85f : 1.0f), false };
            }
    }
    else
    {
        const int rt = arpTicks[(int) p ("arp_rate")];
        if (tick % rt == 0)
        {
            const int octs = (int) p ("arp_oct"), total = chord.count * octs;
            const long long idx = (tInChord / rt);
            int pick = 0;
            switch (arp)
            {
                case 1: pick = (int) (idx % total); break;
                case 2: pick = total - 1 - (int) (idx % total); break;
                case 3: { const int span = juce::jmax (1, 2 * total - 2); const int q = (int) (idx % span); pick = q < total ? q : span - q; break; }
                case 4: pick = (int) (hashRnd (tick, 7) * total) % juce::jmax (1, total); break;
                default: pick = -1; break;   // chord pulse
            }
            const double len = rt / (double) ticksPerBeat * gate;
            if (pick < 0)
            { for (int i = 0; i < chord.count && count < maxOut; ++i) out[count++] = { beat + swingOf (tick), beat + len, chord.n[(size_t) i], velOf (tick, i), false }; }
            else if (total > 0)
            {
                const int note = chord.n[(size_t) (pick % chord.count)] + 12 * (pick / chord.count);
                out[count++] = { beat + swingOf (tick) + timeJit (tick, 0), beat + len, note, velOf (tick, 0), false };
            }
        }
    }

    if (includeMelody && tick % 6 == 0 && count < maxOut)
    {
        const int step = (int) (tInChord / 6);
        const int ci = juce::jlimit (0, station::Melody::maxChords - 1, chordIdx);
        if (step < station::Melody::maxSteps)
        {
            const int note = mel.note[(size_t) ci][(size_t) step];
            if (note >= 0)
                out[count++] = { beat + swingOf (tick) + timeJit (tick, 3), beat + mel.len[(size_t) ci][(size_t) step] * 0.25 * juce::jmax (0.5f, gate), note, velOf (tick, 50) * 0.95f, true };
        }
    }
    return count;
}

void StationProcessor::queue (const Ev& e)
{
    for (auto& x : pending) if (! x.used) { x = e; x.used = true; x.started = false; return; }
}

void StationProcessor::flushAll (juce::MidiBuffer* midiOut, int offset)
{
    for (auto& x : pending)
        if (x.used)
        {
            if (x.started) { synth.noteOff (x.note, x.melody); keyState[(size_t) juce::jlimit (0, 127, x.note)] = 0;
                             if (midiOut) midiOut->addEvent (juce::MidiMessage::noteOff (x.melody ? 2 : 1, x.note), offset); }
            x.used = false;
        }
}

void StationProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n == 0) return;
    rebuildIfNeeded();
    const bool midiOutOn = p ("midi_out") > 0.5f;
    juce::MidiBuffer out;

    // ---- incoming MIDI: held keys ----
    const int key = (int) p ("key"), scale = (int) p ("scale");
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) { if (! held[(size_t) m.getNoteNumber()]) ++heldCount; held[(size_t) m.getNoteNumber()] = true; }
        else if (m.isNoteOff()) { if (held[(size_t) m.getNoteNumber()]) --heldCount; held[(size_t) m.getNoteNumber()] = false; }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { held.fill (false); heldCount = 0; }
    }
    heldCount = juce::jmax (0, heldCount);

    // ---- clock: host when playing, otherwise our own ----
    double bpm = 120.0, ppq = -1; bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (hostPlaying) if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    bpm = juce::jlimit (40.0, 300.0, bpm);
    const bool chordKeys = p ("mode") > 0.5f;
    const bool wantRun = chordKeys ? heldCount > 0 : (p ("play") > 0.5f || heldCount > 0);
    if (! wantRun) internalPpq = 0;
    const double startPpq = ppq >= 0 ? ppq : internalPpq;
    const double blockBeats = n / sr * bpm / 60.0;
    if (! wantRun && wasRunning) { flushAll (midiOutOn ? &out : nullptr, 0); synth.allOff(); lastTick = -1; playingChord = -1; }
    if (wantRun && lastPpq >= 0 && (startPpq < lastPpq - 0.01 || startPpq > lastPpq + blockBeats + 0.5)) { flushAll (midiOutOn ? &out : nullptr, 0); lastTick = (long long) std::ceil (startPpq * ticksPerBeat) - 1; }   // host jumped
    if (wantRun && ! wasRunning) lastTick = (long long) std::ceil (startPpq * ticksPerBeat) - 1;
    wasRunning = wantRun;

    // chord for Chord Keys mode: the lowest held key, snapped into the scale, becomes a diatonic chord
    if (chordKeys && heldCount > 0)
    {
        int low = -1; for (int i = 0; i < 128; ++i) if (held[(size_t) i]) { low = i; break; }
        int best = 0, bd = 99;
        for (int d = 0; d < 7; ++d) { const int pc = (key + station::degreeSemi (scale, d)) % 12, dist = std::min (std::abs (low % 12 - pc), 12 - std::abs (low % 12 - pc)); if (dist < bd) { bd = dist; best = d; } }
        keysChord = station::voiceChord (key, scale, best, 0, (int) p ("ext"), (low / 12) - 4, (int) p ("voicing"), p ("bass") > 0.5f, nullptr, false);
    }

    // ---- schedule events tick by tick, then play them in 32-sample slices ----
    static const int beatsPerChord[] { 2, 4, 8 };
    const int chordTicks = beatsPerChord[(int) p ("chord_len")] * ticksPerBeat;
    const double strumBeats = p ("strum") * 0.12 * bpm / 60.0;   // up to 120 ms between notes
    const bool melOn = p ("mel_on") > 0.5f && ! chordKeys;
    const auto spChord = soundParams (false), spMel = soundParams (true);
    if (wantRun)
    {
        const long long endTick = (long long) std::floor ((startPpq + blockBeats) * ticksPerBeat);
        Ev evs[24];
        for (long long t = lastTick + 1; t <= endTick; ++t)
        {
            const int ci = (int) ((t / chordTicks) % numChords());
            const station::Chord& ch = chordKeys ? keysChord : chords[(size_t) ci];
            if (! chordKeys) playingChord = ci;
            const int c = eventsAtTick (t, ch, ci, melOn, strumBeats, melody, evs, 24);
            for (int k = 0; k < c; ++k) queue (evs[k]);
        }
        lastTick = juce::jmax (lastTick, endTick);
    }
    if (chordKeys && heldCount == 0) playingChord = -1;

    // audition (clicking a chord card)
    if (const int a = auditionSlot.load(); a != auditionPlaying)
    {
        for (int i = 0; i < auditionCount; ++i) { synth.noteOff (auditionNotes[(size_t) i], false); keyState[(size_t) auditionNotes[(size_t) i]] = 0; }
        auditionCount = 0;
        if (a >= 0)
            for (int i = 0; i < chords[(size_t) a].count; ++i)
            {
                const int nn = chords[(size_t) a].n[(size_t) i];
                synth.noteOn (nn, 0.85f, spChord, false, (int) (i * p ("strum") * 0.012 * sr)); auditionNotes[(size_t) auditionCount++] = nn; keyState[(size_t) nn] = 1;
            }
        auditionPlaying = a;
    }

    auto* L = buffer.getWritePointer (0); auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (fxBuf.getNumSamples() < n) fxBuf.setSize (2, n, false, false, true);
    fxBuf.clear();
    for (int off = 0; off < n; off += 32)
    {
        const int len = juce::jmin (32, n - off);
        const double now = startPpq + off / sr * bpm / 60.0;
        for (auto& x : pending)
        {
            if (! x.used) continue;
            if (! x.started && x.on <= now)
            {
                synth.noteOn (x.note, x.vel, x.melody ? spMel : spChord, x.melody); x.started = true;
                keyState[(size_t) juce::jlimit (0, 127, x.note)] = x.melody ? 2 : 1;
                if (midiOutOn) out.addEvent (juce::MidiMessage::noteOn (x.melody ? 2 : 1, x.note, x.vel), off);
            }
            if (x.started && x.off <= now)
            {
                synth.noteOff (x.note, x.melody); keyState[(size_t) juce::jlimit (0, 127, x.note)] = 0; x.used = false;
                if (midiOutOn) out.addEvent (juce::MidiMessage::noteOff (x.melody ? 2 : 1, x.note), off);
            }
        }
        synth.render (fxBuf.getWritePointer (0, off), fxBuf.getWritePointer (1, off), len);
    }
    if (wantRun && ppq < 0) internalPpq += blockBeats;
    lastPpq = startPpq + blockBeats;

    // ---- the built-in CYBORG rack ----
    if (p ("fx_on") > 0.5f)
    {
        fx.setPlayHead (getPlayHead());
        juce::AudioBuffer<float> view (fxBuf.getArrayOfWritePointers(), 2, n);
        juce::MidiBuffer none;
        fx.processBlock (view, none);
    }
    const float g = juce::Decibels::decibelsToGain (p ("master"));
    for (int i = 0; i < n; ++i)
    {
        float l = fxBuf.getSample (0, i) * g, r = fxBuf.getSample (1, i) * g;
        if (! std::isfinite (l)) l = 0; if (! std::isfinite (r)) r = 0;
        l = std::tanh (l); r = std::tanh (r);
        peakAcc = juce::jmax (peakAcc, std::abs (l), std::abs (r));
        if (++peakN >= 256)
        {
            const int w = peakWrite.load (std::memory_order_relaxed);
            peakRing[(size_t) (w % peakSize)].store (peakAcc, std::memory_order_relaxed);
            peakWrite.store (w + 1, std::memory_order_release);
            peakAcc = 0; peakN = 0;
        }
        if (R) { L[i] = l; R[i] = r; } else L[i] = 0.5f * (l + r);
    }
    midi.swapWith (out);
}

// ---------------- actions ----------------
void StationProcessor::loadProgression (int index)
{
    const auto& b = station::bank();
    if (! juce::isPositiveAndBelow (index, (int) b.size())) return;
    const auto& pr = b[(size_t) index];
    auto set = [this] (const juce::String& id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    set ("scale", (float) pr.scale); set ("prog_len", pr.len == 8 ? 1.0f : 0.0f); set ("ext", (float) pr.ext);
    set ("genre", (float) juce::jmax (0, station::genres().indexOf (pr.genre)));
    for (int i = 0; i < maxChords; ++i) { set (slotParam ("deg", i), (float) pr.deg[i % pr.len]); set (slotParam ("qual", i), 0.0f); }
    progressionName = pr.name;
    apvts.state.setProperty ("progName", progressionName, nullptr);
}

void StationProcessor::generateProgression()
{
    juce::Random rnd; int deg[8];
    const int g = (int) p ("genre"), len = numChords();
    station::generate (g, rnd, len, deg);
    auto set = [this] (const juce::String& id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    // genre sets a fitting scale
    static const int genreScale[] { 2, 1, 0, 0, 0, 3, 4, 0, 0, 0 };
    set ("scale", (float) genreScale[juce::jlimit (0, 9, g)]);
    for (int i = 0; i < len; ++i) { set (slotParam ("deg", i), (float) deg[i]); set (slotParam ("qual", i), 0.0f); }
    progressionName = "Generated " + station::genres()[g];
    apvts.state.setProperty ("progName", progressionName, nullptr);
}

void StationProcessor::newMelody() { melodySeed = juce::Random().nextInt64(); apvts.state.setProperty ("melSeed", juce::String (melodySeed), nullptr); }

void StationProcessor::auditionChord (int slot, bool on) { auditionSlot = on ? slot : -1; }

juce::String StationProcessor::chordName (int slot) const
{ return station::chordName ((int) p ("key"), (int) p ("scale"), (int) pi (slotParam ("deg", slot)), (int) pi (slotParam ("qual", slot)), (int) p ("ext")); }
juce::String StationProcessor::chordRoman (int slot) const
{ return station::roman ((int) p ("scale"), (int) pi (slotParam ("deg", slot)), (int) pi (slotParam ("qual", slot)), (int) p ("ext")); }

// Write the progression (chords + melody, exactly as STATION plays it) to a MIDI file you can drag into your DAW.
juce::File StationProcessor::exportMidi()
{
    std::array<station::Chord, maxChords> ch; station::Melody mel;
    buildHarmony (ch, mel);   // its own copy, so exporting never disturbs playback
    static const int beatsPerChord[] { 2, 4, 8 };
    const int chordTicks = beatsPerChord[(int) p ("chord_len")] * ticksPerBeat, total = chordTicks * numChords();
    juce::MidiMessageSequence chordsTrack, melTrack;
    const double ppqRes = 960.0;
    Ev evs[24];
    const bool melOn = p ("mel_on") > 0.5f;
    for (long long t = 0; t < total; ++t)
    {
        const int ci = (int) (t / chordTicks);
        const int c = eventsAtTick (t, ch[(size_t) ci], ci, melOn, p ("strum") * 0.12 * 2.0, mel, evs, 24);   // strum written at 120 BPM
        for (int k = 0; k < c; ++k)
        {
            auto& seq = evs[k].melody ? melTrack : chordsTrack;
            const int ch = evs[k].melody ? 2 : 1;
            const double on = juce::jmin ((double) total / ticksPerBeat - 0.01, evs[k].on), off = juce::jmin ((double) total / ticksPerBeat, juce::jmax (on + 0.05, evs[k].off));
            seq.addEvent (juce::MidiMessage::noteOn (ch, evs[k].note, evs[k].vel), on * ppqRes);
            seq.addEvent (juce::MidiMessage::noteOff (ch, evs[k].note), off * ppqRes);
        }
    }
    chordsTrack.updateMatchedPairs(); melTrack.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote ((int) ppqRes);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent (500000), 0);
    meta.addEvent (juce::MidiMessage::textMetaEvent (3, "CYBORG STATION"), 0);
    mf.addTrack (meta); mf.addTrack (chordsTrack); if (melOn) mf.addTrack (melTrack);
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("CYBORG Exports");
    folder.createDirectory();
    juce::String name = "STATION_" + station::noteNames()[(int) p ("key")] + (p ("scale") > 0.5f ? "m" : "") + "_";
    for (int i = 0; i < numChords(); ++i) name << chordName (i) << (i + 1 < numChords() ? "-" : "");
    auto f = folder.getChildFile (juce::File::createLegalFileName (name.replace ("#", "s")) + ".mid");
    f.deleteFile();
    if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream())) { mf.writeTo (*os); return f; }
    return {};
}

// ---------------- state (includes the built-in CYBORG rack) ----------------
void StationProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::MemoryBlock fxState; fx.getStateInformation (fxState);
    apvts.state.setProperty ("cyborgfx", fxState.toBase64Encoding(), nullptr);
    apvts.state.setProperty ("melSeed", juce::String (melodySeed), nullptr);
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void StationProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            juce::MemoryBlock fxState;
            if (fxState.fromBase64Encoding (apvts.state.getProperty ("cyborgfx", "").toString()) && fxState.getSize() > 0)
                fx.setStateInformation (fxState.getData(), (int) fxState.getSize());
            melodySeed = apvts.state.getProperty ("melSeed", "12345").toString().getLargeIntValue();
            progressionName = apvts.state.getProperty ("progName", "").toString();
            const auto& lib = station::soundLibrary();
            chordPreset = (int) apvts.state.getProperty ("chordPreset", -1); melPreset = (int) apvts.state.getProperty ("melPreset", -1);
            chordGainDb = juce::isPositiveAndBelow (chordPreset.load(), (int) lib.size()) ? lib[(size_t) chordPreset.load()].gainDb : 0.0f;
            melGainDb = juce::isPositiveAndBelow (melPreset.load(), (int) lib.size()) ? lib[(size_t) melPreset.load()].gainDb : 0.0f;
            if (auto* pl = apvts.getParameter ("play")) pl->setValueNotifyingHost (0.0f);
        }
}

juce::AudioProcessorEditor* StationProcessor::createEditor() { return new StationEditor (*this); }

#if CYBORG_STATION
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StationProcessor(); }
#endif
