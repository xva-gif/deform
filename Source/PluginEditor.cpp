#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour cBg (0xff1d1d20), cPanel (0xff27272b), cDark (0xff0b0b0c), cHi (0xffff9a2e), cTxt (0xffc9c9c9),
                       cLcd (0xff0a0f0a), cLed (0xffff5a2e), cYel (0xffffe08a);

    juce::Font uiFont (float h, float kern = 0.1f)
    {
        return juce::Font (juce::FontOptions (h, juce::Font::bold)).withHorizontalScale (0.85f).withExtraKerningFactor (kern);
    }
    juce::Font monoFont (float h)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain));
    }
    float textWidth (const juce::Font& f, const juce::String& s)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.f, 0.f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }
    float toDb (float v) { return 20.f * std::log10 (juce::jmax (v, 1e-5f)); }
}

// ------------------------------------------------------------------ look and feel
struct DeformLAF : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cr = R * 0.65f;

        g.setColour (cTxt);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 10.f, sx = std::sin (a), sy = -std::cos (a);
            g.drawLine (c.x + sx * (R - 6.f), c.y + sy * (R - 6.f), c.x + sx * R, c.y + sy * R, 2.f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (c.x - cr, c.y - cr + 3.f, cr * 2.f, cr * 2.f);
        g.setColour (juce::Colour (0xff0a0a0b));
        g.fillEllipse (c.x - cr - 2.f, c.y - cr - 2.f, cr * 2.f + 4.f, cr * 2.f + 4.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5a60), c.x - cr * 0.25f, c.y - cr * 0.45f,
                                                 juce::Colour (0xff1a1a1d), c.x + cr * 0.6f, c.y + cr * 0.7f, true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.f, cr * 2.f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        for (int i = 0; i < 32; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 32.f, sx = std::sin (a), sy = -std::cos (a);
            g.drawLine (c.x + sx * cr * 0.8f, c.y + sy * cr * 0.8f, c.x + sx * cr, c.y + sy * cr, 1.f);
        }
        const float a = a0 + (a1 - a0) * pos;
        juce::Path p;
        p.addRoundedRectangle (-1.5f, -cr + 3.f, 3.f, cr * 0.72f, 1.5f);
        g.setColour (juce::Colour (0xfff2efe6));
        g.fillPath (p, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        if (s.hasKeyboardFocus (false))
        {
            g.setColour (cHi);
            g.drawEllipse (c.x - cr - 4.f, c.y - cr - 4.f, cr * 2.f + 8.f, cr * 2.f + 8.f, 1.5f);
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto kind = b.getProperties()["kind"].toString();
        auto r = b.getLocalBounds().toFloat().reduced (1.f);
        const bool on = b.getToggleState();

        if (kind == "led")
        {
            const float d = juce::jmin (r.getWidth(), r.getHeight()) - 2.f;
            auto e = juce::Rectangle<float> (d, d).withCentre (r.getCentre());
            if (on)
            {
                g.setColour (cLed.withAlpha (0.3f)); g.fillEllipse (e.expanded (3.f));
                g.setColour (cLed);
            }
            else g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillEllipse (e);
            g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (e.expanded (1.f), 2.f);
            return;
        }

        const bool pressed = on || down;
        auto face = pressed ? r.withTrimmedTop (2.f) : r.withTrimmedBottom (2.f);
        if (! pressed) { g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.translated (0.f, 2.f).withHeight (r.getHeight() - 2.f), 4.f); }
        g.setGradientFill (juce::ColourGradient (cBg.brighter (pressed ? 0.f : 0.15f), 0.f, face.getY(),
                                                 pressed ? cDark.brighter (0.1f) : cPanel, 0.f, face.getBottom(), false));
        g.fillRoundedRectangle (face, 4.f);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRoundedRectangle (face, 4.f, 1.f);
        if (over && ! pressed) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (face, 4.f); }

        if (kind == "lamp")
        {
            const auto lamp = juce::Rectangle<float> (8.f, 8.f).withCentre ({ face.getX() + 14.f, face.getCentreY() });
            if (on) { g.setColour (cLed.withAlpha (0.35f)); g.fillEllipse (lamp.expanded (3.f)); g.setColour (cLed); }
            else g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (lamp);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const auto kind = b.getProperties()["kind"].toString();
        if (kind == "led") return;
        auto r = b.getLocalBounds().reduced (2);
        const bool pressed = b.getToggleState();
        if (kind == "lamp") r = r.withTrimmedLeft (22);
        g.setColour (pressed ? juce::Colours::white : cTxt);
        g.setFont (uiFont (13.f, 0.12f));
        g.drawText (b.getButtonText(), r.translated (0, pressed ? 1 : 0), kind == "lamp" ? juce::Justification::centredLeft : juce::Justification::centred, false);
    }
};

