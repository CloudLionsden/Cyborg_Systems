// CYBORG visuals: spectrum analyzer, stereo VU meters, loop waveform button.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

// ---------------- Spectrum analyzer ----------------
class SpectrumView : public juce::Component
{
public:
    SpectrumView (CyborgProcessor& p, const Theme& t) : proc (p), th (t) { setInterceptsMouseClicks (false, false); }

    void update()
    {
        constexpr int N = 1 << order;
        // copy the latest N output samples from the audio thread's ring buffer
        const int w = proc.scopeWrite.load();
        for (int i = 0; i < N; ++i)
            fftData[(size_t) i] = proc.scope[(size_t) ((w - N + i + CyborgProcessor::scopeSize) % CyborgProcessor::scopeSize)];
        std::fill (fftData.begin() + N, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) N);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        const double sr = juce::jmax (8000.0, proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0);
        for (int b = 0; b < numBars; ++b)
        {
            // log-spaced bands, 30 Hz .. 16 kHz
            const double f0 = 30.0 * std::pow (16000.0 / 30.0, (double) b / numBars);
            const double f1 = 30.0 * std::pow (16000.0 / 30.0, (double) (b + 1) / numBars);
            int k0 = juce::jlimit (1, N / 2 - 1, (int) (f0 / sr * N)), k1 = juce::jlimit (k0 + 1, N / 2, (int) (f1 / sr * N));
            float m = 0; for (int k = k0; k < k1; ++k) m = juce::jmax (m, fftData[(size_t) k]);
            const float db = juce::Decibels::gainToDecibels (m / (float) (N / 4), -90.0f) + 4.5f * std::log2 ((float) (f0 / 1000.0) + 1.0f); // tilt so highs show
            const float target = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -72.0f, 0.0f, 0.0f, 1.0f));
            level[(size_t) b] = target > level[(size_t) b] ? target : level[(size_t) b] * 0.86f;      // fast attack, smooth fall
            if (level[(size_t) b] > cap[(size_t) b]) { cap[(size_t) b] = level[(size_t) b]; capHold[(size_t) b] = 12; }
            else if (capHold[(size_t) b] > 0) --capHold[(size_t) b];
            else cap[(size_t) b] = juce::jmax (0.0f, cap[(size_t) b] - 0.012f);
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float gap = 2.0f, bw = (r.getWidth() - gap * (numBars - 1)) / numBars;
        for (int b = 0; b < numBars; ++b)
        {
            const float x = r.getX() + b * (bw + gap);
            const auto c = th.secondary.interpolatedWith (th.primary, (float) b / (numBars - 1));
            g.setColour (th.line.withAlpha (0.35f)); g.fillRoundedRectangle (x, r.getY(), bw, r.getHeight(), 2.0f);
            const float h = level[(size_t) b] * r.getHeight();
            // segmented LED look
            const float seg = 5.0f;
            for (float y = r.getBottom() - seg; y > r.getBottom() - h - 0.5f; y -= seg)
            {
                const float frac = (r.getBottom() - y) / r.getHeight();
                g.setColour (frac > 0.88f ? juce::Colour (0xffff4d4d) : c.withAlpha (0.55f + 0.45f * frac));
                g.fillRect (x, y + 1.0f, bw, seg - 1.5f);
            }
            g.setColour (c.brighter (0.4f));
            g.fillRect (x, r.getBottom() - cap[(size_t) b] * r.getHeight() - 2.0f, bw, 2.0f);
        }
    }

private:
    static constexpr int order = 11, numBars = 48;
    CyborgProcessor& proc; const Theme& th;
    juce::dsp::FFT fft { order };
    juce::dsp::WindowingFunction<float> window { (size_t) (1 << order), juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 2 << order> fftData {};
    std::array<float, numBars> level {}, cap {};
    std::array<int, numBars> capHold {};
};

// ---------------- Stereo VU meter ----------------
class VuMeter : public juce::Component
{
public:
    VuMeter (CyborgProcessor& p, const Theme& t) : proc (p), th (t) { setInterceptsMouseClicks (false, false); }

