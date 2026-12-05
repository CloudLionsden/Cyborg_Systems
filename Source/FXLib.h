// CYBORG FX library: 24 original effects. Each has AMOUNT (how much) and CHARACTER (how it sounds).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <memory>

namespace cyfx
{
static constexpr float kPi = 3.14159265358979f;
inline float beatSec (double bpm) { return (float) (60.0 / juce::jlimit (40.0, 300.0, bpm)); }
inline float crossMix (float dry, float wet, float amt) { return dry * (1.0f - amt) + wet * amt; }

struct FX
{
    virtual ~FX() = default;
    virtual void prepare (double sr) = 0;
    virtual void reset() {}
    virtual void process (float* L, float* R, int n, float amt, float chr, double bpm) = 0;
    virtual void setTuning (int /*key*/, int /*scale*/) {}   // used by Hard Tune and Talkbox
};

// simple stereo delay line
struct Delay
{
    std::vector<float> l, r; int size = 1, w = 0;
    void prepare (int samples) { size = juce::jmax (4, samples); l.assign ((size_t) size, 0.f); r.assign ((size_t) size, 0.f); w = 0; }
    void clear() { std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); }
    void push (float a, float b) { l[(size_t) w] = a; r[(size_t) w] = b; w = (w + 1) % size; }
    float readL (float d) const { return read (l, d); }
    float readR (float d) const { return read (r, d); }
    float read (const std::vector<float>& b, float d) const
    {
        d = juce::jlimit (1.0f, (float) size - 2.0f, d);
        float p = (float) w - d; while (p < 0) p += (float) size;
        int i0 = (int) p; float f = p - (float) i0; int i1 = (i0 + 1) % size;
        return b[(size_t) i0] + f * (b[(size_t) i1] - b[(size_t) i0]);
    }
};

// ===================== tuning helpers =====================
inline const juce::StringArray& keyNames() { static const juce::StringArray k { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return k; }
inline const juce::StringArray& scaleNames() { static const juce::StringArray s { "Chromatic", "Major", "Minor", "Harmonic Minor", "Minor Pentatonic", "Major Pentatonic" }; return s; }
inline bool inScale (int note, int key, int scale)
{
    static const uint16_t masks[6] = { 0xFFF,
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),
        (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9) };
    const int deg = ((note - key) % 12 + 12) % 12;
    return (masks[juce::jlimit (0, 5, scale)] >> deg) & 1;
}
inline float snapToScale (float midi, int key, int scale)
{
    const int base = (int) std::floor (midi);
    float best = midi, bestDist = 99.0f;
    for (int n = base - 6; n <= base + 6; ++n)
        if (inScale (n, key, scale) && std::abs ((float) n - midi) < bestDist) { bestDist = std::abs ((float) n - midi); best = (float) n; }
    return best;
}
// like snapToScale, but a tie between two scale notes goes in direction dir (+1 up, -1 down)
inline float snapToScaleDir (float midi, int key, int scale, int dir)
{
    const int base = (int) std::floor (midi);
    float best = midi, bestDist = 99.0f;
    for (int n = base - 6; n <= base + 6; ++n)
        if (inScale (n, key, scale))
        {
            const float dist = std::abs ((float) n - midi);
            if (dist < bestDist - 0.01f || (std::abs (dist - bestDist) <= 0.01f && ((float) n - best) * (float) dir > 0)) { bestDist = dist; best = (float) n; }
        }
    return best;
}
inline float hzToMidi (float hz) { return 69.0f + 12.0f * std::log2 (hz / 440.0f); }
inline float midiToHz (float m) { return 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f); }

// YIN pitch detector, run on a decimated copy of the signal (~11 kHz) so it stays cheap. Finds 60 Hz - 1 kHz.
struct PitchDetector
{
    double fs = 44100, dfs = 11025; int dec = 4, accN = 0, w = 0, hop = 0;
    float acc = 0, freq = 0, level = 0;
    static constexpr int ringSize = 1024, W = 384, hopSize = 48;
    std::array<float, ringSize> ring {}; std::array<float, ringSize> frame {}; std::array<float, 260> d {};
    void prepare (double sr) { fs = sr; dec = juce::jmax (1, (int) std::round (sr / 11025.0)); dfs = sr / dec; ring.fill (0); w = accN = hop = 0; acc = freq = level = 0; }
    bool push (float x)   // returns true when a new estimate is ready
    {
        acc += x; if (++accN < dec) return false;
        ring[(size_t) w] = acc / (float) accN; acc = 0; accN = 0; w = (w + 1) % ringSize;
        if (++hop < hopSize) return false;
        hop = 0; analyse(); return true;
    }
    void analyse()
    {
        const int minLag = juce::jmax (2, (int) (dfs / 1000.0)), maxLag = juce::jmin ((int) d.size() - 2, (int) (dfs / 60.0));
        const int len = W + maxLag + 2;
        for (int i = 0; i < len; ++i) frame[(size_t) i] = ring[(size_t) ((w - len + i + ringSize) % ringSize)];
        float e = 0; for (int i = 0; i < W; ++i) e += frame[(size_t) i] * frame[(size_t) i];
        level = std::sqrt (e / W);
        if (level < 0.004f) { freq = 0; return; }
        d[0] = 1; float running = 0;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float sum = 0;
            for (int j = 0; j < W; ++j) { const float df = frame[(size_t) j] - frame[(size_t) (j + tau)]; sum += df * df; }
            running += sum;
            d[(size_t) tau] = running > 0 ? sum * (float) tau / running : 1.0f;
        }
        int tau = -1;
        for (int t = minLag; t < maxLag; ++t)
            if (d[(size_t) t] < 0.15f) { while (t + 1 < maxLag && d[(size_t) (t + 1)] < d[(size_t) t]) ++t; tau = t; break; }
        if (tau < 0) { freq = 0; return; }
        const float a = d[(size_t) (tau - 1)], b = d[(size_t) tau], c = d[(size_t) (tau + 1)];
        const float den = a - 2 * b + c, shift = std::abs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f;
        freq = (float) (dfs / (tau + juce::jlimit (-0.5f, 0.5f, shift)));
    }
};

// Pitch shifter for voices: two crossfading taps whose window is a whole number of pitch periods,
// so the taps stay in phase (no hollow comb sound) when the shift is small.
struct VoiceShifter
{
    Delay d; double fs = 44100; float ph[2] { 0, 0.5f }, win[2] { 1000, 1000 }, target = 1000;
    void prepare (double sr) { fs = sr; d.prepare ((int) (sr * 0.25)); target = win[0] = win[1] = (float) (sr * 0.03); ph[0] = 0; ph[1] = 0.5f; }
    void setPeriod (float periodSamples)
    {
        if (periodSamples <= 0) { target = (float) (fs * 0.03); return; }
        const float k = std::ceil ((float) (fs * 0.012) / periodSamples);
        target = juce::jlimit ((float) (fs * 0.01), (float) (fs * 0.09), 2.0f * periodSamples * k);
    }
    void process (float inL, float inR, float ratio, float& oL, float& oR)
    {
        d.push (inL, inR);
        float sL = 0, sR = 0, gs = 0;
        for (int t = 0; t < 2; ++t)
        {
            ph[t] += (1.0f - ratio) / win[t];
            if (ph[t] >= 1.0f || ph[t] < 0.0f) { ph[t] -= std::floor (ph[t]); win[t] = target; }   // re-size only at silence
            const float g = std::sin (kPi * ph[t]), delay = ph[t] * win[t] + 2.0f;
            sL += d.readL (delay) * g; sR += d.readR (delay) * g; gs += g;
        }
        const float norm = 1.0f / juce::jmax (0.6f, gs);
        oL = sL * norm; oR = sR * norm;
    }
};