// ------------------------------------------------------------------ scope
struct ScopeComp : juce::Component
{
    explicit ScopeComp (DeformProcessor& pr) : p (pr) {}

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (cLcd); g.fillRoundedRectangle (r, 5.f);
        g.setColour (cHi.withAlpha (0.13f));
        for (int k = 0; k <= 10; ++k) g.drawLine (r.getX() + r.getWidth() * (float) k / 10.f, r.getY(), r.getX() + r.getWidth() * (float) k / 10.f, r.getBottom(), 1.f);
        for (int k = 0; k <= 5; ++k)  g.drawLine (r.getX(), r.getY() + r.getHeight() * (float) k / 5.f, r.getRight(), r.getY() + r.getHeight() * (float) k / 5.f, 1.f);
        g.setColour (cHi.withAlpha (0.3f)); g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), 1.f);

        constexpr int N = 1536, M = 512;
        std::array<float, N> w {}, d {};
        const int pos = p.scopePos.load (std::memory_order_acquire);
        for (int i = 0; i < N; ++i)
        {
            const auto idx = (size_t) ((pos - N + i) & (DeformProcessor::scopeSize - 1));
            w[(size_t) i] = p.scopeWet[idx].load (std::memory_order_relaxed);
            d[(size_t) i] = p.scopeDry[idx].load (std::memory_order_relaxed);
        }
        int t = 0;
        for (int i = 1; i < 1024; ++i) if (w[(size_t) i - 1] <= 0.f && w[(size_t) i] > 0.f) { t = i; break; }

        const float amp = r.getHeight() * 0.5f - 10.f;
        auto build = [&] (const std::array<float, N>& s)
        {
            juce::Path path;
            for (int i = 0; i < M; ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / (float) (M - 1);
                const float y = r.getCentreY() - juce::jlimit (-1.f, 1.f, s[(size_t) (t + i)]) * amp;
                i == 0 ? path.startNewSubPath (x, y) : path.lineTo (x, y);
            }
            return path;
        };
        g.saveState(); g.reduceClipRegion (r.toNearestInt());
        g.setColour (cHi.withAlpha (0.3f)); g.strokePath (build (d), juce::PathStrokeType (1.f));
        const auto wp = build (w);
        g.setColour (cHi.withAlpha (0.18f)); g.strokePath (wp, juce::PathStrokeType (6.f, juce::PathStrokeType::curved));
        g.setColour (cHi);                   g.strokePath (wp, juce::PathStrokeType (2.f, juce::PathStrokeType::curved));
        g.restoreState();

        static const char* modes[] = { "SOFT", "HARD", "FOLD", "RECT" };
        auto& a = p.apvts;
        juce::String left = modes[juce::jlimit (0, 3, (int) a.getRawParameterValue ("mode")->load())];
        if (a.getRawParameterValue ("delta")->load() > 0.5f) left << " / DELTA";
        juce::String right;
        if (a.getRawParameterValue ("bypass")->load() > 0.5f) right = "BYPASSED";
        else
        {
            right = a.getRawParameterValue ("on_crush")->load() > 0.5f
                      ? juce::String ((int) a.getRawParameterValue ("bits")->load()) + "BIT / " + juce::String (a.getRawParameterValue ("rate")->load() / 1000.f, 1) + "K"
                      : juce::String ("CLEAN 16BIT");
            const int os = (int) a.getRawParameterValue ("os")->load();
            if (os > 0) right << " / OS " << (1 << os) << "X";
        }
        g.setColour (cHi.withAlpha (0.85f)); g.setFont (monoFont (11.f));
        g.drawText (left, getLocalBounds().reduced (10, 6), juce::Justification::topLeft);
        g.setColour (cHi.withAlpha (0.55f));
        g.drawText (right, getLocalBounds().reduced (10, 6), juce::Justification::topRight);
    }
    DeformProcessor& p;
};

