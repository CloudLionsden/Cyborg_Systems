# CYBORG v4.0 + CYBORG STATION v2.0 + CYBORG TITAN v3.0 (VST3 / AU / Standalone)

An original always-listening looper and sample player with an 8-slot rack of 30 effects, step sequencing,
hold-to-play performance pads, macros with an XY pad, MIDI learn, A/B morph, record-and-drag-out, 55 factory presets and 11 skins.
Works in FL Studio 24, Maschine 2, Ableton Live, Bitwig, Reaper, Studio One, Cubase (VST3, Windows + Mac) and Logic Pro / GarageBand (AU, Mac).
Pro Tools is not supported (it needs AAX, which requires an Avid developer agreement).



## CYBORG TITAN (formerly NEON TITAN): the 4-layer synth
TITAN is now part of the CYBORG family, in the same Gunmetal style and with the CYBORG FX rack built in.
- **2,888 sounds** in 16 categories (Multi, Strings, Brass, Choir, Cinematic, Ambient, Pad, Piano, Keys, Chords, Lead, Pluck, Bass, 808, FX, Classic), plus FAVES.
- **SOUND page**:
  - Category tabs, < > arrows, RANDOM, and a click-the-name menu sorted by category and type.
  - The glowing screen shows the live output; TRANSPOSE and HEAR sit on the screen.
  - 4 layer cards (on/off, volume, pan). Click a card to work on that layer. Multis set up all 4 layers.
  - 4 big MACROS (SIZE, GROWL, WOBBLE, BRIGHT) move all layers at once. They're automatable, and you can right-click one to learn a controller knob.
  - An envelope map with draggable ATTACK, DECAY/SUSTAIN and RELEASE points.
  - VOICE strip (MONO, CHORD, GLIDE) and modules for FILTER, LFO / WOBBLE, SPACE and CYBORG FX.
- **EDIT page**: every engine control for the selected layer (2 oscillators, sub/noise, filter, 2 envelopes, LFO, voice, layer FX, layer macros), plus an on-screen keyboard.
- **CYBORG FX tab**: the full CYBORG rack with 30 effects, 8 slots, LFOs, snapshots and presets.
- **REC MIDI**: records what you play. Drag the tile into your DAW.
- Hint bar, 13 skins, DAW selector and a setup guide (?) for FL Studio, Ableton, Reason and Maschine.
- Page 1 for controllers (Maschine, Push) is SIZE, GROWL, WOBBLE, BRIGHT, MASTER and CYBORG FX.
- TITAN is a new plugin ID ("CYBORG TITAN"), so it installs next to NEON TITAN. Old projects keep using NEON TITAN.

## What's new in 4.0 / STATION 2.0
- **Gunmetal look** (new default skin for both plugins): brushed dark-metal panels, machined knobs with amber pointers, glowing amber screens. Pick it, or any older skin, from the skin menu.
- **STATION SOUND page** (first tab): 160 original sounds in 11 categories plus FAVES. Use the category tabs, the < > arrows, or click the sound name for the full list. Star a sound to add it to FAVES.
  - The glowing screen shows STATION's live output, or a preview of the sound's shape when nothing is playing.
  - Big ATTACK / RELEASE / TONE / CHARACTER knobs, plus an envelope map with draggable ATTACK, GATE and RELEASE points.
  - MOTION strip: ARP on/off, arp speed and GATE.
  - Modules: DRIVE / WIDTH, GLIDE / STRUM, FILTER (with FX on/off and FX MIX), and SOUND FX (the 3 effects each sound brings, with FX LOCK).
  - CHORDS / MELODY switch: edit either sound. OCT +/- and HOLD TO HEAR are on the screen.
- Every library sound is level-matched (90% of sounds within 2 dB of each other).

## NEW in 3.6: works with your controller and your DAW
- **QUICK MAP: set up any MIDI controller in about 30 seconds** (Akai, Novation, Arturia, NI and others). Click **MAP** in the PERFORM panel, then follow the hint bar:
  turn the 8 knobs you want for **MACRO 1-4, MORPH, FILTER, MIX, EVOLVE**, hit the 8 pads you want for the **performance pads**, then press the key where **slices** should start.
  **SKIP** keeps a step as it is, **DONE** finishes. Your setup is saved with the project and **stays when you change presets** (before 3.6 a factory preset cleared MIDI Learn: fixed).