// Finds the key of a piece of audio: builds a 12-note "chroma" profile from FFTs, then matches it against
// the Krumhansl-Kessler major and minor key profiles (the standard method in music-information research).
struct KeyResult { int key = 0; bool minor = false; float confidence = 0; };
inline KeyResult detectKey (const float* mono, int numSamples, double sr)
{
    constexpr int order = 13, N = 1 << order;          // 8192-point FFT on audio decimated to ~11 kHz => ~1.3 Hz bins
    const int dec = juce::jmax (1, (int) std::round (sr / 11025.0)); const double fs = sr / dec;
    std::vector<float> x ((size_t) (numSamples / dec + 1));
    for (int i = 0, j = 0; i + dec <= numSamples; i += dec, ++j) { float a = 0; for (int k = 0; k < dec; ++k) a += mono[i + k]; x[(size_t) j] = a / dec; }
    juce::dsp::FFT fft (order); juce::dsp::WindowingFunction<float> win ((size_t) N, juce::dsp::WindowingFunction<float>::hann);
    std::vector<float> buf ((size_t) N * 2); std::array<double, 12> chroma {}, bass {}, opening {};
    const size_t openingEnd = juce::jmax ((size_t) N, x.size() / 8);
    for (size_t start = 0; start + N <= x.size(); start += N / 2)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        std::copy (x.begin() + (long) start, x.begin() + (long) start + N, buf.begin());
        win.multiplyWithWindowingTable (buf.data(), (size_t) N);
        fft.performFrequencyOnlyForwardTransform (buf.data());
        for (int b = 1; b < N / 2; ++b)
        {
            const double hz = b * fs / N;
            if (hz < 60 || hz > 2100) continue;
            const double midi = 69 + 12 * std::log2 (hz / 440.0), frac = midi - std::round (midi);
            if (std::abs (frac) > 0.35) continue;   // ignore energy between notes
            const double e = std::sqrt (buf[(size_t) b]) * (1.0 - std::abs (frac));
            const size_t pc = (size_t) ((((int) std::round (midi)) % 12 + 12) % 12);
            chroma[pc] += e;
            if (hz < 130) bass[pc] += e;                 // the bass usually sits on the home note
            if (start < openingEnd) opening[pc] += e;    // songs and loops usually start on the home chord
        }
    }
    static const double maj[12] { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double mnr[12] { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    auto corr = [&] (const double* prof, int key)
    {
        double mx = 0, my = 0; for (int i = 0; i < 12; ++i) { mx += chroma[(size_t) i]; my += prof[i]; } mx /= 12; my /= 12;
        double sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i) { const double a = chroma[(size_t) ((i + key) % 12)] - mx, b = prof[i] - my; sxy += a * b; sxx += a * a; syy += b * b; }
        return sxx > 0 ? sxy / std::sqrt (sxx * syy) : 0.0;
    };
    KeyResult best; double bestR = -2, second = -2;
    for (int k = 0; k < 12; ++k)
        for (int m = 0; m < 2; ++m)
        {
            const double r = corr (m ? mnr : maj, k);
            if (r > bestR) { second = bestR; bestR = r; best.key = k; best.minor = m == 1; }
            else if (r > second) second = r;
        }
    // Relative major/minor (e.g. C major / A minor) share all 7 notes, so decide by which note sounds like home:
    // the bass and the opening chord. Slight lean to minor, since the genres CYBORG targets are mostly minor.
    {
        const int majKey = best.minor ? (best.key + 3) % 12 : best.key, minKey = (majKey + 9) % 12;
        auto norm = [] (const std::array<double, 12>& a) { double t = 0; for (auto v : a) t += v; return t > 0 ? t : 1.0; };
        const double nb = norm (bass), no = norm (opening);
        auto home = [&] (int k) { return bass[(size_t) k] / nb + opening[(size_t) k] / no + 0.5 * chroma[(size_t) k] / norm (chroma); };
        const double hMaj = home (majKey), hMin = home (minKey) * 1.08;
        if (std::abs (hMaj - hMin) > 0.02) { best.minor = hMin > hMaj; best.key = best.minor ? minKey : majKey; }
    }
    best.confidence = (float) juce::jlimit (0.0, 1.0, (bestR - second) * 8.0 + bestR * 0.3);
    return best;
}

// granular two-head pitch shifter (used by Pitch, Harmonizer, Shimmer)
struct PitchVoice
{
    Delay d; double fs = 44100; float phase = 0, win = 1;
    void prepare (double sr) { fs = sr; win = (float) (sr * 0.06); d.prepare ((int) (sr * 0.2)); phase = 0; }
    void process (float inL, float inR, float semis, float& oL, float& oR)
    {
        d.push (inL, inR);
        const float ratio = std::pow (2.0f, semis / 12.0f);
        phase += (1.0f - ratio) / win; while (phase < 0) phase += 1; while (phase >= 1) phase -= 1;
        float p2 = phase + 0.5f; if (p2 >= 1) p2 -= 1;
        const float g1 = std::sin (kPi * phase), g2 = std::sin (kPi * p2);
        oL = d.readL (phase * win + 2) * g1 + d.readL (p2 * win + 2) * g2;
        oR = d.readR (phase * win + 2) * g1 + d.readR (p2 * win + 2) * g2;
    }
};

// ===================== the 24 effects =====================

struct Grain : FX   // CHARACTER: grain size & octave spray
{
    double fs = 44100; int size = 1, wp = 0, counter = 0; juce::AudioBuffer<float> buf; juce::Random rnd;
    struct G { bool on = false; double pos = 0, rate = 1; int age = 0, len = 1; float pan = .5f; }; std::array<G, 24> g;
    void prepare (double sr) override { fs = sr; size = (int) sr; buf.setSize (2, size); buf.clear(); wp = 0; counter = 0; for (auto& x : g) x.on = false; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const int interval = juce::jmax (64, (int) (fs * (0.09 - 0.07 * amt)));
        for (int i = 0; i < n; ++i)
        {
            buf.setSample (0, wp, L[i]); buf.setSample (1, wp, R[i]);
            if (--counter <= 0)
            {
                counter = interval;
                for (auto& x : g) if (! x.on)
                {
                    x.on = true; x.age = 0; x.len = (int) (fs * (0.02 + 0.18 * chr * rnd.nextFloat() + 0.03));
                    x.pos = wp - fs * (0.05 + 0.5 * rnd.nextFloat());
                    const float oct[] = { 0, 0, 12, -12, 7, 19 };
                    float s = rnd.nextFloat() < chr ? oct[rnd.nextInt (6)] : 0.0f;
                    x.rate = std::pow (2.0, (s + (rnd.nextFloat() - .5f) * .3f) / 12.0); x.pan = .2f + .6f * rnd.nextFloat(); break;
                }
            }
            float gl = 0, gr = 0;
            for (auto& x : g) if (x.on)
            {
                float w = .5f - .5f * std::cos (2 * kPi * (float) x.age / (float) x.len);
                int p = ((int) x.pos % size + size) % size;
                gl += buf.getSample (0, p) * w * x.pan; gr += buf.getSample (1, p) * w * (1 - x.pan);
                x.pos += x.rate; if (++x.age >= x.len) x.on = false;
            }
            wp = (wp + 1) % size;
            L[i] = crossMix (L[i], gl * 1.3f, .85f * amt); R[i] = crossMix (R[i], gr * 1.3f, .85f * amt);
        }
    }
};

