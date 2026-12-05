// CYBORG STATION - chord engine: scales, diatonic chords, voicing / voice-leading, genre progressions, melody generator.
#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace station
{
inline const juce::StringArray& noteNames() { static const juce::StringArray k { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return k; }

struct ScaleDef { const char* name; int iv[7]; };
inline const std::array<ScaleDef, 6>& scales()
{
    static const std::array<ScaleDef, 6> s { { { "Major", { 0, 2, 4, 5, 7, 9, 11 } }, { "Minor", { 0, 2, 3, 5, 7, 8, 10 } },
                                               { "Harmonic Minor", { 0, 2, 3, 5, 7, 8, 11 } }, { "Dorian", { 0, 2, 3, 5, 7, 9, 10 } },
                                               { "Phrygian", { 0, 1, 3, 5, 7, 8, 10 } }, { "Mixolydian", { 0, 2, 4, 5, 7, 9, 10 } } } };
    return s;
}
inline juce::StringArray scaleNames() { juce::StringArray a; for (auto& s : scales()) a.add (s.name); return a; }
inline const juce::StringArray& qualityNames() { static const juce::StringArray q { "Auto", "Major", "Minor", "Dim", "Sus2", "Sus4", "Power" }; return q; }
inline const juce::StringArray& extNames() { static const juce::StringArray e { "Triads", "7ths", "9ths", "Add9", "Power", "Sus4" }; return e; }
inline const juce::StringArray& voicingNames() { static const juce::StringArray v { "Close", "Open", "Wide" }; return v; }

// semitone of scale degree d (any integer, wraps with octaves)
inline int degreeSemi (int scale, int d)
{
    const auto& iv = scales()[(size_t) juce::jlimit (0, 5, scale)].iv;
    const int oct = (int) std::floor (d / 7.0); const int i = d - oct * 7;
    return iv[i] + 12 * oct;
}

struct Chord
{
    std::array<int, 8> n {}; int count = 0; int root = 60;
    void add (int v) { if (count < 8) n[(size_t) count++] = v; }
    void sort() { std::sort (n.begin(), n.begin() + count); }
    float centre() const { float c = 0; for (int i = 0; i < count; ++i) c += (float) n[(size_t) i]; return count ? c / (float) count : 60.0f; }
};

// chord intervals above the root for degree (0-6), quality override and extension
inline Chord chordShape (int scale, int degree, int quality, int ext)
{
    Chord c; const int r = degreeSemi (scale, degree);
    auto dia = [&] (int step) { return degreeSemi (scale, degree + step) - r; };
    int third = dia (2), fifth = dia (4), seventh = dia (6), ninth = dia (8);
    switch (quality)
    {
        case 1: third = 4; fifth = 7; seventh = 11; break;
        case 2: third = 3; fifth = 7; seventh = 10; break;
        case 3: third = 3; fifth = 6; seventh = 9;  break;
        case 4: third = 2; fifth = 7; break;
        case 5: third = 5; fifth = 7; break;
        case 6: third = -1; fifth = 7; break;
        default: break;
    }
    if (ext == 4) third = -1;                                   // power chords
    if (ext == 5 && quality == 0) third = 5;                    // sus4 everywhere
    c.add (0); if (third > 0) c.add (third); c.add (fifth);
    if (third > 0 && (ext == 1 || ext == 2)) c.add (seventh);
    if (third > 0 && (ext == 2 || ext == 3)) c.add (ninth < 12 ? ninth + 12 : ninth);
    c.root = r;
    return c;
}

inline juce::String chordName (int key, int scale, int degree, int quality, int ext)
{
    const auto s = chordShape (scale, degree, quality, ext);
    const int root = ((key + s.root) % 12 + 12) % 12;
    auto has = [&] (int iv) { for (int i = 0; i < s.count; ++i) if (s.n[(size_t) i] == iv) return true; return false; };
    juce::String q;
    const bool maj3 = has (4), min3 = has (3), dim5 = has (6), sus2 = has (2) && ! maj3 && ! min3 && ! has (14), sus4 = has (5);
    if (! maj3 && ! min3 && ! sus2 && ! sus4) return noteNames()[root] + "5";
    if (min3 && dim5) q = has (9) ? "dim7" : (has (10) ? "m7b5" : "dim");
    else if (min3) q = has (10) ? (has (14) && ext == 2 ? "m9" : "m7") : has (11) ? "m(maj7)" : "m";
    else if (maj3) q = has (11) ? (has (14) && ext == 2 ? "maj9" : "maj7") : has (10) ? (has (14) && ext == 2 ? "9" : "7") : "";
    else if (sus4) q = "sus4"; else if (sus2) q = "sus2";
    if (ext == 3 && has (14)) q += "add9";
    return noteNames()[root] + q;
}

inline juce::String roman (int scale, int degree, int quality, int ext)
{
    static const char* R[] { "I", "II", "III", "IV", "V", "VI", "VII" };
    const auto s = chordShape (scale, degree, quality, ext);
    bool minor = false, dim = false;
    for (int i = 0; i < s.count; ++i) { if (s.n[(size_t) i] == 3) minor = true; if (s.n[(size_t) i] == 6) dim = true; }
    juce::String r (R[juce::jlimit (0, 6, degree)]);
    // flat sign for degrees that sit below the major-scale position (e.g. bVI, bVII in minor)
    static const int majorPos[7] { 0, 2, 4, 5, 7, 9, 11 };
    if (s.root % 12 < majorPos[degree]) r = "b" + r;
    if (minor) r = r.toLowerCase();
    if (dim && minor) r += "o";
    return r;
}

// Build actual MIDI notes. Smooth = choose the inversion closest to the previous chord (voice leading).
inline Chord voiceChord (int key, int scale, int degree, int quality, int ext, int octave, int voicing, bool bass, const Chord* prev, bool smooth)
{
    const auto shape = chordShape (scale, degree, quality, ext);
    const int rootMidi = 48 + key + shape.root + 12 * octave;
    Chord base; for (int i = 0; i < shape.count; ++i) base.add (rootMidi + shape.n[(size_t) i]);
    base.sort();
    Chord best = base;
    if (smooth && prev != nullptr && prev->count > 0)
    {
        const float target = prev->centre(); float bestCost = 1e9f;
        for (int inv = 0; inv < base.count; ++inv)
            for (int shift = -24; shift <= 24; shift += 12)
            {
                Chord c = base;
                for (int i = 0; i < inv; ++i) c.n[(size_t) i] += 12;
                for (int i = 0; i < c.count; ++i) c.n[(size_t) i] += shift;
                c.sort();
                float cost = std::abs (c.centre() - target) * 1.5f;
                for (int i = 0; i < juce::jmin (c.count, prev->count); ++i) cost += (float) std::abs (c.n[(size_t) i] - prev->n[(size_t) i]);
                const float centreTarget = 60.0f + 12.0f * (float) octave;
                cost += std::abs (c.centre() - centreTarget) * 0.6f;    // don't drift away from the chosen octave
                if (cost < bestCost) { bestCost = cost; best = c; }
            }
    }
    if (voicing == 1 && best.count >= 3) { best.n[(size_t) (best.count - 2)] -= 12; best.sort(); }                 // open (drop 2)
    if (voicing == 2 && best.count >= 3) { best.n[0] -= 12; best.n[(size_t) (best.count - 1)] += 12; best.sort(); } // wide
    best.root = 48 + key + shape.root + 12 * octave;
    if (bass) { Chord b; int r = best.root; while (r >= best.n[0]) r -= 12; if (r < 28) r += 12; b.add (r); for (int i = 0; i < best.count && b.count < 8; ++i) b.add (best.n[(size_t) i]); b.root = best.root; best = b; }
    return best;
}

// ---------------- genre progression bank ----------------
struct Progression { const char* name; const char* genre; int scale; int len; int deg[8]; int ext; };
inline const std::vector<Progression>& bank()
{
    // degrees are 0-based (0 = i/I). scale: 0 Major 1 Minor 2 Harmonic Minor 3 Dorian 4 Phrygian 5 Mixolydian
    static const std::vector<Progression> b {
        { "Drill: Classic (i-VI-VII-v)",        "Drill", 1, 4, { 0, 5, 6, 4 }, 0 },
        { "Drill: Haunted (i-VI-V-i)",          "Drill", 2, 4, { 0, 5, 4, 0 }, 0 },
        { "Drill: Slide (i-bII-i-bVII)",        "Drill", 4, 4, { 0, 1, 0, 6 }, 0 },
        { "Drill: Dark Walk (i-iv-V-VI)",       "Drill", 2, 4, { 0, 3, 4, 5 }, 1 },
        { "NY Drill: Choir (i-VI-III-VII)",     "Drill", 1, 4, { 0, 5, 2, 6 }, 0 },
        { "Trap: Dark (i-VI-III-VII)",          "Trap", 1, 4, { 0, 5, 2, 6 }, 1 },
        { "Trap: Moody (i-iv-VI-V)",            "Trap", 2, 4, { 0, 3, 5, 4 }, 0 },
        { "Trap: Spacey (VI-VII-i-i)",          "Trap", 1, 4, { 5, 6, 0, 0 }, 2 },
        { "Rage: Anthem (i-VII-VI-VII)",        "Trap", 1, 4, { 0, 6, 5, 6 }, 4 },
        { "R&B: Smooth (ii-V-I-vi)",            "R&B", 0, 4, { 1, 4, 0, 5 }, 2 },
        { "R&B: Late Night (IV-iii-ii-I)",      "R&B", 0, 4, { 3, 2, 1, 0 }, 1 },
        { "R&B: Neo Soul (ii-iii-IV-iii)",      "R&B", 0, 4, { 1, 2, 3, 2 }, 2 },
        { "Afrobeats: Sunny (I-V-vi-IV)",       "Afrobeats", 0, 4, { 0, 4, 5, 3 }, 3 },
        { "Afrobeats: Island (IV-V-iii-vi)",    "Afrobeats", 0, 4, { 3, 4, 2, 5 }, 1 },
        { "Amapiano: Deep (ii-V-I-IV)",         "Amapiano", 0, 4, { 1, 4, 0, 3 }, 1 },
        { "West Coast: G-Funk (i-IV)",          "West Coast", 3, 4, { 0, 3, 0, 3 }, 1 },
        { "West Coast: Cruise (i-VII-VI-VII)",  "West Coast", 1, 4, { 0, 6, 5, 6 }, 1 },
        { "Phonk: Memphis (i-bII)",             "Phonk", 4, 4, { 0, 1, 0, 1 }, 0 },
        { "Phonk: Drift (i-VII-VI-V)",          "Phonk", 2, 4, { 0, 6, 5, 4 }, 0 },
        { "Lo-Fi: Jazzy (IV-iii-vi-ii)",        "Lo-Fi", 0, 4, { 3, 2, 5, 1 }, 2 },
        { "Lo-Fi: Rainy (ii-V-iii-vi)",         "Lo-Fi", 0, 4, { 1, 4, 2, 5 }, 1 },
        { "Pop / Sad (vi-IV-I-V)",              "Pop", 0, 4, { 5, 3, 0, 4 }, 0 },
        { "Church Organ (I-IV-I-V)",            "South", 0, 4, { 0, 3, 0, 4 }, 0 },
        { "Drill 8-bar (i-VI-VII-v-i-iv-VI-V)", "Drill", 2, 8, { 0, 5, 6, 4, 0, 3, 5, 4 }, 0 },
    };
    return b;
}
inline const juce::StringArray& genres() { static const juce::StringArray g { "Drill", "Trap", "R&B", "Afrobeats", "Amapiano", "West Coast", "Phonk", "Lo-Fi", "Pop", "South" }; return g; }

// Generate a new progression in a genre's style (weighted moves between degrees).
inline void generate (int genre, juce::Random& rnd, int len, int* deg)
{
    const bool minorGenre = genre <= 1 || genre == 6 || genre == 5;
    // preferred next degrees for each degree (0-based), minor genres lean on i, iv, v, VI, VII
    static const int minorMoves[7][4] { { 5, 6, 3, 2 }, { 0, 6, 4, 0 }, { 5, 6, 3, 0 }, { 0, 4, 5, 6 }, { 0, 5, 3, 0 }, { 6, 4, 2, 0 }, { 0, 5, 2, 4 } };
    static const int majorMoves[7][4] { { 4, 5, 3, 1 }, { 4, 3, 0, 2 }, { 5, 3, 1, 0 }, { 0, 4, 2, 1 }, { 0, 5, 3, 1 }, { 3, 1, 4, 2 }, { 0, 2, 5, 0 } };
    const auto& mv = minorGenre ? minorMoves : majorMoves;
    deg[0] = minorGenre || rnd.nextFloat() < 0.6f ? 0 : (rnd.nextBool() ? 5 : 3);
    for (int i = 1; i < len; ++i)
    {
        int d = mv[deg[i - 1]][rnd.nextInt (4)];
        if (d == deg[i - 1]) d = mv[deg[i - 1]][0];
        deg[i] = d;
    }
    if (len >= 4 && deg[len - 1] == 0) deg[len - 1] = minorGenre ? 4 : 4;   // end away from home so the loop pulls back
}

// ---------------- melody generator ----------------
// One rhythmic motif is reused across chords (sounds composed, not random); notes are chord tones with passing scale notes.
struct Melody
{
    static constexpr int maxChords = 8, maxSteps = 32;
    std::array<std::array<int, maxSteps>, maxChords> note {};   // -1 = rest
    std::array<std::array<int, maxSteps>, maxChords> len {};
};
inline void makeMelody (Melody& m, juce::int64 seed, float density, int stepsPerChord, int numChords, const Chord* chords, int key, int scale, int octave)
{
    juce::Random rnd (seed);
    const int steps = juce::jlimit (4, Melody::maxSteps, stepsPerChord);
    std::array<bool, Melody::maxSteps> motif {};
    static const float weight[16] { 1.0f, .2f, .45f, .3f, .7f, .2f, .55f, .35f, .85f, .2f, .45f, .3f, .6f, .3f, .5f, .4f };   // downbeats likelier
    for (int s = 0; s < steps; ++s) motif[(size_t) s] = rnd.nextFloat() < weight[s % 16] * (0.35f + 0.9f * density);
    motif[0] = true;
    const int centre = 72 + 12 * octave;
    int prev = centre;
    for (int c = 0; c < Melody::maxChords; ++c)
    {
        const Chord& ch = chords[c % juce::jmax (1, numChords)];
        for (int s = 0; s < Melody::maxSteps; ++s) { m.note[(size_t) c][(size_t) s] = -1; m.len[(size_t) c][(size_t) s] = 0; }
        for (int s = 0; s < steps; ++s)
        {
            if (! motif[(size_t) s]) continue;
            int target;
            const bool strong = s % 4 == 0;
            if (strong || rnd.nextFloat() < 0.6f)
            {   // nearest chord tone to the previous note, in the melody range
                int best = prev, bd = 99;
                for (int i = 0; i < ch.count; ++i)
                    for (int o = -2; o <= 2; ++o)
                    {
                        const int cand = ((ch.n[(size_t) i] % 12) + 12) % 12 + 12 * (centre / 12 + o);
                        const int d = std::abs (cand - prev) + (std::abs (cand - centre) > 9 ? 6 : 0) + (cand == prev ? 2 : 0);
                        if (d < bd) { bd = d; best = cand; }
                    }
                target = best;
            }
            else
            {   // step to a neighbouring scale note
                int n = prev + (rnd.nextBool() ? 1 : -1);
                for (int k = 0; k < 3; ++k)
                {
                    const int deg = ((n - key) % 12 + 12) % 12; bool ok = false;
                    for (int d = 0; d < 7; ++d) if (degreeSemi (scale, d) == deg) ok = true;
                    if (ok) break; n += n > prev ? 1 : -1;
                }
                target = n;
            }
            int l = 1; while (s + l < steps && ! motif[(size_t) (s + l)] && l < 4) ++l;
            m.note[(size_t) c][(size_t) s] = juce::jlimit (48, 96, target); m.len[(size_t) c][(size_t) s] = l;
            prev = target;
        }
    }
}
} // namespace station
