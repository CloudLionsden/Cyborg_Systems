// CYBORG STATION - polyphonic synth with 8 original sound engines (all synthesized, no samples).
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

namespace station
{
inline const juce::StringArray& soundNames()
{
    static const juce::StringArray s { "Dark Piano", "Rhodes", "Pluck Guitar", "Supersaw Pad", "Bells", "Choir", "Strings", "Organ",
                                       "808 Bass", "Flute", "Brass", "Synth Lead", "Mallet", "Koto", "Harp", "Vox Pad" };
    return s;
}
inline const juce::StringArray& soundCharacter()
{
    static const juce::StringArray s { "HARDNESS", "BARK", "DAMPING", "DETUNE", "METAL", "VOWEL", "VIBRATO", "DRAWBARS",
                                       "DECAY", "BREATH", "BITE", "PULSE", "WOOD", "BEND", "SOFTNESS", "MOTION" };
    return s;
}

struct SoundParams { int sound = 0; float tone = .6f, character = .5f, attack = .005f, release = .4f, width = .6f, volume = .8f, drive = 0.0f, glide = 0.0f; int octave = 0; };

class Synth
{
public:
    static constexpr int maxVoices = 32;
    static constexpr float twoPi = 6.283185307f;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& v : voices) { v.ks.assign ((size_t) (fs / 25.0) + 4, 0.0f); v.active = false; }
    }

    void noteOn (int note, float velocity, const SoundParams& p, bool melody, int delaySamples = 0)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& x : voices) if (x.age > v->age) v = &x; }   // steal the oldest
        const float target = 440.0f * std::pow (2.0f, (note + 12 * p.octave - 69) / 12.0f);
        v->start (note, velocity, p, melody, fs, delaySamples, ++counter, p.glide > 0.001f && lastFreq > 0 ? lastFreq : target);
        lastFreq = target;
    }
    void noteOff (int note, bool melody) { for (auto& v : voices) if (v.active && v.note == note && v.melody == melody && ! v.releasing) v.release(); }
    void allOff() { for (auto& v : voices) if (v.active) v.release(); }
    void kill() { for (auto& v : voices) v.active = false; }

    // renders (adds) into L/R
    void render (float* L, float* R, int n)
    {
        for (auto& v : voices) if (v.active) v.render (L, R, n, fs);
    }
    int activeCount() const { int c = 0; for (auto& v : voices) if (v.active) ++c; return c; }