struct Echo : FX    // CHARACTER: time 1/16 .. 1/2 (dotted at middle)
{
    Delay d; double fs = 44100; float lpL = 0, lpR = 0;
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * 4.5)); lpL = lpR = 0; }
    void reset() override { d.clear(); }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const float divs[] = { .25f, .5f, .75f, 1.f, 2.f };
        const float t = beatSec (bpm) * divs[juce::jlimit (0, 4, (int) (chr * 4.99f))] * (float) fs;
        const float fb = .15f + .6f * amt, wet = .6f * amt;
        for (int i = 0; i < n; ++i)
        {
            float dl = d.readL (t), dr = d.readR (t);
            lpL += .35f * (dl - lpL); lpR += .35f * (dr - lpR);
            d.push (L[i] + lpR * fb, R[i] + lpL * fb);
            L[i] += dl * wet; R[i] += dr * wet;
        }
    }
};

struct Space : FX   // CHARACTER: room size
{
    juce::Reverb rv;
    void prepare (double sr) override { rv.setSampleRate (sr); rv.reset(); }
    void reset() override { rv.reset(); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        juce::Reverb::Parameters p; p.roomSize = .3f + .69f * chr; p.damping = .35f; p.width = 1;
        p.wetLevel = .33f * amt; p.dryLevel = 1 - .45f * amt; rv.setParameters (p); rv.processStereo (L, R, n);
    }
};

struct Vinyl : FX   // CHARACTER: age (wow depth + crackle)
{
    Delay d; double fs = 44100, p1 = 0, p2 = 0; float lpL = 0, lpR = 0, hpL = 0, hpR = 0; juce::Random rnd;
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * .05)); p1 = p2 = 0; lpL = lpR = hpL = hpR = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float c = 1 - std::exp (-2 * kPi * (9000 - 6000 * amt) / (float) fs);
        for (int i = 0; i < n; ++i)
        {
            d.push (L[i], R[i]); p1 += .55 / fs; p2 += 6.5 / fs;
            const float m = (float) ((.004 + (.002 + .006 * chr) * amt * std::sin (2 * kPi * p1) + .0006 * amt * std::sin (2 * kPi * p2)) * fs);
            float l = d.readL (m), r = d.readR (m);
            lpL += c * (l - lpL); lpR += c * (r - lpR); hpL += .01f * (lpL - hpL); hpR += .01f * (lpR - hpR);
            float cr = rnd.nextFloat() < .0002f * (1 + 3 * chr) * amt ? (rnd.nextFloat() - .5f) * .5f * amt : 0.f;
            float hs = (rnd.nextFloat() - .5f) * .004f * amt;
            L[i] = crossMix (L[i], lpL - hpL * .6f + cr + hs, amt); R[i] = crossMix (R[i], lpR - hpR * .6f + cr + hs, amt);
        }
        if (p1 > 1) p1 -= 1;
        if (p2 > 1) p2 -= 1;
    }
};

struct Reverse : FX // CHARACTER: chunk 1/16 .. 1/2
{
    double fs = 44100; int size = 1, pos = 0, chunk = 1, playLen = 0; juce::AudioBuffer<float> rec, play;
    void prepare (double sr) override { fs = sr; size = (int) (sr * 3); rec.setSize (2, size); play.setSize (2, size); rec.clear(); play.clear(); pos = 0; chunk = 1; playLen = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const float divs[] = { .25f, .5f, 1.f, 2.f };
        const int want = juce::jlimit (512, size - 1, (int) (fs * beatSec (bpm) * divs[juce::jlimit (0, 3, (int) (chr * 3.99f))]));
        for (int i = 0; i < n; ++i)
        {
            if (pos >= chunk) { play.makeCopyOf (rec, true); playLen = chunk; chunk = want; pos = 0; }
            rec.setSample (0, pos, L[i]); rec.setSample (1, pos, R[i]);
            float l = 0, r = 0;
            if (pos < playLen) { int rp = playLen - 1 - pos; float w = std::sin (kPi * (float) pos / (float) playLen); l = play.getSample (0, rp) * w; r = play.getSample (1, rp) * w; }
            ++pos; L[i] = crossMix (L[i], l * 1.2f, amt); R[i] = crossMix (R[i], r * 1.2f, amt);
        }
    }
};

struct Drive : FX   // CHARACTER: tone dark .. bright. Runs at 2x sample rate to keep the distortion clean.
{
    float lpL = 0, lpR = 0; double fs = 44100;
    juce::dsp::Oversampling<float> os { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
    void prepare (double sr) override { fs = sr * 2; lpL = lpR = 0; os.initProcessing (8192); os.reset(); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float g = 1 + amt * 24, comp = 1 / std::tanh (g), c = 1 - std::exp (-2 * kPi * (800 + 14000 * chr) / (float) fs);
        float* ch[2] = { L, R };
        juce::dsp::AudioBlock<float> blk (ch, 2, (size_t) n);
        auto up = os.processSamplesUp (blk);
        auto* uL = up.getChannelPointer (0); auto* uR = up.getChannelPointer (1);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            float dl = std::tanh (uL[i] * g) * comp * .8f, dr = std::tanh (uR[i] * g) * comp * .8f;
            lpL += c * (dl - lpL); lpR += c * (dr - lpR);
            uL[i] = crossMix (uL[i], lpL, amt); uR[i] = crossMix (uR[i], lpR, amt);
        }
        os.processSamplesDown (blk);
    }
};

// modulated-delay family: chorus / flanger
struct ModDelay : FX
{
    Delay d; double fs = 44100, ph = 0; float base, depth, fbAmt; bool flanger;
    ModDelay (bool isFlanger) : base (isFlanger ? .002f : .012f), depth (isFlanger ? .0018f : .006f), fbAmt (isFlanger ? .7f : .15f), flanger (isFlanger) {}
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * .05)); ph = 0; }
    void reset() override { d.clear(); }
    void process (float* L, float* R, int n, float amt, float chr, double) override   // CHARACTER: rate
    {
        const double rate = flanger ? .05 + 1.5 * chr : .1 + 3.0 * chr;
        for (int i = 0; i < n; ++i)
        {
            ph += rate / fs; if (ph > 1) ph -= 1;
            const float mL = (float) ((base + depth * (.5 + .5 * std::sin (2 * kPi * ph))) * fs);
            const float mR = (float) ((base + depth * (.5 + .5 * std::sin (2 * kPi * ph + kPi * .5))) * fs);
            float wl = d.readL (mL), wr = d.readR (mR);
            d.push (L[i] + wl * fbAmt * amt, R[i] + wr * fbAmt * amt);
            L[i] = crossMix (L[i], (L[i] + wl) * .7f, amt); R[i] = crossMix (R[i], (R[i] + wr) * .7f, amt);
        }
    }
};

