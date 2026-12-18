#pragma once
// Shared pixel-art UI kit (theme, helpers, knobs, look and feel) for PsyDrive.
// Generated from the PsyCut editor so both plugins look the same.
#include <juce_audio_processors/juce_audio_processors.h>

namespace psyui
{
using namespace juce;
using APVTS = AudioProcessorValueTreeState;

namespace theme
{
    inline const Colour bg        { 0xff0e1030 };
    inline const Colour panel     { 0xf0121538 };
    inline const Colour panel2    { 0xff1d2252 };
    inline const Colour line      { 0xff4a52b0 };
    inline const Colour text      { 0xfff4f6ff };
    inline const Colour dim       { 0xffa3abe0 };

    inline const Colour pink      { 0xffff2d95 };
    inline const Colour pinkLight { 0xffff8cc6 };
    inline const Colour blue      { 0xff1a86d9 };
    inline const Colour blueLight { 0xff9cc8f0 };
    inline const Colour red       { 0xffff3b3b };
    inline const Colour orange    { 0xffff9a1f };
    inline const Colour yellow    { 0xffffe14a };
    inline const Colour green     { 0xff2bdc5a };
    inline const Colour cyan      { 0xff35e0ff };
    inline const Colour purple    { 0xffb04dff };

    // legacy names used by the step grid / scopes
    inline const Colour accent    = pink;
    inline const Colour accent2   = purple;
    inline const Colour warn      = cyan;

    inline Colour rainbow (float t);   // 0..1 -> red .. purple
}


namespace theme
{
inline Colour rainbow (float t)
{
    static const Colour stops[] = { red, orange, yellow, green, cyan, blue, purple };
    t = jlimit (0.0f, 1.0f, t) * 6.0f;
    const int i = jmin (5, (int) t);
    return stops[i].interpolatedWith (stops[i + 1], t - (float) i);
}
}


class PsyLookAndFeel : public LookAndFeel_V4
{
public:
    PsyLookAndFeel();

    void drawRotarySlider (Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override;
    void drawLinearSlider (Graphics&, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                           Slider::SliderStyle, Slider&) override;
    void drawButtonBackground (Graphics&, Button&, const Colour&, bool highlighted, bool down) override;
    void drawButtonText (Graphics&, TextButton&, bool highlighted, bool down) override;
    void drawComboBox (Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, ComboBox&) override;
    Font getComboBoxFont (ComboBox&) override;
    Font getTextButtonFont (TextButton&, int buttonHeight) override;
};


    inline Font fnt (float h, bool bold = false)
    {
        return Font (FontOptions (h, bold ? Font::bold : Font::plain));
    }

    inline void styleLabel (Label& l, const String& text, float size = 11.0f, Colour c = theme::dim,
                     Justification j = Justification::centred)
    {
        l.setText (text, dontSendNotification);
        l.setJustificationType (j);
        l.setColour (Label::textColourId, c);
        l.setFont (fnt (size, true));
        l.setMinimumHorizontalScale (0.7f);
    }

    // chunky pixel box: square corners are notched, so it reads as pixel art at any size
    inline void pixelBox (Graphics& g, Rectangle<int> r, Colour fill, Colour border, int px = 2)
    {
        g.setColour (border);
        g.fillRect (r.reduced (px, 0));
        g.fillRect (r.reduced (0, px));
        const auto in = r.reduced (px);
        g.setColour (fill);
        g.fillRect (in.reduced (px, 0));
        g.fillRect (in.reduced (0, px));
    }

    inline void rainbowStripe (Graphics& g, Rectangle<int> r)
    {
        const int n = 7;
        for (int i = 0; i < n; ++i)
        {
            g.setColour (theme::rainbow ((float) i / (float) (n - 1)));
            const int x0 = r.getX() + r.getWidth() * i / n, x1 = r.getX() + r.getWidth() * (i + 1) / n;
            g.fillRect (x0, r.getY(), x1 - x0, r.getHeight());
        }
    }

