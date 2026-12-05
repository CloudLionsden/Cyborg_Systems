// CYBORG - multi-FX looper. Original DSP, written for Brian Reed.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>

namespace cyborg
{
// Collects parameters, then adds them in a chosen order: hosts like Maschine, Ableton (Push) and
// controller auto-mapping show parameters in pages of 8, so the most useful ones go first.
// IDs don't change, so saved projects and automation keep working.
struct LayoutBuilder
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    template <typename T> void add (std::unique_ptr<T> p) { v.push_back (std::move (p)); }
    juce::AudioProcessorValueTreeState::ParameterLayout build (const juce::StringArray& first)
    {
        std::stable_sort (v.begin(), v.end(), [&] (const auto& a, const auto& b)
        {
            auto rank = [&] (const juce::String& id) { const int i = first.indexOf (id); return i < 0 ? 100000 : i; };
            return rank (a->getParameterID()) < rank (b->getParameterID());
        });
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        for (auto& p : v) l.add (std::move (p));
        return l;
    }
};

static constexpr float kPi = 3.14159265358979f;

// ---------- Always-listening looper ----------
class Looper
{
public:
    void prepare (double sr, int maxSeconds = 60)
    {
        sampleRate = sr; sampleLen = 0;
        history.setSize (2, (int) (sr * maxSeconds));
        loop.setSize (2, (int) (sr * maxSeconds));
        history.clear(); loop.clear();
        writePos = 0; loopLen = 0; readPos = 0.0; active = false;
    }