struct Phaser : FX  // CHARACTER: rate
{
    double fs = 44100, ph = 0; std::array<float, 12> zL {}, zR {}; float fbL = 0, fbR = 0;
    void prepare (double sr) override { fs = sr; ph = 0; zL.fill (0); zR.fill (0); fbL = fbR = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        for (int i = 0; i < n; ++i)
        {
            ph += (.05 + 2.0 * chr) / fs; if (ph > 1) ph -= 1;
            const float f = 300.0f * std::pow (12.0f, (float) (.5 + .5 * std::sin (2 * kPi * ph)));
            const float t = std::tan (kPi * f / (float) fs), a = (t - 1) / (t + 1);
            float l = L[i] + fbL * .6f * amt, r = R[i] + fbR * .6f * amt;
            for (int s = 0; s < 6; ++s)
            {
                float yl = a * l + zL[(size_t) s]; zL[(size_t) s] = l - a * yl; l = yl;
                float yr = a * r + zR[(size_t) s]; zR[(size_t) s] = r - a * yr; r = yr;
            }
            fbL = l; fbR = r;
            L[i] = crossMix (L[i], (L[i] + l) * .6f, amt); R[i] = crossMix (R[i], (R[i] + r) * .6f, amt);
        }
    }
};

struct AutoPan : FX // CHARACTER: rate 1 bar .. 1/16 (synced)
{
    double fs = 44100, ph = 0;
    void prepare (double sr) override { fs = sr; ph = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const float beats[] = { 4, 2, 1, .5f, .25f };
        const double inc = 1.0 / (beatSec (bpm) * beats[juce::jlimit (0, 4, (int) (chr * 4.99f))] * fs);
        for (int i = 0; i < n; ++i)
        {
            ph += inc; if (ph > 1) ph -= 1;
            const float p = .5f + .5f * amt * std::sin (2 * kPi * (float) ph);
            const float m = .5f * (L[i] + R[i]);
            L[i] = crossMix (L[i], m * std::cos (p * kPi * .5f) * 1.41f, amt); R[i] = crossMix (R[i], m * std::sin (p * kPi * .5f) * 1.41f, amt);
        }
    }
};

struct Tremolo : FX // CHARACTER: rate (synced)
{
    double fs = 44100, ph = 0;
    void prepare (double sr) override { fs = sr; ph = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const float beats[] = { 2, 1, .5f, .25f, .125f };
        const double inc = 1.0 / (beatSec (bpm) * beats[juce::jlimit (0, 4, (int) (chr * 4.99f))] * fs);
        for (int i = 0; i < n; ++i) { ph += inc; if (ph > 1) ph -= 1; const float g = 1 - amt * (.5f + .5f * std::sin (2 * kPi * (float) ph)); L[i] *= g; R[i] *= g; }
    }
};

struct PitchShift : FX  // CHARACTER: -12 .. +12 semitones. With a KEY/SCALE set, single notes land on scale notes.
{
    PitchVoice v; PitchDetector det; int key = 0, scale = 0; float shift = 0, target = 0, coef = 0.01f;
    void setTuning (int k, int sc) override { key = k; scale = sc; }
    void prepare (double sr) override { v.prepare (sr); det.prepare (sr); shift = target = 0; coef = 1.0f - std::exp (-1.0f / (float) (sr * 0.02)); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float semis = std::round ((chr - .5f) * 24.0f);
        if (scale == 0) target = semis;
        for (int i = 0; i < n; ++i)
        {
            if (scale != 0 && det.push (0.5f * (L[i] + R[i])))
            {
                if (det.freq > 0)
                {
                    const float m = hzToMidi (det.freq), root = std::round (m);
                    target = snapToScaleDir (root + semis, key, scale, semis >= 0 ? 1 : -1) - m;   // in-key, rounding the way you're shifting
                }
                else target = semis;
            }
            shift += (target - shift) * coef;
            float a, b; v.process (L[i], R[i], shift, a, b); L[i] = crossMix (L[i], a, amt); R[i] = crossMix (R[i], b, amt);
        }
    }
};

// move a note up/down by whole scale steps (used for in-key harmonies)
inline float scaleStep (float note, int steps, int key, int scale)
{
    int n = (int) std::round (note); const int dir = steps >= 0 ? 1 : -1;
    for (int k = 0; k < std::abs (steps); ++k) { do { n += dir; } while (! inScale (n, key, scale)); }
    return (float) n;
}

struct Harmonizer : FX  // CHARACTER: octave+5th, minor, major, sus, 9th stack. With a KEY/SCALE set, the voices are in-key harmonies.
{
    std::array<PitchVoice, 3> v; PitchDetector det; int key = 0, scale = 0;
    std::array<float, 3> cur {}, tgt {};
    float coef = 0.01f;
    void setTuning (int k, int sc) override { key = k; scale = sc; }
    void prepare (double sr) override { for (auto& x : v) x.prepare (sr); det.prepare (sr); cur.fill (0); tgt.fill (0); coef = 1.0f - std::exp (-1.0f / (float) (sr * 0.015)); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        static const float sets[5][3] = { { 12, 7, -12 }, { 3, 7, 12 }, { 4, 7, 12 }, { 5, 7, 12 }, { 4, 10, 14 } };
        static const int degs[5][3]   = { { 7, 4, -7 },   { 2, 4, 7 },  { 2, 4, 6 },  { 3, 4, 7 },  { 2, 4, 8 } };   // scale steps: oct+5th, triad, 7th, sus4, add9
        const int idx = juce::jlimit (0, 4, (int) (chr * 4.99f));
        if (scale == 0) for (int k = 0; k < 3; ++k) tgt[(size_t) k] = sets[idx][k];
        for (int i = 0; i < n; ++i)
        {
            if (scale != 0 && det.push (0.5f * (L[i] + R[i])))
            {
                if (det.freq > 0)
                {
                    const float m = hzToMidi (det.freq), root = snapToScale (m, key, scale);
                    for (int k = 0; k < 3; ++k) tgt[(size_t) k] = scaleStep (root, degs[idx][k], key, scale) - m;   // lands exactly on scale notes
                }
                else if (tgt[0] == 0 && tgt[1] == 0) for (int k = 0; k < 3; ++k) tgt[(size_t) k] = sets[idx][k];
            }
            float hl = 0, hr = 0;
            for (int k = 0; k < 3; ++k)
            {
                cur[(size_t) k] += (tgt[(size_t) k] - cur[(size_t) k]) * coef;
                float a, b; v[(size_t) k].process (L[i], R[i], cur[(size_t) k], a, b); hl += a * (k == 1 ? .8f : .6f); hr += b * (k == 1 ? .8f : .6f);
            }
            L[i] = L[i] + hl * .5f * amt; R[i] = R[i] + hr * .5f * amt;
        }
    }
};