    inline Colour bmColour (char c)
    {
        switch (c)
        {
            case 'K': return Colour (0xff15152e);
            case 'W': return Colour (0xfff4f8ff);
            case 'L': return Colour (0xffb7d8f5);
            case 'b': return Colour (0xff6fb4ee);
            case 'R': return theme::red;
            case 'O': return theme::orange;
            case 'Y': return theme::yellow;
            case 'G': return theme::green;
            case 'C': return theme::cyan;
            case 'P': return theme::purple;
            case 'M': return theme::pink;
            case 'm': return theme::pinkLight;
            default:  return Colours::transparentBlack;
        }
    }

    inline void drawBitmap (Graphics& g, int x, int y, int scale, std::initializer_list<const char*> rows)
    {
        int ry = 0;
        for (auto* row : rows)
        {
            for (int rx = 0; row[rx] != 0; ++rx)
            {
                if (row[rx] == '.') continue;
                g.setColour (bmColour (row[rx]));
                g.fillRect (x + rx * scale, y + ry * scale, scale, scale);
            }
            ++ry;
        }
    }

    inline void drawPixelPlanet (Graphics& g, int cx, int cy, int radius, int bs, Colour base, Colour ring)
    {
        auto block = [&] (int bx, int by, Colour c) { g.setColour (c); g.fillRect (cx + bx * bs, cy + by * bs, bs, bs); };
        auto ringPass = [&] (bool front)
        {
            for (int k = 0; k < 90; ++k)
            {
                const float a = MathConstants<float>::twoPi * (float) k / 90.0f;
                if ((std::sin (a) > 0.0f) != front) continue;
                const float ex = std::cos (a) * (float) radius * 1.75f, ey = std::sin (a) * (float) radius * 0.38f;
                const float rot = -0.35f;
                const int bx = (int) std::lround (ex * std::cos (rot) - ey * std::sin (rot));
                const int by = (int) std::lround (ex * std::sin (rot) + ey * std::cos (rot));
                block (bx, by, ring);
            }
        };
        ringPass (false);
        for (int by = -radius; by <= radius; ++by)
            for (int bx = -radius; bx <= radius; ++bx)
                if (bx * bx + by * by <= radius * radius + radius / 2)
                {
                    Colour c = base;
                    if (bx + by < -radius * 2 / 3) c = base.brighter (0.5f);
                    else if (bx + by > radius) c = base.darker (0.35f);
                    block (bx, by, c);
                }
        ringPass (true);
    }

    // big pixel logo: 5x7 glyphs, one rainbow colour per row, dark outline
    inline void drawPixelLogo (Graphics& g, int x, int y, int s)
    {
        static const char* P[7] = { "####.", "#...#", "#...#", "####.", "#....", "#....", "#...." };
        static const char* S[7] = { ".###.", "#...#", "#....", ".###.", "....#", "#...#", ".###." };
        static const char* Y[7] = { "#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.." };
        static const char* C[7] = { ".####", "#....", "#....", "#....", "#....", "#....", ".####" };
        static const char* U[7] = { "#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." };
        static const char* T[7] = { "#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.." };
        const char** glyphs[6] = { P, S, Y, C, U, T };

        for (int pass = 0; pass < 2; ++pass)
            for (int gi = 0; gi < 6; ++gi)
                for (int row = 0; row < 7; ++row)
                    for (int col = 0; col < 5; ++col)
                    {
                        if (glyphs[gi][row][col] != '#') continue;
                        const int px = x + (gi * 6 + col) * s, py = y + row * s;
                        if (pass == 0)
                        {
                            g.setColour (Colour (0xff15152e));
                            g.fillRect (px - 2, py - 2, s + 4, s + 4);
                            g.fillRect (px + 2, py + 3, s + 2, s + 2);      // drop shadow
                        }
                        else
                        {
                            g.setColour (theme::rainbow ((float) row / 6.0f));
                            g.fillRect (px, py, s, s);
                        }
                    }
    }