// ------------------------------------------------------------------ meter
struct MeterComp : juce::Component
{
    explicit MeterComp (DeformProcessor& pr) : p (pr) {}

    void tick()
    {
        const float pk = p.meterPeak.exchange (0.f), rms = p.meterRms.load(), gr = p.meterGr.exchange (1.f);
        pkS = juce::jmax (pk, pkS * 0.93f); rmsS = rmsS * 0.75f + rms * 0.25f;
        if (pk >= hold) { hold = pk; holdT = 45; } else if (holdT > 0) --holdT; else hold *= 0.96f;
        if (pk > 1.f) clip = true;
        grNow = gr;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float W = (float) getWidth(), H = (float) getHeight();
        constexpr float DMIN = -48.f, DMAX = 6.f; constexpr int NSEG = 78;
        const float step = (H - 8.f) / (float) NSEG;
        auto yOf = [&] (float db) { return H - 4.f - (juce::jlimit (DMIN, DMAX, db) - DMIN) / (DMAX - DMIN) * (H - 8.f); };
        g.setColour (cLcd); g.fillRoundedRectangle (0.f, 0.f, W, H, 4.f);

        auto bar = [&] (float x, float w, float db)
        {
            for (int i = 0; i < NSEG; ++i)
            {
                const float sdb = DMIN + ((float) i + 0.5f) / (float) NSEG * (DMAX - DMIN), yb = H - 4.f - (float) i * step;
                g.setColour ((sdb > -1.f ? cLed : sdb > -6.f ? cYel : cHi).withAlpha (sdb <= db ? 1.f : 0.13f));
                g.fillRect (x, yb - step + 0.75f, w, step - 1.5f);
            }
        };
        bar (23.f, 22.f, toDb (rmsS));
        bar (49.f, 19.f, toDb (pkS));
        g.setColour (juce::Colours::white);
        g.fillRect (49.f, yOf (toDb (hold)) - 1.f, 19.f, 1.5f);

        g.setFont (monoFont (10.f));
        for (int d : { 0, -6, -12, -18, -24, -36, -48 })
        {
            const float y = yOf ((float) d);
            g.setColour ((d == 0 ? cLed : cTxt).withAlpha (d == 0 ? 0.9f : 0.3f));
            g.fillRect (21.f, y - 0.4f, W - 21.f, 0.8f);
            g.setColour (cTxt.withAlpha (0.85f));
            g.drawText (juce::String (d), 0, (int) y - 7, 19, 14, juce::Justification::centredRight);
        }
    }
    DeformProcessor& p;
    float pkS = 0.f, rmsS = 0.f, hold = 0.f, grNow = 1.f;
    int holdT = 0;
    bool clip = false;
};