struct FreqShift : FX   // CHARACTER: -400 .. +400 Hz. Single-sideband shift using a 90-degree allpass network.
{
    struct AP2 { float c = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
                 float run (float x) { float y = c * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
    struct Hilbert
    {
        std::array<AP2, 4> a, b; float bDelay = 0;
        Hilbert()
        {
            static const float ca[4] = { .6923878f, .9360654322959f, .9882295226860f, .9987488452737f };
            static const float cb[4] = { .4021921162426f, .8561710882420f, .9722909545651f, .9952884791278f };
            for (int k = 0; k < 4; ++k) { a[(size_t) k].c = ca[k] * ca[k]; b[(size_t) k].c = cb[k] * cb[k]; }
        }
        void run (float x, float& i, float& q)
        {
            float u = x, v = x;
            for (auto& s : a) u = s.run (u);
            for (auto& s : b) v = s.run (v);
            i = u; q = bDelay; bDelay = v;          // one-sample delay on the second path
        }
    };
    double fs = 44100, ph = 0; Hilbert hl, hr;
    void prepare (double sr) override { fs = sr; ph = 0; hl = Hilbert(); hr = Hilbert(); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const double hz = (chr - .5) * 800.0;
        for (int i = 0; i < n; ++i)
        {
            ph += hz / fs; ph -= std::floor (ph);
            const float cs = std::cos (2 * kPi * (float) ph), sn = std::sin (2 * kPi * (float) ph);
            float il, ql, ir, qr; hl.run (L[i], il, ql); hr.run (R[i], ir, qr);
            L[i] = crossMix (L[i], il * cs - ql * sn, amt); R[i] = crossMix (R[i], ir * cs - qr * sn, amt);
        }
    }
};

struct TranceGate : FX  // CHARACTER: pattern
{
    double fs = 44100, pos = 0; float env = 1;
    void prepare (double sr) override { fs = sr; pos = 0; env = 1; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        static const uint16_t pats[6] = { 0xAAAA, 0xEEEE, 0xB6B6, 0x9249, 0xF0F0, 0xDB6D };
        const uint16_t pat = pats[juce::jlimit (0, 5, (int) (chr * 5.99f))];
        const double step = beatSec (bpm) * .25 * fs;
        for (int i = 0; i < n; ++i)
        {
            const int s = (int) (pos / step) % 16; pos += 1; if (pos > step * 16) pos -= step * 16;
            const float target = ((pat >> (15 - s)) & 1) ? 1.f : 1.f - amt;
            env += (target - env) * .01f; L[i] *= env; R[i] *= env;
        }
    }
};

struct Stutter : FX     // CHARACTER: repeat 1/32 .. 1/4
{
    double fs = 44100; Delay d; int pos = 0, len = 1; float holdPh = 0;
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * 2)); pos = 0; len = 1; }
    void reset() override { pos = 0; len = 1; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const float divs[] = { .125f, .25f, .5f, 1.f };
        const int want = juce::jmax (128, (int) (beatSec (bpm) * divs[juce::jlimit (0, 3, (int) (chr * 3.99f))] * fs));
        for (int i = 0; i < n; ++i)
        {
            d.push (L[i], R[i]);
            if (++pos >= len) { pos = 0; len = want; }
            const float back = (float) (len - pos) + (float) len;   // replay the previous slice
            const float w = juce::jmin (1.f, juce::jmin ((float) pos, (float) (len - pos)) / 64.f);
            L[i] = crossMix (L[i], d.readL (back) * w, amt); R[i] = crossMix (R[i], d.readR (back) * w, amt);
        }
    }
};

struct TapeStop : FX    // CHARACTER: stop speed (cycles every 2 bars)
{
    double fs = 44100, cyc = 0, read = 0; Delay d;
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * 6)); cyc = 0; read = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const double cycle = beatSec (bpm) * 8 * fs, stopLen = beatSec (bpm) * (.5 + 1.5 * chr) * fs;
        for (int i = 0; i < n; ++i)
        {
            d.push (L[i], R[i]); cyc += 1; if (cyc >= cycle) { cyc = 0; read = 0; }
            const double into = cyc - (cycle - stopLen);
            float l = L[i], r = R[i];
            if (into > 0)
            {
                const double sp = 1.0 - into / stopLen;           // speed 1 -> 0
                read += 1.0 - sp;                                 // lag grows as tape slows
                l = d.readL ((float) read + 1) * (float) sp; r = d.readR ((float) read + 1) * (float) sp;
            }
            L[i] = crossMix (L[i], l, amt); R[i] = crossMix (R[i], r, amt);
        }
    }
};

struct Bitcrush : FX    // CHARACTER: bits 12 .. 3
{
    float holdL = 0, holdR = 0, cnt = 0;
    void prepare (double) override { holdL = holdR = cnt = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float bits = 12 - 9 * chr, q = std::pow (2.f, bits), down = 1 + amt * 30;
        for (int i = 0; i < n; ++i)
        {
            if ((cnt += 1) >= down) { cnt -= down; holdL = std::round (L[i] * q) / q; holdR = std::round (R[i] * q) / q; }
            L[i] = crossMix (L[i], holdL, amt); R[i] = crossMix (R[i], holdR, amt);
        }
    }
};

struct RingMod : FX     // CHARACTER: carrier 20 Hz .. 2 kHz
{
    double fs = 44100, ph = 0;
    void prepare (double sr) override { fs = sr; ph = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const double f = 20 * std::pow (100.0, chr);
        for (int i = 0; i < n; ++i) { ph += f / fs; if (ph > 1) ph -= 1; const float m = std::sin (2 * kPi * (float) ph); L[i] = crossMix (L[i], L[i] * m, amt); R[i] = crossMix (R[i], R[i] * m, amt); }
    }
};

struct Comb : FX        // CHARACTER: tuned pitch (C2 .. C6), resonant. With a KEY/SCALE set, it rings on scale notes only.
{
    Delay d; double fs = 44100; int key = 0, scale = 0;
    void setTuning (int k, int sc) override { key = k; scale = sc; }
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * .05)); }
    void reset() override { d.clear(); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        float note = 36 + std::round (chr * 48);
        if (scale != 0) note = snapToScale (note, key, scale);
        const float hz = 440 * std::pow (2.f, (note - 69) / 12.f), t = (float) fs / hz, fb = .6f + .35f * amt;
        for (int i = 0; i < n; ++i) { float wl = d.readL (t), wr = d.readR (t); d.push (L[i] + wl * fb, R[i] + wr * fb); L[i] = crossMix (L[i], wl * (1 - fb) * 2.5f, amt); R[i] = crossMix (R[i], wr * (1 - fb) * 2.5f, amt); }
    }
};

struct Shimmer : FX     // CHARACTER: decay
{
    juce::Reverb rv; PitchVoice up; float fbL = 0, fbR = 0; std::vector<float> tl, tr;
    void prepare (double sr) override { rv.setSampleRate (sr); rv.reset(); up.prepare (sr); fbL = fbR = 0; tl.assign (8192, 0); tr.assign (8192, 0); }
    void reset() override { rv.reset(); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        if ((int) tl.size() < n) { tl.resize ((size_t) n); tr.resize ((size_t) n); }
        juce::Reverb::Parameters p; p.roomSize = .75f + .24f * chr; p.damping = .2f; p.width = 1; p.wetLevel = 1; p.dryLevel = 0; rv.setParameters (p);
        for (int i = 0; i < n; ++i) { float a, b; up.process (L[i] + fbL, R[i] + fbR, 12, a, b); tl[(size_t) i] = L[i] * .5f + a * .35f; tr[(size_t) i] = R[i] * .5f + b * .35f; }
        rv.processStereo (tl.data(), tr.data(), n);
        for (int i = 0; i < n; ++i) { fbL = tl[(size_t) i] * .25f * chr; fbR = tr[(size_t) i] * .25f * chr; L[i] += tl[(size_t) i] * .35f * amt; R[i] += tr[(size_t) i] * .35f * amt; L[i] *= 1 - .25f * amt; R[i] *= 1 - .25f * amt; }
    }
};