- **DAW menu** (next to the hint bar, in CYBORG and STATION): FL Studio, Ableton Live, Reason, Maschine or Other. Note names now match **your** piano roll
  (MIDI note 60 is "C5" in FL Studio but "C3" in Ableton), and the **?** page starts with setup steps for your DAW.
- **Knob pages for Maschine, Push and auto-mapping controllers.** Page 1 of CYBORG = **MACRO 1-4, MORPH, FILTER, MIX, EVOLVE**; page 2 = LOOP, VARY, PAN, WIDTH, OUTPUT, PITCH, LOOP DRY/WET, SLICE; page 3 = the 8 pads.
  STATION page 1 = PLAY, TONE, CHARACTER, STRUM, GATE, VOLUME, MELODY VOLUME, MASTER. (Parameter IDs are unchanged, so old projects and automation still work.)

### Setup by DAW
| | CYBORG (effect) | CYBORG STATION (instrument) | Controller tips |
|---|---|---|---|
| **FL Studio 24** | Mixer insert | Channel Rack | Knobs without routing: move a CYBORG knob → **Tools → Last tweaked → Link to controller**. Pads/slices/QUICK MAP need MIDI: CYBORG's gear → MIDI → **Input port 1**, then Channel Rack → Add → **MIDI Out** on port 1 and play with that channel selected. |
| **Ableton Live** | Audio/instrument track | MIDI track | Pads/slices: a MIDI track with **MIDI To** → CYBORG's track → CYBORG, Monitor **In**. Push shows page 1 automatically. |
| **Reason 12.5+** | Effect after a device or audio track | Instrument | VST3 works in the Reason app (not inside the Reason Rack Plugin). Map knobs with Remote Override or QUICK MAP. **STATION's MIDI OUT does not work in Reason** (Reason doesn't accept MIDI from plugins); its sound does. |
| **Maschine** | FX on a Sound or Group | Instrument on a Sound | Hardware knobs show the pages above. The on-screen pads and knob pages always work; pads/slices respond to MIDI notes that reach the plugin. |

## NEW: CYBORG STATION, the chord and melody instrument
A second plugin in the same download. STATION **writes and plays chord progressions and melodies**, with 8 built-in sounds,
and everything it plays runs through a **full CYBORG FX rack built in** (the **CYBORG FX** tab at the top).

**In FL Studio:** load **CYBORG STATION** as an instrument in the **Channel Rack** (not a Mixer insert), then press **PLAY**.
It follows your project tempo and plays with the song; when FL is stopped it runs on its own clock so you can audition.
Holding any MIDI key also plays the progression.