    // Capture the last `bars` bars that just played.
    void capture (double bpm, int bars)
    {
        const int len = juce::jlimit (1024, history.getNumSamples() - 1,
                                      (int) std::round (bars * 4.0 * 60.0 / juce::jmax (40.0, bpm) * sampleRate));
        const int n = history.getNumSamples();
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* src = history.getReadPointer (ch);
            auto* dst = loop.getWritePointer (ch);
            for (int i = 0; i < len; ++i)
                dst[i] = src[(writePos - len + i + n) % n];
        }
        loopLen = len; readPos = 0.0; active = true;
        makeOverview (len);
    }

    void makeOverview (int len)
    {
        // waveform overview for the UI (256 columns of peak level)
        const int per = juce::jmax (1, len / (int) overview.size());
        for (size_t b = 0; b < overview.size(); ++b)
        {
            float m = 0.0f;
            for (int i = (int) b * per; i < juce::jmin (len, ((int) b + 1) * per); ++i)
                m = juce::jmax (m, std::abs (0.5f * (loop.getSample (0, i) + loop.getSample (1, i))));
            overview[b].store (m);
        }
        overviewVersion.fetch_add (1);
    }

    std::array<std::atomic<float>, 256> overview {};
    std::atomic<int> overviewVersion { 0 };
    std::atomic<float> playhead { 0.0f };   // 0..1 position in the loop, as heard

    // Load a sample (already at the host sample rate) to play instead of the captured audio
    void setSample (const juce::AudioBuffer<float>& src)
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        const int len = juce::jmin (src.getNumSamples(), loop.getNumSamples());
        for (int ch = 0; ch < 2; ++ch) loop.copyFrom (ch, 0, src, juce::jmin (ch, src.getNumChannels() - 1), 0, len);
        sampleLen = len; loopLen = len; readPos = 0.0;
        makeOverview (len);
    }
    void clearSample() { const juce::SpinLock::ScopedLockType sl (lock); sampleLen = 0; active = false; loopLen = 0; }
    bool hasSample() const { return sampleLen > 0; }
    int sampleLength() const { return sampleLen; }
    void startSample() { loopLen = sampleLen; readPos = 0.0; active = true; }
    double rateMultiplier = 1.0;   // set by the processor for "fit to tempo"

    // start looping: the loaded sample if there is one, else the last bars heard (audio thread)
    void trigger (double bpm, int bars)
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked()) return;
        if (sampleLen > 0) startSample(); else capture (bpm, bars);
    }
    void release() { active = false; }

    // ---- slice mode: the loop is cut into equal slices that play in the order below ----
    static constexpr int maxSlices = 16, reverseFlag = 0x100;
    std::atomic<bool> sliceOn { false };
    std::atomic<int> numSlices { 8 }, curSlice { 0 }, trigSlice { -1 };
    std::array<std::atomic<int>, maxSlices> order;
    void resetOrder() { for (int i = 0; i < maxSlices; ++i) order[(size_t) i] = i; }
    Looper() { resetOrder(); }

    // copy the current loop (message thread) e.g. for key detection
    int copyLoop (std::vector<float>& mono)
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (loopLen <= 0) return 0;
        mono.resize ((size_t) loopLen);
        for (int i = 0; i < loopLen; ++i) mono[(size_t) i] = 0.5f * (loop.getSample (0, i) + loop.getSample (1, i));
        return loopLen;
    }
    double getSampleRate() const { return sampleRate; }
    bool isActive() const { return active; }

    // Records input into history; replaces block with mix of live and loop.
    void process (juce::AudioBuffer<float>& buf, float pitchSemis, bool reverse, float loopMix, float loopVol)
    {
        const int n = buf.getNumSamples();
        const int hN = history.getNumSamples();
        auto* L = buf.getWritePointer (0);
        auto* R = buf.getNumChannels() > 1 ? buf.getWritePointer (1) : L;
        auto* hL = history.getWritePointer (0);
        auto* hR = history.getWritePointer (1);
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked()) return;
        const double rate = std::pow (2.0, pitchSemis / 12.0) * rateMultiplier;
        const int fade = juce::jmin (256, loopLen / 4);

        for (int i = 0; i < n; ++i)
        {
            hL[writePos] = L[i]; hR[writePos] = R[i];
            writePos = (writePos + 1) % hN;

            if (active && loopLen > 0)
            {
                double pos = reverse ? (loopLen - 1 - readPos) : readPos;
                float sliceEnv = 1.0f;
                if (sliceOn.load())
                {
                    const int ns = juce::jlimit (2, maxSlices, numSlices.load());
                    const double sl = (double) loopLen / ns;
                    const int s = juce::jlimit (0, ns - 1, (int) (pos / sl));
                    double within = pos - s * sl;
                    int src = trigSlice.load();
                    bool rev = false;
                    if (src < 0) { const int o = order[(size_t) s].load(); src = o & 0xFF; rev = (o & reverseFlag) != 0; }
                    else within = std::fmod (trigPos, sl);
                    src = juce::jlimit (0, ns - 1, src);
                    curSlice = src;
                    pos = src * sl + (rev ? sl - 1.0 - within : within);
                    const double edge = juce::jmin (within, sl - within), fl = sampleRate * 0.003;
                    if (edge < fl) sliceEnv = (float) (edge / fl);
                    pos = juce::jlimit (0.0, (double) loopLen - 1.001, pos);
                }
                int i0 = (int) pos; float frac = (float) (pos - i0);
                int i1 = (i0 + 1) % loopLen;
                float lv = loop.getSample (0, i0) + frac * (loop.getSample (0, i1) - loop.getSample (0, i0));
                float rv = loop.getSample (1, i0) + frac * (loop.getSample (1, i1) - loop.getSample (1, i0));
                // short fades at the loop seam to avoid clicks
                float env = 1.0f;
                if (fade > 0)
                {
                    if (readPos < fade) env = (float) (readPos / fade);
                    else if (readPos > loopLen - fade) env = (float) ((loopLen - readPos) / fade);
                }
                lv *= env * sliceEnv * loopVol; rv *= env * sliceEnv * loopVol;
                L[i] = L[i] * (1.0f - loopMix) + lv * loopMix;
                R[i] = R[i] * (1.0f - loopMix) + rv * loopMix;
                readPos += rate; trigPos += rate;
                while (readPos >= loopLen) readPos -= loopLen;
            }
        }
        if (active && loopLen > 0)
            playhead.store ((float) (reverse ? 1.0 - readPos / loopLen : readPos / loopLen));
    }

private:
    double sampleRate = 44100.0;
    juce::AudioBuffer<float> history, loop;
    int writePos = 0, loopLen = 0, sampleLen = 0;
    juce::SpinLock lock;
    double readPos = 0.0;
public:
    double trigPos = 0.0;   // position inside a MIDI-triggered slice
private:
    bool active = false;
};

} // namespace cyborg