struct Freeze : FX      // CHARACTER: smear length; holds a moment of sound and loops it smoothly
{
    double fs = 44100; Delay d; std::vector<float> fl, fr; int len = 1, ph = 0, refresh = 0;
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * 1.2)); fl.assign ((size_t) (sr * 1.2), 0); fr = fl; len = 1; ph = 0; refresh = 0; }
    void reset() override { refresh = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const int want = juce::jlimit (512, (int) fl.size() - 1, (int) (fs * (.08 + .8 * chr)));
        for (int i = 0; i < n; ++i)
        {
            d.push (L[i], R[i]);
            if (--refresh <= 0)   // grab a new frozen slice every 2 bars
            {
                len = want; for (int k = 0; k < len; ++k) { fl[(size_t) k] = d.readL ((float) (len - k)); fr[(size_t) k] = d.readR ((float) (len - k)); }
                refresh = (int) (beatSec (bpm) * 8 * fs); ph = 0;
            }
            const float w = std::sin (kPi * (float) ph / (float) len);
            const int p2 = (ph + len / 2) % len; const float w2 = std::sin (kPi * (float) p2 / (float) len);
            const float l = fl[(size_t) ph] * w + fl[(size_t) p2] * w2, r = fr[(size_t) ph] * w + fr[(size_t) p2] * w2;
            ph = (ph + 1) % len;
            L[i] = crossMix (L[i], l * .7f, amt); R[i] = crossMix (R[i], r * .7f, amt);
        }
    }
};

struct Widener : FX     // CHARACTER: Haas delay 0..25 ms
{
    Delay d; double fs = 44100;
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * .04)); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float t = (float) ((.001 + .024 * chr) * fs);
        for (int i = 0; i < n; ++i)
        {
            d.push (L[i], R[i]);
            const float m = .5f * (L[i] + R[i]), s = .5f * (L[i] - R[i]) * (1 + 1.5f * amt);
            const float dr = d.readR (t);
            L[i] = m + s; R[i] = crossMix (m - s, dr, .4f * amt);
        }
    }
};

struct Multiband : FX   // "OTT-style" upward+downward 3-band compression; CHARACTER: low/high balance
{
    double fs = 44100; float lo1L = 0, lo1R = 0, lo2L = 0, lo2R = 0; std::array<float, 3> envL {}, envR {};
    void prepare (double sr) override { fs = sr; lo1L = lo1R = lo2L = lo2R = 0; envL.fill (0); envR.fill (0); }
    static float squash (float x, float& env, float amt, float a, float r)
    {
        const float lv = std::abs (x); env += (lv > env ? a : r) * (lv - env);
        const float db = juce::Decibels::gainToDecibels (env + 1e-6f), target = -18.0f;
        const float gainDb = (target - db) * (db > target ? .7f : .5f) * amt;   // down above, up below
        return x * juce::Decibels::decibelsToGain (juce::jlimit (-24.f, 18.f, gainDb));
    }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float c1 = 1 - std::exp (-2 * kPi * 150 / (float) fs), c2 = 1 - std::exp (-2 * kPi * 2500 / (float) fs);
        const float a = .3f, r = .002f, lw = 1.4f - .8f * chr, hw = .6f + .8f * chr;
        for (int i = 0; i < n; ++i)
        {
            lo1L += c1 * (L[i] - lo1L); lo2L += c2 * (L[i] - lo2L); lo1R += c1 * (R[i] - lo1R); lo2R += c2 * (R[i] - lo2R);
            float bL[3] = { lo1L, lo2L - lo1L, L[i] - lo2L }, bR[3] = { lo1R, lo2R - lo1R, R[i] - lo2R };
            float ol = 0, orr = 0;
            for (int b = 0; b < 3; ++b) { const float w = b == 0 ? lw : b == 2 ? hw : 1.f; ol += squash (bL[b], envL[(size_t) b], amt, a, r) * w; orr += squash (bR[b], envR[(size_t) b], amt, a, r) * w; }
            L[i] = crossMix (L[i], ol * .8f, amt); R[i] = crossMix (R[i], orr * .8f, amt);
        }
    }
};

struct Formant : FX     // CHARACTER: vowel A-E-I-O-U
{
    double fs = 44100; std::array<juce::IIRFilter, 6> f;
    void prepare (double sr) override { fs = sr; for (auto& x : f) x.reset(); }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        static const float vowels[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 350, 2000, 2800 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        const float pos = chr * 3.999f; const int v = (int) pos; const float fr = pos - (float) v;
        for (int k = 0; k < 3; ++k)
        {
            const float hz = vowels[v][k] + fr * (vowels[v + 1][k] - vowels[v][k]);
            auto c = juce::IIRCoefficients::makeBandPass (fs, hz, 6.0);
            f[(size_t) k].setCoefficients (c); f[(size_t) k + 3].setCoefficients (c);
        }
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0; for (int k = 0; k < 3; ++k) { l += f[(size_t) k].processSingleSampleRaw (L[i]); r += f[(size_t) k + 3].processSingleSampleRaw (R[i]); }
            L[i] = crossMix (L[i], l * 2.2f, amt); R[i] = crossMix (R[i], r * 2.2f, amt);
        }
    }
};

// ===================== vocal effects =====================
struct VocalEQ : FX     // AMOUNT = how much of the vocal curve; CHARACTER (TONE) = dark .. bright
{
    double fs = 44100; std::array<juce::IIRFilter, 8> f; float lastA = -1, lastC = -1;
    void prepare (double sr) override { fs = sr; for (auto& x : f) x.reset(); lastA = lastC = -1; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        if (std::abs (amt - lastA) > 0.005f || std::abs (chr - lastC) > 0.005f)
        {
            lastA = amt; lastC = chr;
            const juce::IIRCoefficients c[4] {
                juce::IIRCoefficients::makeHighPass (fs, 50.0 + 110.0 * amt, 0.707),
                juce::IIRCoefficients::makePeakFilter (fs, 350.0, 1.0, juce::Decibels::decibelsToGain (-5.0f * amt)),
                juce::IIRCoefficients::makePeakFilter (fs, 3500.0, 0.9, juce::Decibels::decibelsToGain (amt * (chr * 9.0f - 2.0f))),
                juce::IIRCoefficients::makeHighShelf (fs, 10000.0, 0.7, juce::Decibels::decibelsToGain (amt * (chr * 10.0f - 3.0f))) };
            for (int k = 0; k < 4; ++k) { f[(size_t) k].setCoefficients (c[k]); f[(size_t) k + 4].setCoefficients (c[k]); }
        }
        for (int k = 0; k < 4; ++k) { f[(size_t) k].processSamples (L, n); f[(size_t) k + 4].processSamples (R, n); }
    }
};

struct Compressor : FX  // AMOUNT = how much; CHARACTER (SPEED) = slow and smooth .. fast and punchy
{
    double fs = 44100; float env = 0, gainDb = 0;
    void prepare (double sr) override { fs = sr; env = 0; gainDb = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float thr = -8.0f - 26.0f * amt, ratio = 2.0f + 4.0f * amt, knee = 6.0f;
        const float att = std::exp (-1.0f / (float) (fs * (0.030 - 0.026 * chr))), rel = std::exp (-1.0f / (float) (fs * (0.30 - 0.22 * chr)));
        const float makeup = -thr * (1.0f - 1.0f / ratio) * 0.55f;
        for (int i = 0; i < n; ++i)
        {
            const float lv = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            env = lv > env ? att * env + (1 - att) * lv : rel * env + (1 - rel) * lv;
            const float x = juce::Decibels::gainToDecibels (env + 1e-6f);
            float over = x - thr, red = 0;
            if (over > knee * 0.5f) red = over * (1.0f - 1.0f / ratio);
            else if (over > -knee * 0.5f) red = (1.0f - 1.0f / ratio) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
            const float g = juce::Decibels::decibelsToGain (makeup * amt - red);
            L[i] *= g; R[i] *= g;
        }
    }
};