// ------------------------------------------------------------------ content
class DeformEditor::Content : public juce::Component, private juce::Timer
{
public:
    explicit Content (DeformProcessor& pr) : p (pr), scope (pr), meter (pr)
    {
        setLookAndFeel (&laf);
        setWantsKeyboardFocus (true);

        juce::Random rnd (7);
        noise = juce::Image (juce::Image::ARGB, 160, 160, true);
        for (int y = 0; y < 160; ++y)
            for (int x = 0; x < 160; ++x)
                noise.setPixelAt (x, y, juce::Colours::black.withAlpha (rnd.nextFloat() * 0.09f));

        auto mk = [this] (juce::TextButton& b, const char* text, const char* kind, juce::Rectangle<int> r)
        {
            b.setButtonText (text); b.getProperties().set ("kind", kind); b.setBounds (r);
            b.setMouseCursor (juce::MouseCursor::PointingHandCursor);
            addAndMakeVisible (b);
        };

        // header
        mk (prevB, "<", "", { 392, 40, 30, 28 });
        mk (nextB, ">", "", { 588, 40, 30, 28 });
        mk (rndB, "RAND", "", { 624, 40, 54, 28 });
        mk (bypB, "BYPASS", "", { 686, 40, 84, 28 });
        mk (ledB, "", "led", { 774, 46, 16, 16 }); ledB.setInterceptsMouseClicks (false, false);
        prevB.onClick = [this] { step (-1); };
        nextB.onClick = [this] { step (1); };
        rndB.onClick = [this] { p.randomise(); p.updateHostDisplay(); };
        bypB.onClick = [this] { toggle ("bypass"); };

        // shape
        static const char* modeNames[] = { "SOFT", "HARD", "FOLD", "RECTIFY" };
        for (int i = 0; i < 4; ++i)
        {
            mk (modeB[i], modeNames[i], "lamp", { 544, 150 + i * 39, 132, 30 });
            modeB[i].onClick = [this, i] { p.setParam ("mode", (float) i); };
        }

        // modules and knobs
        struct M { const char* title; const char* pw; float x, w; int row; std::vector<std::pair<const char*, const char*>> k; };
        const std::vector<M> mods = {
            { "DISTORTION", "on_dist",   46.f,  296.f, 0, { { "drive", "DRIVE" }, { "tube", "TUBE" }, { "mech", "MECH" } } },
            { "FILTER",     "on_filter", 364.f, 296.f, 0, { { "cutoff", "CUTOFF" }, { "reso", "RESO" } } },
            { "COMPRESSOR", "on_comp",   46.f,  190.f, 1, { { "comp", "COMP" }, { nullptr, nullptr } } },
            { "CRUSH",      "on_crush",  258.f, 190.f, 1, { { "bits", "BITS" }, { "rate", "RATE" } } },
            { "MASTER",     nullptr,     470.f, 190.f, 1, { { "mix", "MIX" }, { "out", "LEVEL" } } },
        };
        const juce::Font hf = uiFont (13.f, 0.22f);
        for (auto& m : mods)
        {
            const float hy = m.row == 0 ? 371.f : 527.f;
            Module mod; mod.title = m.title; mod.r = { m.x, hy, m.w, 20.f };
            const float tw = textWidth (hf, m.title), grp = (m.pw ? 22.f : 0.f) + tw, gx = m.x + (m.w - grp) / 2.f;
            mod.textR = { gx + (m.pw ? 22.f : 0.f), hy, tw + 2.f, 20.f };
            mod.gx = gx; mod.grp = grp;
            if (m.pw)
            {
                auto b = std::make_unique<juce::TextButton>();
                mk (*b, "", "led", { (int) gx, (int) hy + 2, 16, 16 });
                const juce::String id (m.pw);
                b->onClick = [this, id] { toggle (id); };
                mod.pwId = id; mod.pw = std::move (b);
            }
            modules.push_back (std::move (mod));

            const float slotW = m.w / (float) m.k.size(), ring = hy + 44.f;
            for (size_t i = 0; i < m.k.size(); ++i)
            {
                const float cx = m.x + slotW * ((float) i + 0.5f);
                if (m.k[i].first == nullptr) // phat button in the compressor slot
                {
                    mk (phatB, "PHAT", "lamp", { (int) cx - 40, (int) ring + 20, 80, 30 });
                    phatB.onClick = [this] { toggle ("phat"); };
                    continue;
                }
                auto k = std::make_unique<Knob>();
                k->id = m.k[i].first; k->label = m.k[i].second;
                k->s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
                k->s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                k->s.setRotaryParameters (-0.75f * juce::MathConstants<float>::pi, 0.75f * juce::MathConstants<float>::pi, true);
                k->s.setMouseDragSensitivity (150);
                k->s.setBounds ((int) cx - 34, (int) ring, 68, 68);
                addAndMakeVisible (k->s);
                k->att = std::make_unique<juce::SliderParameterAttachment> (*p.apvts.getParameter (k->id), k->s, nullptr);
                k->s.setDoubleClickReturnValue (true, k->s.getValue());
                k->labelR = { (int) cx - 40, (int) ring - 20, 80, 16 };
                k->valR = { (int) cx - 31, (int) ring + 72, 62, 18 };
                if (auto* par = p.apvts.getParameter (k->id)) k->s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
                knobs.push_back (std::move (k));
            }
        }

        // scope, meter
        scope.setBounds (40, 134, 474, 195); addAndMakeVisible (scope);
        meter.setBounds (709, 182, 72, 460); addAndMakeVisible (meter);
        mk (clipB, "", "led", { 766, 153, 16, 16 });
        clipB.onClick = [this] { meter.clip = false; };
        mk (limB, "LIMITER", "", { 706, 690, 76, 28 });
        limB.onClick = [this] { toggle ("limit"); };

        // tools
        mk (aB, "A", "", { 30, 693, 30, 28 });  aB.onClick = [this] { p.switchAB (0); };
        mk (bB, "B", "", { 62, 693, 30, 28 });  bB.onClick = [this] { p.switchAB (1); };
        mk (cpB, "COPY A TO B", "", { 94, 693, 100, 28 }); cpB.onClick = [this] { p.copyToOtherSlot(); };
        mk (undoB, "UNDO", "", { 214, 693, 56, 28 }); undoB.onClick = [this] { p.undo(); };
        mk (redoB, "REDO", "", { 274, 693, 56, 28 }); redoB.onClick = [this] { p.redo(); };
        mk (agcB, "AUTO GAIN", "", { 350, 693, 86, 28 }); agcB.onClick = [this] { toggle ("agc"); };
        mk (dltB, "DELTA", "", { 440, 693, 60, 28 });     dltB.onClick = [this] { toggle ("delta"); };
        mk (osB, "OVERSAMPLE OFF", "", { 504, 693, 140, 28 });
        osB.onClick = [this] { p.setParam ("os", (float) (((int) raw ("os") + 1) % 4)); };
        undoB.setTooltip ("Undo (Ctrl/Cmd+Z)"); redoB.setTooltip ("Redo (Ctrl/Cmd+Shift+Z)");

        startTimerHz (30);
        timerCallback();
    }