    inline Image makeSunburst (int w, int h)
    {
        Image img (Image::ARGB, jmax (1, w), jmax (1, h), true);
        Graphics g (img);
        const float cx = (float) w * 0.5f, cy = (float) h * 0.48f, R = (float) (w + h);
        const int horizon = (int) ((float) h * 0.58f);

        auto rays = [&] (Rectangle<int> clip, Colour light, Colour dark)
        {
            g.saveState();
            g.reduceClipRegion (clip);
            g.fillAll (light);
            g.setColour (dark);
            const int N = 30;
            for (int i = 0; i < N; i += 2)
            {
                const float a0 = MathConstants<float>::twoPi * (float) i / (float) N + 0.12f;
                const float a1 = MathConstants<float>::twoPi * (float) (i + 1) / (float) N + 0.12f;
                Path p;
                p.addTriangle (cx, cy, cx + R * std::cos (a0), cy + R * std::sin (a0), cx + R * std::cos (a1), cy + R * std::sin (a1));
                g.fillPath (p);
            }
            g.restoreState();
        };
        rays ({ 0, 0, w, horizon }, theme::blueLight, theme::blue);
        rays ({ 0, horizon, w, h - horizon }, theme::pinkLight, theme::pink);

        // soft pixel clouds in the background
        drawBitmap (g, (int) ((float) w * 0.04f), horizon - 70, 5,
                    { "....LLLL........", "..LLWWWWLL.LLL..", ".LWWWWWWWLLWWWL.", "LWWWWWWWWWWWWWWL", "LWWWWWWWWWWWWWWL", ".LLLLLLLLLLLLLL." });
        drawBitmap (g, (int) ((float) w * 0.80f), horizon - 90, 5,
                    { "....LLLL........", "..LLWWWWLL.LLL..", ".LWWWWWWWLLWWWL.", "LWWWWWWWWWWWWWWL", "LWWWWWWWWWWWWWWL", ".LLLLLLLLLLLLLL." });
        return img;
    }

    inline Colour accentOf (const Component& c, Colour fallback)
    {
        const auto v = c.getProperties()["accent"];
        return v.isVoid() ? fallback : Colour ((uint32) (int) v);
    }

    // ------------------------------------------------------------------------------
    class Knob : public Component
    {
    public:
        Knob (APVTS& s, const String& id, const String& title)
        {
            slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (Slider::TextBoxBelow, false, 64, 16);
            addAndMakeVisible (slider);
            styleLabel (label, title);
            addAndMakeVisible (label);
            att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
        }
        void resized() override
        {
            auto r = getLocalBounds();
            label.setBounds (r.removeFromTop (15));
            slider.setTextBoxStyle (Slider::TextBoxBelow, false, jmin (68, getWidth() - 2), 16);
            slider.setBounds (r);
        }
        Slider slider;
        Label label;
    private:
        std::unique_ptr<APVTS::SliderAttachment> att;
    };

    class Choice : public Component
    {
    public:
        Choice (APVTS& s, const String& id, const String& title)
        {
            if (auto* p = dynamic_cast<AudioParameterChoice*> (s.getParameter (id)))
                box.addItemList (p->choices, 1);
            addAndMakeVisible (box);
            styleLabel (label, title);
            addAndMakeVisible (label);
            att = std::make_unique<APVTS::ComboBoxAttachment> (s, id, box);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (4, 0);
            label.setBounds (r.removeFromTop (15));
            box.setBounds (r.withSizeKeepingCentre (r.getWidth(), 28));
        }
        ComboBox box;
        Label label;
    private:
        std::unique_ptr<APVTS::ComboBoxAttachment> att;
    };

    class Toggle : public Component
    {
    public:
        Toggle (APVTS& s, const String& id, const String& title, const String& buttonText, Colour accent = theme::pink)
        {
            button.setButtonText (buttonText);
            button.setClickingTogglesState (true);
            button.getProperties().set ("accent", (int) accent.getARGB());
            addAndMakeVisible (button);
            styleLabel (label, title);
            addAndMakeVisible (label);
            att = std::make_unique<APVTS::ButtonAttachment> (s, id, button);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (4, 0);
            label.setBounds (r.removeFromTop (15));
            button.setBounds (r.withSizeKeepingCentre (jmin (96, r.getWidth()), 30));
        }
        TextButton button;
        Label label;
    private:
        std::unique_ptr<APVTS::ButtonAttachment> att;
    };

