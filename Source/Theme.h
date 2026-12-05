#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Colour skins for CYBORG. "From Image" is filled in from the user's imported picture.
struct Theme
{
    juce::String name;
    juce::Colour bg, panel, line, text, dim;
    juce::Colour primary, secondary, tertiary, quaternary;   // looper, effects/filter, pitch/flip, modulation
    std::array<juce::Colour, 6> fx;
    bool metal = false;   // Gunmetal: brushed panels, machined knobs, glowing screens

    // 0-5 originals, 6 = From Image (kept at 6 so older projects still load), 7-11 styled after popular DAWs
    static juce::StringArray names() { return { "Neon Cyborg", "Blood Circuit", "Toxic Lab", "Gold Chrome", "Arctic Ice", "Stealth Mono", "From Image",
                                                "Pattern Orange", "Session Grey", "Studio Graphite", "Console Blue", "Arranger Steel", "Gunmetal" }; }
    static juce::StringArray dawStyles() { return { "", "", "", "", "", "", "", "FL Studio style", "Ableton Live style", "Logic Pro style", "Pro Tools style", "Cubase style", "" }; }

    static Theme get (int index)
    {
        using C = juce::Colour;
        switch (index)
        {
            case 1: return make ("Blood Circuit", C (0xff0a0505), C (0xff170c0d), C (0xff3a1a1d), C (0xffffe3e3), C (0xff9a7072),
                                 C (0xffff2b3d), C (0xffff6a3d), C (0xffffc23d), C (0xffff8a8a));
            case 2: return make ("Toxic Lab", C (0xff040805), C (0xff0b140d), C (0xff1c3322), C (0xffe0ffe6), C (0xff6f9a78),
                                 C (0xff7dff2e), C (0xff19ffb0), C (0xffd8ff2e), C (0xff2effe0));
            case 3: return make ("Gold Chrome", C (0xff080706), C (0xff15120d), C (0xff3a3122), C (0xfffff4dc), C (0xffa0927a),
                                 C (0xffffc84a), C (0xffe6e6e6), C (0xffff9d2e), C (0xffbfa36a));
            case 4: return make ("Arctic Ice", C (0xff050810), C (0xff0c1320), C (0xff1e2c44), C (0xffe6f3ff), C (0xff7d93b0),
                                 C (0xff8fd3ff), C (0xffc9b6ff), C (0xffffffff), C (0xff5ab0ff));
            case 5: return make ("Stealth Mono", C (0xff060606), C (0xff111111), C (0xff2c2c2c), C (0xffeeeeee), C (0xff8a8a8a),
                                 C (0xffffffff), C (0xffbdbdbd), C (0xff9a9a9a), C (0xffd8d8d8));
            // ---- DAW-style skins (colour palettes only; no logos or names on the plugin) ----
            case 7: { auto t = make ("Pattern Orange", C (0xff262d31), C (0xff34404a), C (0xff4a5964), C (0xffe8eef2), C (0xff8d9ca6),
                                     C (0xffff9b2f), C (0xff9fcf3a), C (0xfff2c94c), C (0xff63b3ed));
                      t.fx = { C (0xffff9b2f), C (0xff9fcf3a), C (0xff63b3ed), C (0xfff2c94c), C (0xffe8657a), C (0xffb48ef0) }; return t; }
            case 8: { auto t = make ("Session Grey", C (0xff1e1e1e), C (0xff2f2f2f), C (0xff454545), C (0xffe6e6e6), C (0xff8f8f8f),
                                     C (0xffff764d), C (0xff5dd5e0), C (0xffffd43b), C (0xffb3e66b));
                      t.fx = { C (0xffff764d), C (0xffffd43b), C (0xff5dd5e0), C (0xffb3e66b), C (0xffff9fd0), C (0xff9fb6ff) }; return t; }
            case 9: { auto t = make ("Studio Graphite", C (0xff141416), C (0xff232326), C (0xff3a3a3f), C (0xfff2f2f7), C (0xff8e8e93),
                                     C (0xff3d8bff), C (0xff63d45c), C (0xfff5c842), C (0xffbf7bff));
                      t.fx = { C (0xff63d45c), C (0xff3d8bff), C (0xfff5c842), C (0xffbf7bff), C (0xff4fd1d9), C (0xffff6b6b) }; return t; }
            case 10: { auto t = make ("Console Blue", C (0xff1b1e21), C (0xff272c31), C (0xff3b434b), C (0xffdfe6ec), C (0xff86929c),
                                      C (0xff2e9bd6), C (0xff5bc236), C (0xffe03e36), C (0xfff0b429));
                       t.fx = { C (0xff2e9bd6), C (0xff5bc236), C (0xfff0b429), C (0xff35c4c4), C (0xffe03e36), C (0xff9b7be8) }; return t; }
            case 11: { auto t = make ("Arranger Steel", C (0xff1a1e23), C (0xff262c34), C (0xff3a434e), C (0xffe3e9f0), C (0xff8794a3),
                                      C (0xff4c9aff), C (0xfff0a030), C (0xff47c6d6), C (0xffd65cc8));
                       t.fx = { C (0xff4c9aff), C (0xff47c6d6), C (0xfff0a030), C (0xff8fd14f), C (0xffd65cc8), C (0xffff6f61) }; return t; }
            case 12: { auto t = make ("Gunmetal", C (0xff141518), C (0xff25282c), C (0xff3d4147), C (0xffeef0f3), C (0xff9da2a9),
                                      C (0xffff7b1c), C (0xffffa54a), C (0xffffc37a), C (0xffff5b2e));
                       t.fx = { C (0xffff7b1c), C (0xffffa54a), C (0xffffd08a), C (0xffff5b2e), C (0xffe9eaec), C (0xffffb347) };
                       t.metal = true; return t; }
            default: break;
        }
        Theme t = make ("Neon Cyborg", C (0xff05070a), C (0xff0d1218), C (0xff1e2a36), C (0xffd8f6ff), C (0xff6c8796),
                        C (0xffff2bd6), C (0xff27f3ff), C (0xff9dff3a), C (0xffffb02e));
        t.fx = { C (0xff27f3ff), C (0xff5b8cff), C (0xffff2bd6), C (0xffffb02e), C (0xff9dff3a), C (0xffff4d4d) };
        return t;
    }