    ~Content() override { stopTimer(); setLookAndFeel (nullptr); }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getModifiers().isCommandDown() && (k.getTextCharacter() == 'z' || k.getTextCharacter() == 'Z'))
        {
            k.getModifiers().isShiftDown() ? p.redo() : p.undo();
            return true;
        }
        if (k.getModifiers().isCommandDown() && (k.getTextCharacter() == 'y' || k.getTextCharacter() == 'Y')) { p.redo(); return true; }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (cBg);
        g.setTiledImageFill (noise, 0, 0, 1.f); g.fillRect (getLocalBounds());
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRect (getLocalBounds(), 1);

        // screws
        for (int i = 0; i < 4; ++i)
        {
            const float x = (i % 2 == 0) ? 8.f : (float) baseW - 21.f, y = (i < 2) ? 8.f : (float) baseH - 21.f;
            auto r = juce::Rectangle<float> (x, y, 13.f, 13.f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d8d8), r.getX() + 4.f, r.getY() + 3.f, juce::Colour (0xff6c6c6c), r.getRight(), r.getBottom(), true));
            g.fillEllipse (r);
            g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (r, 1.f);
            g.setColour (juce::Colour (0xff111111));
            const float a = (float) i * 0.9f + 0.4f;
            g.drawLine (r.getCentreX() - std::cos (a) * 5.f, r.getCentreY() - std::sin (a) * 5.f, r.getCentreX() + std::cos (a) * 5.f, r.getCentreY() + std::sin (a) * 5.f, 1.6f);
        }

        // logo (white, deformed D)
        {
            const float sc = 54.f / 48.f;
            auto tf = juce::AffineTransform::scale (sc).translated (30.f, 22.f);
            juce::Path top, bot;
            top.startNewSubPath (12, 22); top.lineTo (12, 9); top.lineTo (22, 9); top.cubicTo (34, 9, 40, 15, 40, 22);
            bot.startNewSubPath (16, 27); bot.lineTo (16, 40); bot.lineTo (26, 40); bot.cubicTo (38, 40, 44, 34, 44, 27);
            g.setColour (juce::Colours::white);
            g.strokePath (top, juce::PathStrokeType (5.f * sc, juce::PathStrokeType::curved, juce::PathStrokeType::butt), tf);
            g.strokePath (bot, juce::PathStrokeType (5.f * sc, juce::PathStrokeType::curved, juce::PathStrokeType::butt), tf);
            g.fillRect (juce::Rectangle<float> (21.f, 23.4f, 13.f, 2.4f).transformedBy (tf));
        }
        g.setColour (juce::Colours::white);
        g.setFont (uiFont (50.f, 0.06f));
        g.drawText ("DEFORM", 96, 18, 300, 50, juce::Justification::centredLeft, false);
        g.setFont (uiFont (11.f, 0.3f));
        g.drawText ("BIT DISTORTION UNIT  DF-1", 98, 66, 300, 16, juce::Justification::centredLeft, false);

        // preset display
        g.setColour (cLcd); g.fillRoundedRectangle (430.f, 40.f, 150.f, 28.f, 3.f);
        g.setColour (cHi); g.setFont (monoFont (12.f));
        g.drawText (p.presetLabel, 430, 40, 150, 28, juce::Justification::centred);

        // stripe
        g.setColour (cHi);
        g.fillRect (30, 94, 760, 3); g.fillRect (30, 100, 760, 3);

        // boxes
        auto box = [&] (juce::Rectangle<float> r)
        {
            g.setColour (cPanel); g.fillRoundedRectangle (r, 6.f);
            g.setColour (juce::Colours::black.withAlpha (0.3f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
            g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawLine (r.getX() + 6.f, r.getBottom(), r.getRight() - 6.f, r.getBottom(), 1.f);
        };
        // bezel
        g.setColour (cDark); g.fillRoundedRectangle (30.f, 124.f, 494.f, 215.f, 10.f);
        box ({ 30.f, 355.f, 646.f, 322.f });
        box ({ 698.f, 124.f, 92.f, 597.f });

        auto head = [&] (const juce::String& t, float x, float y, float w, float tx, float tw, float gx, float grp)
        {
            g.setColour (cTxt.withAlpha (0.55f));
            g.fillRect (x, y + 9.f, juce::jmax (0.f, gx - 8.f - x), 2.f);
            g.fillRect (gx + grp + 8.f, y + 9.f, juce::jmax (0.f, x + w - (gx + grp + 8.f)), 2.f);
            g.setColour (cTxt); g.setFont (uiFont (13.f, 0.22f));
            g.drawText (t, juce::Rectangle<float> (tx, y, tw, 20.f).toNearestInt(), juce::Justification::centredLeft, false);
        };
        {
            const juce::Font hf = uiFont (13.f, 0.22f);
            const float tw = textWidth (hf, "SHAPE");
            head ("SHAPE", 544.f, 124.f, 132.f, 544.f + (132.f - tw) / 2.f, tw + 2.f, 544.f + (132.f - tw) / 2.f, tw);
            const float tw2 = textWidth (hf, "OUT");
            head ("OUT", 706.f, 130.f, 76.f, 706.f + (76.f - tw2) / 2.f, tw2 + 2.f, 706.f + (76.f - tw2) / 2.f, tw2);
        }
        for (auto& m : modules) head (m.title, m.r.getX(), m.r.getY(), m.r.getWidth(), m.textR.getX(), m.textR.getWidth(), m.gx, m.grp);

        // knob labels and values
        for (auto& k : knobs)
        {
            const bool modOn = moduleOn (k->id);
            g.setColour (cTxt.withAlpha (modOn ? 1.f : 0.4f)); g.setFont (uiFont (13.f, 0.16f));
            g.drawText (k->label, k->labelR, juce::Justification::centred, false);
            g.setColour (cLcd); g.fillRoundedRectangle (k->valR.toFloat(), 3.f);
            g.setColour (cHi.withAlpha (modOn ? 1.f : 0.4f)); g.setFont (monoFont (11.f));
            g.drawText (p.apvts.getParameter (k->id)->getCurrentValueAsText(), k->valR, juce::Justification::centred, false);
        }

        // meter column readouts
        g.setColour (cLcd); g.fillRoundedRectangle (706.f, 150.f, 56.f, 20.f, 3.f);
        g.fillRoundedRectangle (706.f, 664.f, 76.f, 20.f, 3.f);
        g.setColour (cHi); g.setFont (monoFont (11.f));
        const float pd = toDb (meter.hold);
        g.drawText (pd < -60.f ? "-INF" : juce::String (pd, 1) + " DB", 706, 150, 56, 20, juce::Justification::centred);
        g.drawText ("GR " + juce::String (toDb (meter.grNow), 1), 706, 664, 76, 20, juce::Justification::centred);
        g.setColour (cTxt); g.setFont (uiFont (10.f, 0.1f));
        g.drawText ("RMS", 743 - 20, 646, 40, 12, juce::Justification::centred, false);
        g.drawText ("PK", 767 - 20, 646, 40, 12, juce::Justification::centred, false);

        // tool separators
        g.setColour (cTxt.withAlpha (0.3f));
        for (int x : { 204, 340 }) g.fillRect (x, 697, 1, 20);
    }

private:
    struct Knob
    {
        juce::String id, label;
        juce::Slider s;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        juce::Rectangle<int> labelR, valR;
    };
    struct Module
    {
        juce::String title, pwId;
        juce::Rectangle<float> r, textR;
        float gx = 0.f, grp = 0.f;
        std::unique_ptr<juce::TextButton> pw;
    };

    float raw (const char* id) const { return p.apvts.getRawParameterValue (id)->load(); }
    void toggle (const juce::String& id) { p.setParam (id, raw (id.toRawUTF8()) > 0.5f ? 0.f : 1.f); }
    void step (int d)
    {
        const int n = p.getNumPrograms();
        p.setCurrentProgram ((p.getCurrentProgram() + d + n) % n);
        p.updateHostDisplay();
    }
    bool moduleOn (const juce::String& knobId) const
    {
        if (knobId == "drive" || knobId == "tube" || knobId == "mech") return raw ("on_dist") > 0.5f;
        if (knobId == "cutoff" || knobId == "reso") return raw ("on_filter") > 0.5f;
        if (knobId == "comp") return raw ("on_comp") > 0.5f;
        if (knobId == "bits" || knobId == "rate") return raw ("on_crush") > 0.5f;
        return true;
    }

    void timerCallback() override
    {
        p.historyTick();
        const int mode = (int) raw ("mode");
        for (int i = 0; i < 4; ++i) modeB[i].setToggleState (mode == i, juce::dontSendNotification);
        for (auto& m : modules) if (m.pw) m.pw->setToggleState (raw (m.pwId.toRawUTF8()) > 0.5f, juce::dontSendNotification);
        const bool byp = raw ("bypass") > 0.5f;
        bypB.setToggleState (byp, juce::dontSendNotification);
        ledB.setToggleState (! byp, juce::dontSendNotification);
        phatB.setToggleState (raw ("phat") > 0.5f, juce::dontSendNotification);
        agcB.setToggleState (raw ("agc") > 0.5f, juce::dontSendNotification);
        dltB.setToggleState (raw ("delta") > 0.5f, juce::dontSendNotification);
        limB.setToggleState (raw ("limit") > 0.5f, juce::dontSendNotification);
        aB.setToggleState (p.getABSlot() == 0, juce::dontSendNotification);
        bB.setToggleState (p.getABSlot() == 1, juce::dontSendNotification);
        cpB.setButtonText (p.getABSlot() == 0 ? "COPY A TO B" : "COPY B TO A");
        const int os = (int) raw ("os");
        osB.setButtonText (os == 0 ? "OVERSAMPLE OFF" : "OVERSAMPLE " + juce::String (1 << os) + "X");
        meter.tick();
        clipB.setToggleState (meter.clip, juce::dontSendNotification);
        scope.repaint();
        repaint();
    }

    DeformProcessor& p;
    DeformLAF laf;
    juce::Image noise;
    ScopeComp scope;
    MeterComp meter;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Module> modules;
    juce::TextButton prevB, nextB, rndB, bypB, ledB, phatB, clipB, limB, aB, bB, cpB, undoB, redoB, agcB, dltB, osB, modeB[4];
};

// ------------------------------------------------------------------ editor
DeformEditor::DeformEditor (DeformProcessor& p) : AudioProcessorEditor (p)
{
    content = std::make_unique<Content> (p);
    content->setBounds (0, 0, baseW, baseH);
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (410, 368, 1640, 1470);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);
}

DeformEditor::~DeformEditor() = default;

void DeformEditor::resized()
{
    if (content != nullptr)
        content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));
}