| Section | What it does |
|---|---|
| **KEY / SCALE** | Major, Minor, Harmonic Minor (classic drill), Dorian (G-funk), Phrygian (extra dark), Mixolydian |
| **PROGRESSIONS** | 24 classic progressions by genre: Drill, NY Drill, Trap, Rage, R&B, Afrobeats, Amapiano, West Coast, Phonk, Lo-Fi, Pop, Church |
| **GENERATE** | Writes a new progression in the chosen genre's style (always in key) |
| **8 chord cards** | Each shows the chord name (e.g. D#m, Bmaj7) and Roman numeral. Change the scale degree or force Major / Minor / Dim / Sus / Power. **Click a chord name to hear it** |
| **TYPE / VOICING / SMOOTH / BASS / OCTAVE** | Triads, 7ths, 9ths, add9, power, sus4. Close / Open / Wide voicings. SMOOTH = real voice leading (each chord picks the closest inversion). BASS adds the root below |
| **CHORDS / LENGTH** | 4 or 8 chords; each lasts 1/2 bar, 1 bar or 2 bars |
| **PLAY** | **Progression** mode, or **Chord Keys** mode (every key you press becomes the in-key chord for that note, so one finger plays full chords) |
| **RHYTHM / ARP** | Hold, Quarters, Offbeat Stabs, Trap Stabs, Drill Bounce, Afro Groove, Half Notes, Eighths. Arp: Up, Down, Up-Down, Random, Chord Pulse at 1/8 to 1/32 incl. triplets, 1-3 octaves |
| **STRUM / GATE / SWING / HUMANIZE** | Guitar-style strum, short stabs or long holds, groove, played feel |
| **SOUND** | Dark Piano, Rhodes, Pluck Guitar, Supersaw Pad, Bells, Choir, Strings, Organ (all synthesized, so no samples to install) + TONE, CHARACTER, ATTACK, RELEASE, WIDTH, VOLUME |
| **MELODY** | Adds a melody that follows the chords (built from one repeating motif, so it sounds composed). NEW writes another. Own sound (Bells / Dark Piano = classic drill) |
| **OUTPUT** | THROUGH CYBORG FX (on/off), load any CYBORG preset into the built-in rack, OPEN CYBORG FX, MIDI OUT, MASTER |
| **MAKE MIDI** | Writes the progression + melody as a MIDI file; **drag the tile into FL's piano roll** to edit the notes or play them with any instrument |

**MIDI OUT:** sends the chords (channel 1) and melody (channel 2) to other instruments. In FL Studio: STATION wrapper → gear → MIDI → set an Output port, then set another plugin's Input port to match.

**Quick drill start:** KEY **D#**, PROGRESSIONS **Drill: Classic**, SOUND **Dark Piano**, MELODY on with **Bells**, press **PLAY**, then in the OUTPUT section load the CYBORG preset **Drill: Dark Choir** or **Drill: Evolving Pad**.

## What's new in CYBORG 3.5
- **Key detection.** **DETECT** (top of the rack) finds the key of the loop or loaded sample instantly, or listens to 8 seconds of input, then sets KEY and SCALE. It looks at the bass and the opening chord to tell a minor key from its relative major (A minor vs C major).
- **Key-aware effects.** With a KEY/SCALE set, **Pitch** lands on scale notes, **Harmonizer** plays in-key harmonies (3rds, 5ths, 7ths of the scale, not fixed intervals), **Comb** rings only on scale notes, and Hard Tune / Talkbox follow it. Shimmer's octave is always in key. **Chromatic** = the old behaviour.
- **Slice + Remix.** **SLICE** cuts the loop or sample into 4, 8 or 16 slices. **REMIX** shuffles them (with repeats and reversed slices; slice 1 stays on the downbeat), **RESET** restores the order. The slice strip shows the order (R = reversed): **click a slice to hear it, right-click to change or reverse it**. MIDI notes **C3 and up** play slices.
- **Evolve.** Every effect in the rack slowly drifts to new settings (amount, character, pan, filter) over 4, 8, 16 or 32 bars, so loops never feel static. The bar under EVOLVE shows progress.
- **Per-bar variation.** **VARY** gives bars 2-4 of every 4 their own twist (stutter on the last beat, reversed 2nd half, gate, freeze, crush, tape stop or sweep into the loop). Bar 1 stays "home". More VARY = more bars twisted; **NEW** rolls new twists. Hover VARY to see each bar's twist.
- 3 new presets: **Living Loop**, **Slice Chop Machine**, **Drill: Evolving Pad**.

## What's new in 3.0: vocals
Five new effects in every slot's menu, plus a **KEY / SCALE** setting at the top of the rack:

| Effect | Second knob | What it does |
|---|---|---|
| **Vocal EQ** | TONE | Cleans low rumble and mud, adds presence and air. TONE goes dark to bright |
| **Compressor** | SPEED | Smooth vocal levelling with automatic make-up gain. SPEED goes slow and smooth to fast and punchy |
| **De-Esser** | FREQ | Tames harsh S and T sounds (4 to 9 kHz) |
| **Hard Tune** | RETUNE | Pitch correction to your KEY and SCALE. **RETUNE 0% = instant robotic tune** (the classic hard-tuned R&B / trap sound); 40-60% = natural correction. AMOUNT = strength |
| **Talkbox** | TONE | A synth follows your voice (snapped to KEY and SCALE) while your voice shapes it, for the 80s funk talkbox / vocoder sound |

**Vocal presets** (browser → **Vocals**): Clean Chain, Robot Hard Tune, Trap Tune, Trap Tune + Harmony, Natural Tune, Talkbox Funk, Talkbox Bright Lead, Echo Throws, Radio Voice, Wide Hook, Haunted Double, Chipmunk Chop.

**How to use on vocals**
1. Put CYBORG on the **vocal track's** Mixer insert. For a finished song, split it first: in FL Studio right-click the audio clip → **Separate stems**, then use the vocal stem.
2. Set **KEY** and **SCALE** to your song (e.g. D# Minor). Not sure? Use **Chromatic**: it tunes to the nearest note of all 12.
3. Pick a vocal preset, then adjust Hard Tune's **RETUNE** (lower = more robotic).
Hard Tune was measured landing within 3 cents of the right note (inaudible) on high and low voices in major, minor, pentatonic and chromatic scales. KEY and SCALE stay put when you change presets, because they belong to your song.

Notes: Hard Tune and Talkbox follow one voice at a time (lead vocal, not a choir or a full mix). Talkbox works best on clear, dry vocals; talking works as well as singing.

## What's new in 2.9: tested and ready
- New default look: **Gold Chrome** skin with the **Chrome Stencil** logo (change both under Theme / SKIN; your choice is remembered).
- Passed **pluginval** at strictness 10 (open/close, audio at many buffer sizes and sample rates, state save/restore, automation, thread safety, bus layouts, parameter fuzzing) and **Steinberg's VST3 validator** (47/47). Fixed the one issue it found (an unnamed program).
- The GitHub build now runs pluginval on the real Windows and Mac plugins too, and zips the Windows VST3 correctly so you get a ready-to-copy **CYBORG.vst3** folder.

## First test in FL Studio (10-minute checklist)
1. Install (see **Install**), rescan, put CYBORG on a Mixer insert with a chord or melody loop playing.
2. Press **LOOP**: the waveform appears and loops. Press again: back to live.
3. Click **<** **>** next to the preset name, and open the browser → **Drill**. Try *Dark Choir*.
4. Hold the **TAPE STOP** and **STUTTER** pads.
5. Turn on **SEQ** in slot 1; click some steps off.
6. Drag the **XY pad**, then hover over knobs and read the hint bar.
7. **REC** a few bars, stop, and drag the tile into the playlist.
8. Save the FL project, close it, reopen it: your settings should come back (LOOP always starts off).
If anything misbehaves, note what you clicked and what happened, and send it over.

## What's new in 2.8
- **Logo styles.** Three original CYBORG logos, picked under **SKIN → Logo style**: **Circuit** (circuit traces, the O is a glowing cyborg eye), **Chrome Stencil** (slanted metal letters with a moving shine) and **Glitch** (split colour layers that tear apart harder when you hit pads). All three take on the colours of whichever skin you use.
- **PAN** and **WIDTH** knobs in the Filter/Mix section (double-click to reset). WIDTH goes from 0% (mono) to 200% (extra wide).
- **Per-slot PAN bar** under each slot's knobs, so a delay can sit left and a reverb right. Works best in **Parallel**, or with that slot's DRY/WET below 100%.
- LFOs can now target **Pan** for movement on the whole sound.
- **Automation:** MORPH and all 8 performance pads are now host parameters. In FL Studio you can record them (Record with Automation on) or right-click → *Create automation clip* and draw pad hits and morph sweeps on the playlist. MORPH works even with CYBORG's window closed.
- Loading a preset no longer touches your A/B snapshots: load one preset → **SET A**, load another → **SET B**, then MORPH between two presets.

## What's new in 2.7: genre packs
34 new presets, each level-matched and with macros ready to go. In the preset browser, the second row of buttons filters by genre.

| Genre | Presets |
|---|---|
| **Drill** (UK + NY) | Dark Choir, Eerie Bells, Slowed Piano, Reverse Strings Intro, Haunted Pad, Tape Stop Outro, NY Drill: Chopped Choir, NY Drill: Sped-Up Sample |
| **Trap / Rage** | Dark Keys, Flute Bounce, Atlanta Bells, Rage: Supersaw Glow |
| **West Coast** | G-Funk Glide, Talkbox Lead, Sunset Keys |
| **NY** (boom bap, soul) | Dusty Boom Bap, Jazz Loop Chop, Chipmunk Soul |
| **South** | Chopped & Screwed, Memphis Haze, Church Organ Trap |
| **Afrobeats** | Sunny Guitar, Island Pluck, Lagos Night |
| **Amapiano** | Log Drum Space, Jazzy Keys |
| **R&B** | Silk Pad, Late Night Keys |
| **Phonk** | Cowbell Grit, Drift Memphis |
| **Jersey Club** | Bounce Chop, Pitched Vox |
| **Latin** | Reggaeton: Dembow Gate, Tropical Guitar |

Tip: the presets shape the *sound* (tone, space, pitch, chops). Start with a chord or melody in the right style, e.g. minor keys for Drill and Phonk, and let the preset do the rest. The step-sequenced presets (Chopped Choir, Jazz Loop Chop, Chopped & Screwed, Jersey Club) are tempo-synced, so set your project BPM first.

## What's new in 2.6
- **Hint bar (like FL Studio's).** Point at any control and the bar under the title instantly shows what it is, its current value and what it does, e.g. *"Slot 1 BITS: 13% | Bitcrush: lo-fi digital grit; BITS goes from 12 down to 3"*. Macros list exactly which knobs they move. During MIDI Learn the bar tells you to move a controller knob.
- Pop-up tooltips are now optional: turn them on with **POP-UPS** (off by default).

## What's new in 2.5
- **Step sequencer on every slot.** Press **SEQ** and the 16-step strip turns that effect on and off on each 16th note. Click a step on/off, drag up/down for level, right-click for patterns (every beat, off-beats, random, ramp…).
- **Perform pads.** Hold a pad for an instant effect and let go to snap back: Stutter 1/8, Stutter 1/16, Tape Stop, Reverse, Gate, Freeze, Sweep Up, Crush. MIDI notes 36-43 play them too (shown on each pad in your DAW's note names; change them with MAP).
- **MIDI Learn.** Right-click any knob → MIDI Learn → move a knob on your controller. Saved with your project.
- **4 macros + XY pad.** Right-click any knob → Assign to Macro (+25%, +50%, +100% or −50% range). Every factory preset already has macros set: 1 = Filter, 2 = Intensity, 3 = Character, 4 = Motion. The XY pad plays Macro 1 (left/right) and Macro 2 (up/down).
- **Per-slot DRY/WET and Solo (S).** ON still bypasses the slot.
- **LFO shapes:** Sine, Triangle, Saw Up, Saw Down, Square, Random, and **Follower**, which follows your input level so drums can pump an effect.
- **REC + drag out.** Record CYBORG's output (up to 60 s), then drag the tile straight into FL Studio's playlist or any DAW. Files also save to Documents/CYBORG Exports.
- **UNDO / REDO**, a **preset browser** (search, tags, favorites) and **< >** buttons to step through presets.
- **Polish:** tooltips on every control, a **?** quick-guide page, 2x oversampling on Drive for cleaner distortion, and a CPU meter.
- **5 DAW-style skins:** Pattern Orange (FL Studio style), Session Grey (Ableton Live style), Studio Graphite (Logic Pro style), Console Blue (Pro Tools style), Arranger Steel (Cubase style). Colour palettes only; no logos or trademarks.

## MIDI in FL Studio
Effects don't get MIDI automatically in FL Studio. In CYBORG's wrapper (the gear icon) → **MIDI** → set an **Input port** number (e.g. 1).
Add a **MIDI Out** channel in the Channel Rack and set its port to the same number. Notes C1–G1 on that channel play the pads; CCs move learned knobs.
In Ableton, put CYBORG on the track and route a MIDI track's output to it.

## The 30 effects
| Effect | Second knob | Sound |
|---|---|---|
| Grain | SIZE | Clouds of tiny grains, with octave sparkle as SIZE goes up |
| Echo | TIME | Tempo-synced ping-pong delay (1/16 to 1/2) |
| Space | SIZE | Reverb |
| Vinyl | AGE | Wobble, dust, crackle, rolled-off highs |
| Reverse | LENGTH | Plays each slice backwards (1/16 to 1/2) |
| Drive | TONE | Saturation, dark to bright |
| Chorus | RATE | Thick, doubled, gently moving |
| Flanger | RATE | Jet-plane sweep |
| Phaser | RATE | 6-stage swirling notches |
| Auto-Pan | RATE | Tempo-synced left/right movement |
| Tremolo | RATE | Tempo-synced volume pulse |
| Pitch | SEMITONES | Shift −12 to +12 semitones |
| Harmonizer | CHORD | Adds 3 pitched voices: octaves+5th, minor, major, sus, 9th |
| Freq Shift | SHIFT | Shifts every frequency by up to ±400 Hz; metallic, alien, inharmonic |
| Trance Gate | PATTERN | 16th-note chopping in 6 rhythms |
| Stutter | REPEAT | Repeats slices (1/32 to 1/4) |
| Tape Stop | SPEED | Tape slows to a stop at the end of every 2 bars |
| Bitcrush | BITS | Lo-fi digital grit |
| Ring Mod | FREQ | Bell-like and robotic tones |
| Comb | NOTE | Tuned resonance, makes anything ring at a pitch |
| Shimmer | DECAY | Octave-up reverb that builds into a glowing pad |
| Freeze | SMEAR | Grabs a moment and holds it as a drone, refreshed every 2 bars |
| Widener | WIDTH | Stereo widening |
| Multiband | BALANCE | Aggressive 3-band upward/downward compression ("OTT-style") |
| Formant | VOWEL | Talking-filter vowels A-E-I-O-U |

## Other controls
| Control | What it does |
|---|---|
| **LOOP** | Always listening. Press to loop the bars that just played (or the loaded sample). Press again to go back to live. |
| **1/2/4 bars**, **FLIP** | Loop length; play the loop backwards |
| **LOAD / EJECT**, **Fit to bars** | Load a sample (or drag one on); match it to your tempo |
| **LOOP DRY/WET, LOOP VOL, LOOP PITCH** | Blend, level, ±12 semitones |
| **RANDOMIZE**, **Chain / Parallel** | New random rack; how the slots are connected |
| **FILTER** | Left = low-pass, right = high-pass |
| **MIX**, **OUTPUT** | Dry/wet for the whole rack; output level (a soft limiter keeps it below 0 dB) |
| **SET A / SET B / MORPH** | Store two sounds and blend between them |
| **LFO 1–3** | Rate (4 bars to 1/16), shape, depth, target (Filter, Slot 1–8, Loop Pitch, Mix) |
| **Theme / SKIN** | 11 colour skins, or your own picture as the background |
| **SAVE** | Your presets save to Documents/CYBORG Presets and show under "User" in the browser |

## Build it with GitHub (no compiler needed on your PC)
1. Create a new **private** GitHub repository called `cyborg`.
2. Upload everything in this folder (keep the `.github` folder — it holds the build recipe).
3. Open the **Actions** tab → **Build CYBORG** runs automatically (about 10–15 minutes).
4. Open the finished run → download the Windows or Mac files under **Artifacts**.
5. Follow **Install** above.

## Install
**Windows (FL Studio 24, Maschine, Ableton…):** on the finished Actions run, download **CYBORG-Windows** (you must be signed in to GitHub). It contains four zips:
- **CYBORG-Windows-VST3.zip** → unzip → copy the **CYBORG.vst3** folder to `C:\Program Files\Common Files\VST3\`
- **CYBORG-STATION-Windows-VST3.zip** → unzip → copy the **CYBORG STATION.vst3** folder to the same place
- The two *Standalone* zips hold .exe versions that run without a DAW.
- FL Studio 24: Options → Manage plugins → **Find installed plugins** → star both. **CYBORG** goes on a **Mixer insert**; **CYBORG STATION** goes in the **Channel Rack** (it's an instrument).
- Maschine 2: Preferences → Plug-ins → Rescan.

**Mac (FL Studio, Logic, Ableton…):** download **CYBORG-Mac**, unzip the zips inside (CYBORG and CYBORG STATION each have VST3, AU and app zips).
- VST3 → `~/Library/Audio/Plug-Ins/VST3/` · AU → `~/Library/Audio/Plug-Ins/Components/`
- The build is not Apple-notarized, so the first time run in Terminal:
  `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/CYBORG*.vst3 ~/Library/Audio/Plug-Ins/Components/CYBORG*.component`
- Logic: restart Logic so it validates the AU.

Your skin is saved with each project, and your last-used skin becomes the default for new instances.

## Quick start in Maschine
Put CYBORG on a group or the master, play your pattern, press **LOOP** at the end of a phrase,
then try **FLIP**, **LOOP PITCH −12**, and the **Cyborg Glitch** or **Lo-Fi Memories** presets.

## Quick start with a sample
Drag a chord or melody WAV onto CYBORG, set **Fit to bars**, press **LOOP**, then hit **RANDOMIZE** until something grabs you. Press **SET A**, randomize again, press **SET B**, and sweep **MORPH**.