    // Build a theme whose accents come from the most vivid colours in an image.
    static Theme fromImage (const juce::Image& img)
    {
        Theme t = get (0);
        t.name = "From Image";
        if (! img.isValid()) return t;

        // hue histogram weighted by saturation x brightness
        std::array<float, 36> bins {};
        const int step = juce::jmax (1, juce::jmin (img.getWidth(), img.getHeight()) / 120);
        float brightSum = 0; int count = 0;
        for (int y = 0; y < img.getHeight(); y += step)
            for (int x = 0; x < img.getWidth(); x += step)
            {
                auto c = img.getPixelAt (x, y);
                const float s = c.getSaturation(), b = c.getBrightness();
                bins[(size_t) juce::jlimit (0, 35, (int) (c.getHue() * 36))] += s * s * b;
                brightSum += b; ++count;
            }
        int best = 0; for (int i = 1; i < 36; ++i) if (bins[(size_t) i] > bins[(size_t) best]) best = i;
        int second = (best + 18) % 36; float sv = -1;
        for (int i = 0; i < 36; ++i)
        {
            const int dist = juce::jmin (std::abs (i - best), 36 - std::abs (i - best));
            if (dist >= 6 && bins[(size_t) i] > sv) { sv = bins[(size_t) i]; second = i; }
        }
        const float h1 = (best + 0.5f) / 36.0f, h2 = sv > 0.0001f ? (second + 0.5f) / 36.0f : std::fmod (h1 + 0.5f, 1.0f);
        auto vivid = [] (float h, float s = 0.85f, float b = 1.0f) { return juce::Colour::fromHSV (std::fmod (h + 1.0f, 1.0f), s, b, 1.0f); };

        t.primary = vivid (h1); t.secondary = vivid (h2);
        t.tertiary = vivid (h1 + 0.08f, 0.6f); t.quaternary = vivid (h2 + 0.08f, 0.6f);
        t.fx = { vivid (h1), vivid (h1 + 0.06f), vivid (h2), vivid (h2 + 0.06f), vivid (h1 - 0.06f, 0.7f), vivid (h2 - 0.06f, 0.7f) };
        t.panel = vivid (h1, 0.35f, 0.08f); t.line = vivid (h1, 0.3f, 0.22f); t.bg = juce::Colour (0xff050505);
        juce::ignoreUnused (brightSum, count);
        return t;
    }

private:
    static Theme make (juce::String n, juce::Colour bg, juce::Colour panel, juce::Colour line, juce::Colour text, juce::Colour dim,
                       juce::Colour p, juce::Colour s, juce::Colour t3, juce::Colour t4)
    {
        Theme t; t.name = n; t.bg = bg; t.panel = panel; t.line = line; t.text = text; t.dim = dim;
        t.primary = p; t.secondary = s; t.tertiary = t3; t.quaternary = t4;
        t.fx = { s, s.withRotatedHue (0.08f), p, t4, t3, p.withRotatedHue (-0.06f) };
        return t;
    }
};
