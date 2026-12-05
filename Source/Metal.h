#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// "Gunmetal" drawing kit: brushed dark metal, machined knobs and glowing amber screens.
// Everything is drawn in code (no bitmaps shipped), so it scales cleanly at any window size.
namespace metal
{
    // a tile of horizontal brushing streaks, made once
    inline const juce::Image& brushTile()
    {
        static const juce::Image img = []
        {
            juce::Image im (juce::Image::ARGB, 512, 256, true);
            juce::Random rnd (1234);
            for (int y = 0; y < im.getHeight(); ++y)
            {
                float row = rnd.nextFloat() * 0.06f;
                for (int x = 0; x < im.getWidth(); ++x)
                {
                    if (x % 37 == 0) row = 0.7f * row + 0.3f * rnd.nextFloat() * 0.07f;
                    const float n = row + rnd.nextFloat() * 0.025f;
                    im.setPixelAt (x, y, juce::Colours::white.withAlpha (juce::jlimit (0.0f, 1.0f, n)));
                }
            }
            return im;
        }();
        return img;
    }

    // brushed plate: base gradient + streak texture (+ a soft sheen from the top-left)
    inline void plate (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour base)
    {
        juce::Path p; p.addRoundedRectangle (r, corner);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (p);
        g.setGradientFill (juce::ColourGradient (base.brighter (0.18f), r.getX(), r.getY(), base.darker (0.35f), r.getX(), r.getBottom(), false));
        g.fillRect (r);
        g.setTiledImageFill (brushTile(), (int) r.getX(), (int) r.getY(), 0.55f);
        g.fillRect (r);
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.07f), r.getX(), r.getY(), juce::Colours::transparentWhite, r.getX() + r.getWidth() * 0.45f, r.getY() + r.getHeight() * 0.6f, false);
        g.setGradientFill (sheen); g.fillRect (r);
    }

    // raised module: plate + bevel + optional amber "active" strip and title with icon
    inline void module (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour accent, bool lit, int icon = -1)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.translated (0, 3).expanded (1), 12);
        plate (g, r, 11, juce::Colour (0xff2c2f34));
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), 11, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (r.expanded (0.5f), 11.5f, 1.0f);
        if (lit)
        {
            auto strip = r.withHeight (4).reduced (14, 0).translated (0, 1);
            g.setColour (accent.withAlpha (0.35f)); g.fillRoundedRectangle (strip.expanded (2, 3), 4);
            g.setColour (accent); g.fillRoundedRectangle (strip, 2);
        }
        if (title.isEmpty()) return;
        float tx = r.getX() + 16;
        const float ty = r.getY() + 16;
        if (icon >= 0)
        {   // small line icons drawn in code
            g.setColour (lit ? accent : juce::Colour (0xffc9ccd1));
            juce::Path ic;
            const float x = tx, y = ty;
            switch (icon % 4)
            {
                case 0: for (int i = 0; i < 3; ++i) { ic.startNewSubPath (x, y + 3 + i * 5.0f); ic.cubicTo (x + 5, y + i * 5.0f, x + 9, y + 6 + i * 5.0f, x + 15, y + 3 + i * 5.0f); } break;   // waves
                case 1: for (int i = 0; i < 3; ++i) { ic.startNewSubPath (x, y + 2 + i * 5.5f); ic.lineTo (x + 15, y + 2 + i * 5.5f); ic.addEllipse (x + 3 + i * 4.0f, y + i * 5.5f, 4, 4); } break;   // sliders
                case 2: ic.addEllipse (x, y, 15, 15); ic.startNewSubPath (x + 7.5f, y + 3.5f); ic.lineTo (x + 7.5f, y + 7.5f); ic.lineTo (x + 11, y + 9.5f); break;   // clock
                default: for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) ic.addEllipse (x + i * 4.2f, y + j * 4.2f, 2.4f, 2.4f); break;   // dots
            }
            g.strokePath (ic, juce::PathStrokeType (1.4f));
            tx += 24;
        }
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.setColour (juce::Colour (0xffeef0f3));
        g.drawText (title, (int) tx, (int) ty - 2, (int) r.getWidth() - 40, 20, juce::Justification::centredLeft);
    }

    // recessed dark glass screen with a thin amber rim and a faint grid
    inline void screen (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, bool grid = true, float rim = 0.55f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (r.expanded (3), 12);
        juce::ColourGradient cg (juce::Colour (0xff0d0f12), r.getX(), r.getY(), juce::Colour (0xff17130f), r.getX(), r.getBottom(), false);
        g.setGradientFill (cg); g.fillRoundedRectangle (r, 10);
        if (grid)
        {
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            for (float x = r.getX() + 24; x < r.getRight(); x += 24) g.drawVerticalLine ((int) x, r.getY() + 2, r.getBottom() - 2);
            for (float y = r.getY() + 24; y < r.getBottom(); y += 24) g.drawHorizontalLine ((int) y, r.getX() + 2, r.getRight() - 2);
        }
        g.setColour (accent.withAlpha (rim * 0.35f)); g.drawRoundedRectangle (r.expanded (1.5f), 11, 3.0f);
        g.setColour (accent.withAlpha (rim)); g.drawRoundedRectangle (r, 10, 1.2f);
        // glass reflection
        juce::ColourGradient gl (juce::Colours::white.withAlpha (0.06f), r.getX(), r.getY(), juce::Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.35f, false);
        g.setGradientFill (gl); g.fillRoundedRectangle (r.reduced (2), 9);
    }

    // machined knob: knurled rim, brushed cap, amber pointer with glow
    inline void knob (juce::Graphics& g, juce::Point<float> c, float rad, float ang, float a0, float a1, float startAng, juce::Colour accent, bool showArc = true)
    {
        // value arc on the faceplate
        if (showArc)
        {
            juce::Path track; track.addCentredArc (c.x, c.y, rad + 5, rad + 5, 0, a0, a1, true);
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path val; val.addCentredArc (c.x, c.y, rad + 5, rad + 5, 0, juce::jmin (startAng, ang), juce::jmax (startAng, ang), true);
            g.setColour (accent.withAlpha (0.3f)); g.strokePath (val, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (accent); g.strokePath (val, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // drop shadow + dark socket
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillEllipse (c.x - rad - 1, c.y - rad + 3, rad * 2 + 2, rad * 2 + 2);
        g.setColour (juce::Colour (0xff0b0c0e)); g.fillEllipse (c.x - rad - 2, c.y - rad - 2, rad * 2 + 4, rad * 2 + 4);
        // knurled skirt
        juce::ColourGradient sk (juce::Colour (0xff6d7178), c.x, c.y - rad, juce::Colour (0xff1c1e22), c.x, c.y + rad, false);
        g.setGradientFill (sk); g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        const int teeth = juce::jlimit (24, 60, (int) (rad * 1.6f));
        for (int i = 0; i < teeth; ++i)
        {
            const float a = ang + juce::MathConstants<float>::twoPi * (float) i / (float) teeth;
            g.drawLine (c.x + std::sin (a) * rad * 0.86f, c.y - std::cos (a) * rad * 0.86f, c.x + std::sin (a) * rad * 0.99f, c.y - std::cos (a) * rad * 0.99f, 1.0f);
        }
        // cap: conic-ish brushed look from several offset gradients
        const float cr = rad * 0.8f;
        juce::ColourGradient cap (juce::Colour (0xffd9dce0), c.x - cr * 0.6f, c.y - cr * 0.8f, juce::Colour (0xff3a3d42), c.x + cr * 0.5f, c.y + cr * 0.9f, false);
        cap.addColour (0.45, juce::Colour (0xff8a8e94)); cap.addColour (0.7, juce::Colour (0xff55595f));
        g.setGradientFill (cap); g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        juce::ColourGradient spot (juce::Colours::white.withAlpha (0.35f), c.x - cr * 0.35f, c.y - cr * 0.45f, juce::Colours::transparentWhite, c.x - cr * 0.35f + cr * 0.7f, c.y - cr * 0.45f + cr * 0.7f, true);
        g.setGradientFill (spot); g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        {   // concentric machining rings
            juce::Graphics::ScopedSaveState ss (g);
            for (float k = 0.25f; k < 1.0f; k += 0.12f) { g.setColour (juce::Colours::black.withAlpha (0.06f)); g.drawEllipse (c.x - cr * k, c.y - cr * k, cr * 2 * k, cr * 2 * k, 0.8f); }
        }
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.0f);
        // pointer
        const float px0 = c.x + std::sin (ang) * cr * 0.28f, py0 = c.y - std::cos (ang) * cr * 0.28f;
        const float px1 = c.x + std::sin (ang) * cr * 0.88f, py1 = c.y - std::cos (ang) * cr * 0.88f;
        g.setColour (accent.withAlpha (0.35f)); g.drawLine (px0, py0, px1, py1, juce::jmax (4.0f, rad * 0.16f));
        g.setColour (accent); g.drawLine (px0, py0, px1, py1, juce::jmax (2.0f, rad * 0.08f));
    }

    // amber-lit or recessed pill button
    inline void pill (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool over, juce::Colour accent, float corner = 6.0f)
    {
        if (on)
        {
            g.setColour (accent.withAlpha (0.35f)); g.fillRoundedRectangle (r.expanded (2), corner + 2);
            g.setGradientFill (juce::ColourGradient (accent.brighter (0.25f), r.getX(), r.getY(), accent.darker (0.25f), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, corner);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + corner, r.getRight() - corner);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1e22), r.getX(), r.getY(), juce::Colour (0xff2a2d32), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, corner);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (r, corner, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (over ? 0.16f : 0.07f)); g.drawRoundedRectangle (r.reduced (1), corner - 1, 1.0f);
        }
    }
}