    void update()
    {
        const float pk[2] { proc.peakL.exchange (0.0f), proc.peakR.exchange (0.0f) };
        const float rm[2] { proc.rmsL.exchange (0.0f), proc.rmsR.exchange (0.0f) };
        for (int c = 0; c < 2; ++c)
        {
            const float v = toPos (rm[c] * 1.41f);           // VU-style average
            level[c] = v > level[c] ? level[c] + 0.6f * (v - level[c]) : level[c] * 0.9f;
            const float pv = toPos (pk[c]);
            if (pv > peak[c]) { peak[c] = pv; hold[c] = 30; } else if (hold[c] > 0) --hold[c]; else peak[c] = juce::jmax (0.0f, peak[c] - 0.01f);
            if (pk[c] >= 0.98f) clip[c] = 45; else if (clip[c] > 0) --clip[c];
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float labelW = 14.0f, rowH = (r.getHeight() - 16.0f) / 2.0f;
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (int c = 0; c < 2; ++c)
        {
            auto row = juce::Rectangle<float> (r.getX() + labelW, r.getY() + c * (rowH + 4.0f), r.getWidth() - labelW - 22.0f, rowH);
            g.setColour (th.dim.brighter (0.2f));
            g.drawText (c == 0 ? "L" : "R", (int) r.getX(), (int) row.getY(), (int) labelW, (int) rowH, juce::Justification::centredLeft);
            g.setColour (th.line.withAlpha (0.5f)); g.fillRoundedRectangle (row, 3.0f);
            const int segs = 30; const float sw = row.getWidth() / segs;
            for (int i = 0; i < segs; ++i)
            {
                const float frac = (i + 1.0f) / segs;
                if (frac > level[c]) break;
                const auto col = frac > 0.9f ? juce::Colour (0xffff4d4d) : frac > 0.72f ? juce::Colour (0xffffc23d) : th.secondary;
                g.setColour (col); g.fillRect (row.getX() + i * sw + 1.0f, row.getY() + 2.0f, sw - 2.0f, row.getHeight() - 4.0f);
            }
            g.setColour (th.text); g.fillRect (row.getX() + peak[c] * row.getWidth() - 1.5f, row.getY(), 2.0f, row.getHeight());
            // clip light
            g.setColour (clip[c] > 0 ? juce::Colour (0xffff3b3b) : th.line);
            g.fillEllipse (row.getRight() + 8.0f, row.getCentreY() - 4.5f, 9.0f, 9.0f);
        }
        // dB scale
        g.setColour (th.dim);
        g.setFont (juce::FontOptions (9.0f));
        const float sx = r.getX() + labelW, sw = r.getWidth() - labelW - 22.0f;
        for (int db : { -48, -24, -12, 0 })
        {
            const int x = (int) (sx + toPos (juce::Decibels::decibelsToGain ((float) db)) * sw);
            g.drawText (juce::String (db) + (db == 0 ? " dB" : ""), x - (db == 0 ? 22 : 12), (int) r.getBottom() - 12, db == 0 ? 30 : 24, 12,
                        db == 0 ? juce::Justification::centredRight : juce::Justification::centred);
        }
    }

private:
    static float toPos (float gain) { return juce::jlimit (0.0f, 1.0f, juce::jmap (juce::Decibels::gainToDecibels (gain, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f)); }
    CyborgProcessor& proc; const Theme& th;
    float level[2] {}, peak[2] {}; int hold[2] {}, clip[2] {};
};

// ---------------- LOOP button with live waveform ----------------
class LoopButton : public juce::TextButton
{
public:
    LoopButton (CyborgProcessor& p, const Theme& t) : juce::TextButton ("LOOP"), proc (p), th (t) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = getToggleState();
        const auto accent = th.primary;

        g.setColour (on ? accent.withAlpha (0.18f) : th.panel.brighter (over ? 0.12f : 0.0f).withAlpha (0.92f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (accent.withAlpha (on ? 1.0f : (over ? 0.95f : 0.6f)));
        g.drawRoundedRectangle (r, 6.0f, on ? 2.2f : 1.5f);

        const auto& lp = proc.getLooper();
        if (on && lp.overviewVersion.load() > 0)
        {
            auto wave = r.reduced (8.0f, 10.0f);
            const float mid = wave.getCentreY(), half = wave.getHeight() * 0.5f;
            const int cols = (int) lp.overview.size();
            float maxv = 0.0001f; for (auto& v : lp.overview) maxv = juce::jmax (maxv, v.load());
            const float ph = lp.playhead.load();
            for (int i = 0; i < cols; ++i)
            {
                const float x = wave.getX() + wave.getWidth() * i / cols;
                const float h = juce::jmax (1.0f, lp.overview[(size_t) i].load() / maxv * half);
                const bool played = (float) i / cols <= ph;
                g.setColour (played ? accent : accent.withAlpha (0.35f));
                g.fillRect (x, mid - h, juce::jmax (1.0f, wave.getWidth() / cols - 0.5f), h * 2.0f);
            }
            if (proc.apvts.getRawParameterValue ("slice_on")->load() > 0.5f)   // slice markers
            {
                const int ns = 4 << (int) proc.apvts.getRawParameterValue ("slices")->load();
                g.setColour (th.text.withAlpha (0.45f));
                for (int k = 1; k < ns; ++k) g.fillRect (wave.getX() + wave.getWidth() * (float) k / (float) ns - 0.5f, wave.getY() - 2.0f, 1.0f, wave.getHeight() + 4.0f);
            }
            const float px = wave.getX() + ph * wave.getWidth();
            g.setColour (th.text.withAlpha (0.25f)); g.fillRect (px - 3.0f, wave.getY() - 4.0f, 6.0f, wave.getHeight() + 8.0f);
            g.setColour (th.text); g.fillRect (px - 1.0f, wave.getY() - 4.0f, 2.0f, wave.getHeight() + 8.0f);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.setColour (th.text);
            g.drawText ("LOOP", r.reduced (8, 4), juce::Justification::topLeft);
        }
        else
        {
            g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
            g.setColour (accent.withAlpha (down ? 1.0f : 0.85f));
            g.drawText ("LOOP", r, juce::Justification::centred);
            g.setFont (juce::FontOptions (10.0f));
            g.setColour (th.dim.brighter (0.2f));
            g.drawText ("press to capture the last bars", r.removeFromBottom (22), juce::Justification::centred);
        }
    }

private:
    CyborgProcessor& proc; const Theme& th;
};