struct DeEsser : FX     // AMOUNT = how much the "s" sounds are reduced; CHARACTER (FREQ) = 4 .. 9 kHz
{
    double fs = 44100; float hpL = 0, hpR = 0, xl = 0, xr = 0, envHi = 0, envAll = 0, g = 1;
    void prepare (double sr) override { fs = sr; hpL = hpR = xl = xr = envHi = envAll = 0; g = 1; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float fc = 4000.0f + 5000.0f * chr, a = 1.0f / (1.0f + 2.0f * kPi * fc / (float) fs);
        const float ea = std::exp (-1.0f / (float) (fs * 0.002)), er = std::exp (-1.0f / (float) (fs * 0.06));
        for (int i = 0; i < n; ++i)
        {
            hpL = a * (hpL + L[i] - xl); xl = L[i];          // one-pole high-pass: low = x - hp reconstructs exactly
            hpR = a * (hpR + R[i] - xr); xr = R[i];
            const float hi = juce::jmax (std::abs (hpL), std::abs (hpR)), all = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            envHi = hi > envHi ? ea * envHi + (1 - ea) * hi : er * envHi + (1 - er) * hi;
            envAll = all > envAll ? ea * envAll + (1 - ea) * all : er * envAll + (1 - er) * all;
            const float ratio = envHi / (envAll + 1e-5f), T = 0.45f;
            const float target = ratio > T ? 1.0f - amt * juce::jmin (0.85f, (ratio - T) / (1.0f - T) * 2.0f) : 1.0f;
            g += (target - g) * 0.02f;
            L[i] = (L[i] - hpL) + hpL * g; R[i] = (R[i] - hpR) + hpR * g;
        }
    }
};

struct HardTune : FX    // pitch correction. AMOUNT = strength; CHARACTER (RETUNE) = 0 instant robot .. 1 slow, natural
{
    PitchDetector det; VoiceShifter sh; double fs = 44100; int key = 0, scale = 0;
    float shiftNow = 0, shiftTarget = 0;
    void setTuning (int k, int s) override { key = k; scale = s; }
    void prepare (double sr) override { fs = sr; det.prepare (sr); sh.prepare (sr); shiftNow = shiftTarget = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float tau = 0.0005f + 0.25f * chr * chr, coef = 1.0f - std::exp (-1.0f / (float) (fs * tau));
        for (int i = 0; i < n; ++i)
        {
            if (det.push (0.5f * (L[i] + R[i])))
            {
                if (det.freq > 0)
                {
                    const float m = hzToMidi (det.freq);
                    shiftTarget = (snapToScale (m, key, scale) - m) * amt;
                    sh.setPeriod ((float) (fs / det.freq));
                }
                else { shiftTarget = 0; sh.setPeriod (0); }
            }
            shiftNow += (shiftTarget - shiftNow) * coef;
            float a, b; sh.process (L[i], R[i], std::pow (2.0f, shiftNow / 12.0f), a, b);
            const float wet = juce::jmin (1.0f, amt * 4.0f);
            L[i] = crossMix (L[i], a, wet); R[i] = crossMix (R[i], b, wet);
        }
    }
};

struct Talkbox : FX     // a synth follows your pitch (in KEY/SCALE) and your voice shapes it. AMOUNT = mix; CHARACTER (TONE) = dark .. bright
{
    static constexpr int bands = 16;
    PitchDetector det; double fs = 44100, ph1 = 0, ph2 = 0, ph3 = 0; int key = 0, scale = 0;
    float freq = 110, freqTarget = 110, voiced = 0, lp = 0; juce::Random rnd;
    std::array<juce::IIRFilter, bands> ana, syn; std::array<float, bands> env {}; std::array<float, bands> bandGain {};
    void setTuning (int k, int s) override { key = k; scale = s; }
    void prepare (double sr) override
    {
        fs = sr; det.prepare (sr); ph1 = ph2 = ph3 = 0; freq = freqTarget = 110; voiced = 0; lp = 0; env.fill (0);
        for (int b = 0; b < bands; ++b)
        {
            const double hz = 120.0 * std::pow (7000.0 / 120.0, (double) b / (bands - 1));
            const auto c = juce::IIRCoefficients::makeBandPass (sr, juce::jmin (hz, sr * 0.45), 5.0);
            ana[(size_t) b].setCoefficients (c); syn[(size_t) b].setCoefficients (c);
            ana[(size_t) b].reset(); syn[(size_t) b].reset();
            bandGain[(size_t) b] = 1.0f + 0.6f * (float) b / bands;   // a little extra top end for clarity
        }
    }
    void process (float* L, float* R, int n, float amt, float chr, double) override
    {
        const float ea = std::exp (-1.0f / (float) (fs * 0.002)), er = std::exp (-1.0f / (float) (fs * 0.02));
        const float glide = 1.0f - std::exp (-1.0f / (float) (fs * 0.015));
        const float lpc = 1.0f - std::exp (-2.0f * kPi * (600.0f + 9000.0f * chr) / (float) fs);
        for (int i = 0; i < n; ++i)
        {
            const float voice = 0.5f * (L[i] + R[i]);
            if (det.push (voice))
            {
                if (det.freq > 0) { freqTarget = midiToHz (snapToScale (hzToMidi (det.freq), key, scale)); voiced = 1; }
                else voiced = 0;
            }
            freq += (freqTarget - freq) * glide;
            // carrier: two detuned saws + a sub, with noise for consonants
            ph1 += freq / fs; ph1 -= std::floor (ph1);
            ph2 += freq * 1.004 / fs; ph2 -= std::floor (ph2);
            ph3 += freq * 0.5 / fs; ph3 -= std::floor (ph3);
            float car = (float) (2 * ph1 - 1) * 0.5f + (float) (2 * ph2 - 1) * 0.4f + (ph3 < 0.5 ? 0.25f : -0.25f);
            car = car * (0.15f + 0.85f * voiced) + (rnd.nextFloat() * 2 - 1) * (0.35f - 0.3f * voiced);
            lp += lpc * (car - lp); car = lp + (car - lp) * 0.25f;
            float out = 0;
            for (int b = 0; b < bands; ++b)
            {
                const float m = std::abs (ana[(size_t) b].processSingleSampleRaw (voice));
                float& e = env[(size_t) b]; e = m > e ? ea * e + (1 - ea) * m : er * e + (1 - er) * m;
                out += syn[(size_t) b].processSingleSampleRaw (car) * e * bandGain[(size_t) b];
            }
            out *= 16.0f;
            L[i] = crossMix (L[i], out, amt); R[i] = crossMix (R[i], out, amt);
        }
    }
};