private:
    struct SVF   // Cytomic state-variable low-pass
    {
        float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0;
        void set (float cutoff, float q, double fs)
        {
            const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (20.0f, (float) (fs * 0.45), cutoff) / (float) fs), k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        float lp (float x) { const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return v2; }
        float bp (float x) { const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return v1; }
        void reset() { ic1 = ic2 = 0; }
    };

    static float polyBlep (float t, float dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    struct Voice
    {
        bool active = false, melody = false, releasing = false;
        int note = 60, sound = 0, delay = 0; juce::uint64 age = 0;
        float vel = 1, freq = 440, env = 0, envTarget = 1, atkCoef = 0, decCoef = 0, relCoef = 0, sustain = 1, t = 0, panL = .7f, panR = .7f;
        SoundParams p;
        std::array<double, 8> ph {}; std::array<float, 8> amp {}, ampDecay {}, inc {};
        SVF f1, f2, f3, f4; float noiseEnv = 0, lastKS = 0; std::vector<float> ks; int ksPos = 0; float ksLen = 100;
        juce::Random rnd; int stage = 0;   // 0 attack, 1 decay/sustain, 2 release
        float glideFreq = 440, glideCoef = 1, cutoffBase = 2000; int filtCount = 0; double fsD = 44100;

        void start (int n, float v, const SoundParams& sp, bool mel, double fs, int d, juce::uint64 a, float fromFreq)
        {
            active = true; releasing = false; melody = mel; note = n; vel = v; p = sp; sound = sp.sound; delay = d; age = a;
            freq = 440.0f * std::pow (2.0f, (n + 12 * sp.octave - 69) / 12.0f); env = 0; stage = 0; t = 0;
            glideFreq = fromFreq; glideCoef = sp.glide > 0.001f ? 1.0f - std::exp (-1.0f / ((float) fs * sp.glide * 0.3f)) : 1.0f;
            filtCount = 0;
            const float spread = (float) ((n * 7919) % 100) / 100.0f - 0.5f;                    // fixed pan per note
            const float pan = 0.5f + spread * sp.width;
            panL = std::cos (pan * 1.5708f); panR = std::sin (pan * 1.5708f);
            for (auto& x : ph) x = rnd.nextDouble();
            f1.reset(); f2.reset(); f3.reset(); f4.reset();
            const float fsF = (float) fs;
            // per-sound envelope shape
            float attack = sp.attack, decay = 1.2f, sus = 1.0f;
            switch (sound)
            {
                case 0: decay = 2.5f + 3.0f * (1.0f - (n - 36) / 60.0f); sus = 0.0f; break;   // piano: lower notes ring longer
                case 1: decay = 3.0f; sus = 0.0f; break;
                case 2: decay = 4.0f; sus = 0.0f; break;
                case 4: decay = 4.5f; sus = 0.0f; break;
                case 3: case 5: case 6: attack = juce::jmax (attack, 0.08f); break;
                case 8: decay = 0.4f + 4.0f * sp.character; sus = 0.0f; break;           // 808: DECAY = how long it rings
                case 9: attack = juce::jmax (attack, 0.04f); break;                     // flute breathes in
                case 10: decay = 0.6f; sus = 0.8f; break;                               // brass swell then hold
                case 12: decay = 0.35f + 0.9f * (1.0f - sp.character); sus = 0.0f; break; // mallet
                case 13: decay = 3.0f; sus = 0.0f; break;
                case 14: decay = 6.0f; sus = 0.0f; break;
                case 15: attack = juce::jmax (attack, 0.25f); break;
                default: break;
            }
            atkCoef = 1.0f - std::exp (-1.0f / (fsF * juce::jmax (0.001f, attack) * 0.3f));
            decCoef = std::exp (-1.0f / (fsF * decay * 0.35f));
            relCoef = std::exp (-1.0f / (fsF * juce::jmax (0.02f, sp.release) * 0.3f));
            sustain = sus;
            // sound-specific setup
            if (sound == 0)   // piano partials with stretch (inharmonicity) and faster decay up high
            {
                const float B = 0.00035f;
                for (int k = 0; k < 8; ++k)
                {
                    const float kk = (float) (k + 1), fk = freq * kk * std::sqrt (1.0f + B * kk * kk);
                    inc[(size_t) k] = fk < fsF * 0.45f ? fk / fsF : 0.0f;
                    amp[(size_t) k] = (1.0f / std::pow (kk, 1.1f + (1.0f - sp.character) * 0.6f)) * (0.6f + 0.4f * v);
                    ampDecay[(size_t) k] = std::exp (-1.0f / (fsF * (1.6f / (0.4f + 0.45f * kk))));
                }
                noiseEnv = 0.25f * v * (0.4f + sp.character);
            }
            if (sound == 2 || sound == 13 || sound == 14)   // Karplus-Strong strings (guitar, koto, harp): excitation shaped by TONE
            {
                ksLen = juce::jlimit (2.0f, (float) ks.size() - 2.0f, fsF / freq);
                SVF ex; ex.set ((sound == 14 ? 400.0f : 800.0f) + (sound == 14 ? 3000.0f : 9000.0f) * sp.tone * v, 0.7f, fs);
                for (size_t i = 0; i < ks.size(); ++i)
                {
                    float e = rnd.nextFloat() * 2.0f - 1.0f;
                    if (sound == 14 && i < (size_t) ksLen) e = 0.6f * e + std::sin (6.2831853f * (float) i / ksLen);   // harp: rounder pluck
                    ks[i] = i < (size_t) ksLen ? ex.lp (e) * 1.6f * v : 0.0f;
                }
                ksPos = (int) std::ceil (ksLen); lastKS = 0;   // read pointer starts on the noise burst
            }
            if (sound == 5) { f2.set (800, 6, fs); f3.set (1150, 7, fs); f4.set (2900, 8, fs); }
            if (sound == 9) f2.set (juce::jmin ((float) fs * 0.4f, freq * 2.0f), 2.5f, fs);    // breath noise around the note
            fsD = fs; cutoffBase = 200.0f * std::pow (80.0f, sp.tone);
        }

        void release() { releasing = true; stage = 2; }

        void render (float* L, float* R, int n, double fs)
        {
            const float fsF = (float) fs, invFs = 1.0f / fsF;
            // filter cutoff from TONE (and velocity)
            const float cutoff = 200.0f * std::pow (80.0f, p.tone) * (0.6f + 0.4f * vel);
            f1.set (cutoff, 0.75f, fs);
            if (sound == 5)
            {   // choir vowel morph: A -> O -> U
                const float v = p.character;
                f2.set (juce::jmap (v, 800.0f, 350.0f), 6, fs); f3.set (juce::jmap (v, 1150.0f, 700.0f), 7, fs); f4.set (juce::jmap (v, 2900.0f, 2500.0f), 8, fs);
            }
            const float gain = p.volume * 0.22f;
            for (int i = 0; i < n; ++i)
            {
                if (delay > 0) { --delay; continue; }
                // envelope
                if (stage == 0) { env += (1.05f - env) * atkCoef; if (env >= 1.0f) { env = 1.0f; stage = 1; } }
                else if (stage == 1) env = sustain + (env - sustain) * decCoef;
                else env *= relCoef;
                if (stage == 2 && env < 0.0005f) { active = false; return; }
                if (stage == 1 && sustain == 0.0f && env < 0.0005f) { active = false; return; }
                t += invFs;

                float s = 0;
                if (glideCoef < 1.0f) { glideFreq += (freq - glideFreq) * glideCoef; }
                const float f0 = glideCoef < 1.0f ? glideFreq : freq;
                switch (sound)
                {
                    case 0: {   // Dark Piano
                        for (int k = 0; k < 8; ++k)
                        {
                            if (inc[(size_t) k] <= 0) continue;
                            ph[(size_t) k] += inc[(size_t) k]; if (ph[(size_t) k] >= 1) ph[(size_t) k] -= 1;
                            s += std::sin (twoPi * (float) ph[(size_t) k]) * amp[(size_t) k];
                            amp[(size_t) k] *= ampDecay[(size_t) k];
                        }
                        if (noiseEnv > 0.0001f) { s += (rnd.nextFloat() * 2 - 1) * noiseEnv; noiseEnv *= 0.995f; }
                        s = f1.lp (s) * 1.2f; break; }
                    case 1: {   // Rhodes (FM tine)
                        const float idx = (0.4f + 3.2f * p.character * vel) * std::exp (-t * 3.0f) + 0.25f;
                        ph[0] += freq * invFs; if (ph[0] >= 1) ph[0] -= 1;
                        ph[1] += freq * invFs; if (ph[1] >= 1) ph[1] -= 1;
                        ph[2] += freq * 14.0f * invFs; if (ph[2] >= 1) ph[2] -= 1;
                        s = std::sin (twoPi * (float) ph[0] + idx * std::sin (twoPi * (float) ph[1]));
                        s += std::sin (twoPi * (float) ph[2]) * 0.12f * vel * std::exp (-t * 25.0f);
                        s = f1.lp (s); break; }
                    case 2: {   // Pluck Guitar (Karplus-Strong)
                        const float rp = (float) ksPos - ksLen; float r = rp; while (r < 0) r += (float) ks.size();
                        const int i0 = (int) r; const float fr = r - (float) i0; const int i1 = (i0 + 1) % (int) ks.size();
                        const float out = ks[(size_t) i0] + fr * (ks[(size_t) i1] - ks[(size_t) i0]);
                        const float nv = (out + lastKS) * 0.5f * (0.9995f - 0.012f * p.character);   // DAMPING: higher = shorter, darker
                        lastKS = out; ks[(size_t) ksPos] = nv; ksPos = (ksPos + 1) % (int) ks.size();
                        s = f1.lp (out) * 3.6f; break; }
                    case 3: {   // Supersaw Pad (7 band-limited saws)
                        static const float det[7] { -1.0f, -0.62f, -0.31f, 0.0f, 0.29f, 0.6f, 1.0f };
                        const float spread = 0.04f + 0.5f * p.character;   // semitones
                        for (int k = 0; k < 7; ++k)
                        {
                            const float f = freq * std::pow (2.0f, det[k] * spread / 12.0f), dt = f * invFs;
                            const int idx = k % 8; ph[(size_t) idx] += dt; if (ph[(size_t) idx] >= 1) ph[(size_t) idx] -= 1;
                            const float x = (float) ph[(size_t) idx];
                            s += (2.0f * x - 1.0f - polyBlep (x, dt)) * (k == 3 ? 0.3f : 0.2f);
                        }
                        s = f1.lp (s) * 0.9f; break; }
                    case 4: {   // Bells (inharmonic FM)
                        const float ratio = 3.5f + 1.3f * p.character, idx = 3.5f * vel * std::exp (-t * 1.2f) + 0.3f;
                        ph[0] += freq * invFs; if (ph[0] >= 1) ph[0] -= 1;
                        ph[1] += freq * ratio * invFs; if (ph[1] >= 1) ph[1] -= 1;
                        ph[2] += freq * 2.76f * invFs; if (ph[2] >= 1) ph[2] -= 1;
                        s = std::sin (twoPi * (float) ph[0] + idx * std::sin (twoPi * (float) ph[1]));
                        s += 0.3f * std::sin (twoPi * (float) ph[2]) * std::exp (-t * 2.5f);
                        s = f1.lp (s) * 0.9f; break; }
                    case 5: {   // Choir (saws + breath through vowel formants)
                        const float vib = 1.0f + 0.006f * juce::jmin (1.0f, t * 2.0f) * std::sin (twoPi * 5.2f * t);
                        float src = 0;
                        for (int k = 0; k < 3; ++k)
                        {
                            const float f = freq * vib * (k == 0 ? 1.0f : k == 1 ? 1.004f : 0.996f), dt = f * invFs;
                            ph[(size_t) k] += dt; if (ph[(size_t) k] >= 1) ph[(size_t) k] -= 1;
                            const float x = (float) ph[(size_t) k]; src += 2.0f * x - 1.0f - polyBlep (x, dt);
                        }
                        src += (rnd.nextFloat() * 2 - 1) * 0.15f;
                        s = (f2.bp (src) * 1.2f + f3.bp (src) * 0.8f + f4.bp (src) * 0.35f) * 0.9f;
                        s = f1.lp (s) * 0.26f; break; }
                    case 6: {   // Strings ensemble
                        static const float det[5] { -0.12f, -0.05f, 0.0f, 0.06f, 0.11f };
                        const float vibAmt = 0.004f * p.character * juce::jmin (1.0f, t * 1.5f);
                        for (int k = 0; k < 5; ++k)
                        {
                            const float f = freq * std::pow (2.0f, det[k] / 12.0f) * (1.0f + vibAmt * std::sin (twoPi * (5.0f + (float) k * 0.3f) * t)), dt = f * invFs;
                            ph[(size_t) k] += dt; if (ph[(size_t) k] >= 1) ph[(size_t) k] -= 1;
                            const float x = (float) ph[(size_t) k]; s += (2.0f * x - 1.0f - polyBlep (x, dt)) * 0.22f;
                        }
                        s = f1.lp (s); break; }
                    case 8: {   // 808 Bass: sine with a pitch punch, click and drive
                        const float punch = 1.0f + 1.5f * std::exp (-t * 40.0f) * (0.4f + 0.6f * p.tone);
                        ph[0] += f0 * punch * invFs; if (ph[0] >= 1) ph[0] -= 1;
                        float x = std::sin (twoPi * (float) ph[0]) + 0.08f * std::sin (2.0f * twoPi * (float) ph[0]);
                        if (t < 0.004f) x += (1.0f - t / 0.004f) * 0.35f * p.tone;
                        const float dr = 1.0f + 9.0f * p.drive;
                        s = std::tanh (x * dr) / std::tanh (dr) * 2.4f; break; }
                    case 9: {   // Flute: soft sine + breath, delayed vibrato
                        const float vib = 1.0f + 0.004f * juce::jmin (1.0f, t * 1.2f) * std::sin (twoPi * 5.0f * t);
                        ph[0] += f0 * vib * invFs; if (ph[0] >= 1) ph[0] -= 1;
                        const float x = (float) ph[0];
                        float tone = std::sin (twoPi * x) + 0.18f * std::sin (2 * twoPi * x) + 0.08f * std::sin (3 * twoPi * x);
                        const float breath = f2.bp (rnd.nextFloat() * 2 - 1) * (0.25f + 0.9f * p.character) * (0.4f + 0.6f * std::exp (-t * 6.0f));
                        s = f1.lp (tone * 0.8f + breath); break; }
                    case 10: {  // Brass: detuned saws with a "blat" filter envelope
                        if ((filtCount++ & 15) == 0)
                        {
                            const float envF = std::exp (-t * (6.0f - 3.0f * p.character));
                            f2.set (juce::jmin (16000.0f, 300.0f + (cutoffBase * 0.8f + 2500.0f * p.character) * (0.35f + 0.65f * envF) * vel), 0.9f, fsD);
                        }
                        float sum = 0;
                        for (int k = 0; k < 3; ++k)
                        {
                            const float f = f0 * (k == 0 ? 1.0f : k == 1 ? 1.003f : 0.997f), dt = f * invFs;
                            ph[(size_t) k] += dt; if (ph[(size_t) k] >= 1) ph[(size_t) k] -= 1;
                            const float x = (float) ph[(size_t) k]; sum += (2 * x - 1 - polyBlep (x, dt)) * 0.33f;
                        }
                        s = f2.lp (sum) * 1.3f; break; }
                    case 11: {  // Synth Lead: saw + pulse, unison, glide, drive
                        const float pw = 0.5f - 0.4f * p.character;
                        float sum = 0;
                        for (int k = 0; k < 3; ++k)
                        {
                            const float f = f0 * (k == 0 ? 1.0f : k == 1 ? 1.006f : 0.994f), dt = f * invFs;
                            ph[(size_t) k] += dt; if (ph[(size_t) k] >= 1) ph[(size_t) k] -= 1;
                            const float x = (float) ph[(size_t) k];
                            const float saw = 2 * x - 1 - polyBlep (x, dt);
                            float x2 = x + (1.0f - pw); if (x2 >= 1) x2 -= 1;
                            const float pulse = (x < pw ? 1.0f : -1.0f) + polyBlep (x, dt) - polyBlep (x2, dt);
                            sum += (saw * 0.5f + pulse * 0.4f) * (k == 0 ? 0.5f : 0.3f);
                        }
                        const float dr = 1.0f + 6.0f * p.drive;
                        s = std::tanh (f1.lp (sum) * dr) / std::tanh (dr) * 0.9f; break; }
                    case 12: {  // Mallet: marimba (WOOD high) to kalimba/vibes (WOOD low)
                        const float ratio = 3.0f + 1.0f * p.character, idx = (1.2f + 2.0f * vel) * std::exp (-t * 18.0f);
                        ph[0] += f0 * invFs; if (ph[0] >= 1) ph[0] -= 1;
                        ph[1] += f0 * ratio * invFs; if (ph[1] >= 1) ph[1] -= 1;
                        ph[2] += f0 * 4.0f * invFs; if (ph[2] >= 1) ph[2] -= 1;
                        s = std::sin (twoPi * (float) ph[0] + idx * std::sin (twoPi * (float) ph[1]));
                        s += 0.25f * std::sin (twoPi * (float) ph[2]) * std::exp (-t * 30.0f);
                        s = f1.lp (s) * 1.1f; break; }
                    case 13: case 14: {   // Koto (with a little pitch bend) and Harp: plucked strings
                        const float bend = sound == 13 ? 1.0f + 0.03f * p.character * std::exp (-t * 12.0f) : 1.0f;
                        const float len = ksLen / bend;
                        const float rp = (float) ksPos - len; float r = rp; while (r < 0) r += (float) ks.size();
                        const int i0 = (int) r; const float fr = r - (float) i0; const int i1 = (i0 + 1) % (int) ks.size();
                        const float out = ks[(size_t) i0] + fr * (ks[(size_t) i1] - ks[(size_t) i0]);
                        const float loss = sound == 14 ? 0.9998f - 0.004f * (1.0f - p.character) : 0.9990f;
                        const float nv = (out + lastKS) * 0.5f * loss;
                        lastKS = out; ks[(size_t) ksPos] = nv; ksPos = (ksPos + 1) % (int) ks.size();
                        s = f1.lp (out) * (sound == 14 ? 0.85f : 3.2f); break; }
                    case 15: {  // Vox Pad: breathy "ooh/aah" pad whose vowel slowly moves
                        const float mv = 0.5f + 0.5f * std::sin (twoPi * (0.07f + 0.25f * p.character) * t + (float) note);
                        if ((filtCount++ & 31) == 0)
                        {
                            f2.set (juce::jmap (mv, 750.0f, 380.0f), 5, fsD); f3.set (juce::jmap (mv, 1150.0f, 800.0f), 6, fsD); f4.set (2700.0f, 7, fsD);
                        }
                        float src = 0;
                        for (int k = 0; k < 2; ++k)
                        {
                            const float f = f0 * (k == 0 ? 0.998f : 1.002f), dt = f * invFs;
                            ph[(size_t) k] += dt; if (ph[(size_t) k] >= 1) ph[(size_t) k] -= 1;
                            const float x = (float) ph[(size_t) k]; src += 2 * x - 1 - polyBlep (x, dt);
                        }
                        src = src * 0.7f + (rnd.nextFloat() * 2 - 1) * 0.35f;
                        s = (f2.bp (src) + f3.bp (src) * 0.7f + f4.bp (src) * 0.25f) * 0.45f;
                        s = f1.lp (s) * 1.2f; break; }
                    default: {  // Organ (drawbars 16', 8', 5 1/3', 4', 2 2/3')
                        static const float ratio[5] { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f };
                        const float c = p.character;
                        const float level[5] { 0.6f, 1.0f, 0.25f + 0.6f * c, 0.2f + 0.7f * c, 0.5f * c };
                        for (int k = 0; k < 5; ++k)
                        {
                            ph[(size_t) k] += freq * ratio[k] * invFs; if (ph[(size_t) k] >= 1) ph[(size_t) k] -= 1;
                            s += std::sin (twoPi * (float) ph[(size_t) k]) * level[k] * 0.35f;
                        }
                        if (t < 0.006f) s += (rnd.nextFloat() * 2 - 1) * 0.08f;   // key click
                        s = f1.lp (s); break; }
                }
                const float out = s * env * vel * gain;
                L[i] += out * panL; R[i] += out * panR;
            }
        }
    };

    std::array<Voice, maxVoices> voices; double fs = 44100; juce::uint64 counter = 0; float lastFreq = 0;
};
} // namespace station