    // full-width plain button bound to a bool parameter (latching) ...
    class MiniToggle : public Component
    {
    public:
        MiniToggle (APVTS& s, const String& id, const String& text, Colour accent)
        {
            button.setButtonText (text);
            button.setClickingTogglesState (true);
            button.getProperties().set ("accent", (int) accent.getARGB());
            addAndMakeVisible (button);
            att = std::make_unique<APVTS::ButtonAttachment> (s, id, button);
        }
        void resized() override { button.setBounds (getLocalBounds().reduced (4, 3)); }
        TextButton button;
    private:
        std::unique_ptr<APVTS::ButtonAttachment> att;
    };

    // ... and a momentary one: the parameter is on only while the mouse is held down (or the host / a pad drives it)
    class MiniMomentary : public Component
    {
    public:
        MiniMomentary (APVTS& s, const String& id, const String& text, Colour accent)
            : param (s.getParameter (id))
        {
            button.setButtonText (text);
            button.setClickingTogglesState (false);
            button.getProperties().set ("accent", (int) accent.getARGB());
            addAndMakeVisible (button);
            att = std::make_unique<APVTS::ButtonAttachment> (s, id, button);
            button.onStateChange = [this]
            {
                const bool d = button.isDown();
                if (param == nullptr || d == held) return;
                held = d;
                if (d) param->beginChangeGesture();
                param->setValueNotifyingHost (d ? 1.0f : 0.0f);
                if (! d) param->endChangeGesture();
            };
        }
        void resized() override { button.setBounds (getLocalBounds().reduced (4, 3)); }
        TextButton button;
    private:
        RangedAudioParameter* param = nullptr;
        bool held = false;
        std::unique_ptr<APVTS::ButtonAttachment> att;
    };

    class HSlider : public Component
    {
    public:
        HSlider (APVTS& s, const String& id, const String& title)
        {
            slider.setSliderStyle (Slider::LinearHorizontal);
            slider.setTextBoxStyle (Slider::TextBoxRight, false, 44, 22);
            addAndMakeVisible (slider);
            styleLabel (label, title);
            addAndMakeVisible (label);
            att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (6, 0);
            label.setBounds (r.removeFromTop (15));
            slider.setBounds (r.withSizeKeepingCentre (r.getWidth(), 28));
        }
        Slider slider;
        Label label;
    private:
        std::unique_ptr<APVTS::SliderAttachment> att;
    };

    inline void layoutRow (Rectangle<int> area, const std::vector<Component*>& items)
    {
        if (items.empty()) return;
        const int w = area.getWidth() / (int) items.size();
        for (auto* c : items)
            c->setBounds (area.removeFromLeft (w));
    }

    inline void drawGroup (Graphics& g, Rectangle<int> r, const String& title, Colour accent = theme::pink)
    {
        pixelBox (g, r, theme::panel, theme::line);
        g.setColour (accent);
        g.fillRect (r.getX() + 8, r.getY() + 2, 6, 4);          // small pixel tab
        g.setColour (theme::text);
        g.setFont (fnt (11.0f, true));
        g.drawText (title, r.getX() + 20, r.getY() + 3, 400, 16, Justification::centredLeft);
    }


inline PsyLookAndFeel::PsyLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, theme::bg);
    setColour (Slider::thumbColourId, theme::text);
    setColour (Slider::textBoxTextColourId, theme::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, theme::pink.withAlpha (0.4f));
    setColour (Label::textColourId, theme::text);
    setColour (ComboBox::backgroundColourId, theme::panel2);
    setColour (ComboBox::textColourId, theme::text);
    setColour (ComboBox::outlineColourId, theme::line);
    setColour (ComboBox::arrowColourId, theme::text);
    setColour (PopupMenu::backgroundColourId, theme::panel2);
    setColour (PopupMenu::textColourId, theme::text);
    setColour (PopupMenu::highlightedBackgroundColourId, theme::pink);
    setColour (PopupMenu::highlightedTextColourId, theme::bg);
    setColour (TextButton::buttonColourId, theme::panel2);
    setColour (TextButton::buttonOnColourId, theme::pink);
    setColour (TextButton::textColourOffId, theme::text);
    setColour (TextButton::textColourOnId, theme::bg);
}

inline Font PsyLookAndFeel::getComboBoxFont (ComboBox&) { return fnt (12.5f, true); }
inline Font PsyLookAndFeel::getTextButtonFont (TextButton& b, int h)
{
    return fnt (b.getProperties()["tab"].isVoid() ? 12.5f : jmin (14.0f, (float) h * 0.5f), true);
}