// ===================== performance-pad effects =====================
struct TapeStopOnce : FX   // slows to a stop over CHARACTER (1/4 .. 2 beats) from the moment the pad is pressed
{
    double fs = 44100, t = 0, read = 0; Delay d;
    void prepare (double sr) override { fs = sr; d.prepare ((int) (sr * 6)); t = 0; read = 0; }
    void reset() override { t = 0; read = 0; }
    void process (float* L, float* R, int n, float amt, float chr, double bpm) override
    {
        const double len = beatSec (bpm) * (.25 + 1.75 * chr) * fs;
        for (int i = 0; i < n; ++i)
        {
            d.push (L[i], R[i]);
            const double sp = juce::jmax (0.0, 1.0 - t / len); t += 1; read += 1.0 - sp;
            L[i] = crossMix (L[i], d.readL ((float) read + 1) * (float) sp, amt); R[i] = crossMix (R[i], d.readR ((float) read + 1) * (float) sp, amt);
        }
    }
};

struct Sweep : FX          // high-pass rises over 2 bars from the moment the pad is pressed
{
    double fs = 44100, t = 0; juce::dsp::StateVariableTPTFilter<float> f;
    void prepare (double sr) override { fs = sr; f.prepare ({ sr, 8192, 2 }); f.setType (juce::dsp::StateVariableTPTFilterType::highpass); f.setResonance (1.4f); t = 0; }
    void reset() override { t = 0; f.reset(); }
    void process (float* L, float* R, int n, float amt, float, double bpm) override
    {
        const double len = beatSec (bpm) * 8 * fs; t += n;
        f.setCutoffFrequency (juce::jlimit (20.f, 12000.f, (float) (40.0 * std::pow (200.0, juce::jmin (1.0, t / len)))));
        for (int i = 0; i < n; ++i)
        {
            const float l = f.processSample (0, L[i]), r = f.processSample (1, R[i]);
            L[i] = crossMix (L[i], l, amt); R[i] = crossMix (R[i], r, amt);
        }
    }
};

// ===================== registry =====================
inline const juce::StringArray& descriptions()
{
    static const juce::StringArray d {
        "Empty slot: pick an effect from the menu",
        "Grain: clouds of tiny grains; SIZE adds longer grains and octave sparkle",
        "Echo: tempo-synced ping-pong delay; TIME goes from 1/16 to 1/2",
        "Space: reverb; SIZE sets the room",
        "Vinyl: wobble, dust and crackle; AGE makes it older",
        "Reverse: plays each slice backwards; LENGTH sets the slice",
        "Drive: warm saturation (2x oversampled); TONE goes dark to bright",
        "Chorus: thick, doubled movement; RATE sets the speed",
        "Flanger: jet-plane sweep; RATE sets the speed",
        "Phaser: swirling notches; RATE sets the speed",
        "Auto-Pan: tempo-synced left/right movement; RATE from 1 bar to 1/16",
        "Tremolo: tempo-synced volume pulse; RATE from 1/2 to 1/32",
        "Pitch: shifts the pitch -12 to +12 semitones",
        "Harmonizer: adds 3 pitched voices; CHORD picks octaves, minor, major, sus or 9th",
        "Freq Shift: moves every frequency by up to 400 Hz for metallic, alien tones",
        "Trance Gate: 16th-note chopping; PATTERN picks one of 6 rhythms",
        "Stutter: repeats slices; REPEAT goes from 1/32 to 1/4",
        "Tape Stop: tape slows to a stop at the end of every 2 bars; SPEED sets how fast",
        "Bitcrush: lo-fi digital grit; BITS goes from 12 down to 3",
        "Ring Mod: bell-like, robotic tones; FREQ sets the carrier",
        "Comb: tuned resonance that makes anything ring at a NOTE",
        "Shimmer: octave-up reverb that builds into a glowing pad; DECAY sets the length",
        "Freeze: holds a moment as a drone, refreshed every 2 bars; SMEAR sets the length",
        "Widener: pushes the stereo image wider; WIDTH sets the Haas delay",
        "Multiband: aggressive 3-band compression; BALANCE tilts toward lows or highs",
        "Formant: talking vowel filter; VOWEL sweeps A-E-I-O-U",
        "Vocal EQ: cleans mud and adds presence + air; TONE goes dark to bright",
        "Compressor: smooth vocal levelling with auto make-up; SPEED goes slow/smooth to fast/punchy",
        "De-Esser: tames harsh S and T sounds; FREQ sets where (4 to 9 kHz)",
        "Hard Tune: pitch correction to KEY + SCALE (top of the rack). RETUNE 0% = instant robot effect, higher = more natural",
        "Talkbox: a synth follows your voice in KEY + SCALE while your voice shapes it (talkbox / vocoder); TONE = dark to bright" };
    return d;
}

static constexpr int numTypes = 31;   // including Empty
inline const juce::StringArray& names()
{
    static const juce::StringArray n { "Empty", "Grain", "Echo", "Space", "Vinyl", "Reverse", "Drive", "Chorus", "Flanger", "Phaser",
                                       "Auto-Pan", "Tremolo", "Pitch", "Harmonizer", "Freq Shift", "Trance Gate", "Stutter", "Tape Stop",
                                       "Bitcrush", "Ring Mod", "Comb", "Shimmer", "Freeze", "Widener", "Multiband", "Formant",
                                       "Vocal EQ", "Compressor", "De-Esser", "Hard Tune", "Talkbox" };
    return n;
}
inline const juce::StringArray& characterLabels()
{
    static const juce::StringArray c { "-", "SIZE", "TIME", "SIZE", "AGE", "LENGTH", "TONE", "RATE", "RATE", "RATE",
                                       "RATE", "RATE", "SEMITONES", "CHORD", "SHIFT", "PATTERN", "REPEAT", "SPEED",
                                       "BITS", "FREQ", "NOTE", "DECAY", "SMEAR", "WIDTH", "BALANCE", "VOWEL",
                                       "TONE", "SPEED", "FREQ", "RETUNE", "TONE" };
    return c;
}
inline std::unique_ptr<FX> create (int type)
{
    switch (type)
    {
        case 1: return std::make_unique<Grain>();       case 2: return std::make_unique<Echo>();
        case 3: return std::make_unique<Space>();       case 4: return std::make_unique<Vinyl>();
        case 5: return std::make_unique<Reverse>();     case 6: return std::make_unique<Drive>();
        case 7: return std::make_unique<ModDelay> (false); case 8: return std::make_unique<ModDelay> (true);
        case 9: return std::make_unique<Phaser>();      case 10: return std::make_unique<AutoPan>();
        case 11: return std::make_unique<Tremolo>();    case 12: return std::make_unique<PitchShift>();
        case 13: return std::make_unique<Harmonizer>(); case 14: return std::make_unique<FreqShift>();
        case 15: return std::make_unique<TranceGate>(); case 16: return std::make_unique<Stutter>();
        case 17: return std::make_unique<TapeStop>();   case 18: return std::make_unique<Bitcrush>();
        case 19: return std::make_unique<RingMod>();    case 20: return std::make_unique<Comb>();
        case 21: return std::make_unique<Shimmer>();    case 22: return std::make_unique<Freeze>();
        case 23: return std::make_unique<Widener>();    case 24: return std::make_unique<Multiband>();
        case 25: return std::make_unique<Formant>();
        case 26: return std::make_unique<VocalEQ>();    case 27: return std::make_unique<Compressor>();
        case 28: return std::make_unique<DeEsser>();    case 29: return std::make_unique<HardTune>();
        case 30: return std::make_unique<Talkbox>();
        default: return {};
    }
}
} // namespace cyfx