inline void PsyLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float d = jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float r = d * 0.5f;
    const float bs = jmax (3.0f, std::floor (r * 0.17f));
    const int N = 15;

    const float range = (float) (s.getMaximum() - s.getMinimum());
    const float zero = range > 0.0f ? (float) ((0.0 - s.getMinimum()) / range) : 0.0f;
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float lo = bipolar ? jmin (pos, zero) : 0.0f, hi = bipolar ? jmax (pos, zero) : pos;
    const float tol = 0.5f / (float) (N - 1);

    for (int i = 0; i < N; ++i)
    {
        const float t = (float) i / (float) (N - 1);
        const float ang = a0 + t * (a1 - a0);
        const float px = c.x + std::sin (ang) * (r - bs * 0.5f), py = c.y - std::cos (ang) * (r - bs * 0.5f);
        const bool lit = (hi - lo) > 0.01f && (t + tol > lo) && (t - tol < hi);
        g.setColour (lit ? theme::rainbow (t) : Colour (0xff2b3070));
        g.fillRect (Rectangle<float> (px - bs * 0.5f, py - bs * 0.5f, bs, bs).toNearestInt());
    }

    const float capR = r - bs * 1.7f;
    g.setColour (Colour (0xff15152e));
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (theme::line);
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 2.0f);

    const float ang = a0 + pos * (a1 - a0);
    for (int k = 1; k <= 3; ++k)
    {
        const float dist = capR * (0.18f + 0.26f * (float) k);
        const float ps = jmax (2.0f, bs * 0.7f);
        g.setColour (k == 3 ? theme::pink : theme::text);
        g.fillRect (Rectangle<float> (c.x + std::sin (ang) * dist - ps * 0.5f, c.y - std::cos (ang) * dist - ps * 0.5f, ps, ps).toNearestInt());
    }
}

inline void PsyLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos, float, float,
                                       Slider::SliderStyle, Slider&)
{
    const int cy = y + h / 2;
    const auto track = Rectangle<int> (x, cy - 4, w, 8);
    pixelBox (g, track, Colour (0xff2b3070), theme::line, 1);
    const auto filled = Rectangle<int> (x + 2, cy - 2, jmax (0, (int) sliderPos - x - 2), 4);
    for (int px = filled.getX(); px < filled.getRight(); px += 6)
    {
        g.setColour (theme::rainbow ((float) (px - x) / (float) jmax (1, w)));
        g.fillRect (px, filled.getY(), jmin (5, filled.getRight() - px), filled.getHeight());
    }
    const auto thumb = Rectangle<int> ((int) sliderPos - 6, cy - 9, 12, 18);
    pixelBox (g, thumb, theme::text, theme::bg, 2);
}

inline void PsyLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds();
    const bool on = b.getToggleState();
    const bool tab = ! b.getProperties()["tab"].isVoid();
    const Colour acc = accentOf (b, theme::pink);
    Colour fill = on ? acc : theme::panel2;
    if (! on && highlighted) fill = fill.brighter (0.15f);
    if (down) fill = fill.darker (0.2f);
    pixelBox (g, r, fill, on ? theme::bg : (highlighted ? theme::dim : theme::line), 2);
    if (tab && on)
        rainbowStripe (g, Rectangle<int> (r.getX() + 4, r.getBottom() - 6, r.getWidth() - 8, 3));
}

inline void PsyLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool down)
{
    if (b.getProperties()["onoff"].isVoid())
    {
        LookAndFeel_V4::drawButtonText (g, b, highlighted, down);
        return;
    }
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? theme::bg : theme::dim);
    g.drawText (b.getToggleState() ? "ON" : "OFF", b.getLocalBounds(), Justification::centred);
}

inline void PsyLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    pixelBox (g, { 0, 0, w, h }, theme::panel2, theme::line, 2);
    g.setColour (theme::pink);
    const int ax = w - 16, ay = h / 2 - 2;
    g.fillRect (ax, ay, 9, 2);
    g.fillRect (ax + 2, ay + 2, 5, 2);
    g.fillRect (ax + 4, ay + 4, 1, 2);
}


} // namespace psyui
