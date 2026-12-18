#include "DriveEditor.h"

using namespace juce;
using namespace psyui;

namespace
{
    const Colour kBandCol[psydrive::kBands] = { theme::pink, theme::orange, theme::cyan, theme::purple };
    const char* kBandName[psydrive::kBands] = { "SUB / LOW", "LOW-MID", "MID", "HIGH" };

    void effFreqs (const PsyDriveProcessor& p, float f[3])
    {
        f[0] = p.get ("xo1");
        f[1] = jmax (p.get ("xo2"), f[0] * 1.2f);
        f[2] = jmax (p.get ("xo3"), f[1] * 1.2f);
    }

    String hz (float f) { return f >= 1000.0f ? String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : String ((int) std::lround (f)) + " Hz"; }

    // 5x7 pixel logo "PSYDRIVE": one rainbow colour per row, dark outline and drop shadow
    void drawLogo (Graphics& g, int x, int y, int s)
    {
        static const char* P[7] = { "####.", "#...#", "#...#", "####.", "#....", "#....", "#...." };
        static const char* S[7] = { ".###.", "#...#", "#....", ".###.", "....#", "#...#", ".###." };
        static const char* Y[7] = { "#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.." };
        static const char* D[7] = { "####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####." };
        static const char* R[7] = { "####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#" };
        static const char* I[7] = { "#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####" };
        static const char* V[7] = { "#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.." };
        static const char* E[7] = { "#####", "#....", "#....", "####.", "#....", "#....", "#####" };
        const char** glyphs[8] = { P, S, Y, D, R, I, V, E };
        for (int pass = 0; pass < 2; ++pass)
            for (int gi = 0; gi < 8; ++gi)
                for (int row = 0; row < 7; ++row)
                    for (int col = 0; col < 5; ++col)
                    {
                        if (glyphs[gi][row][col] != '#') continue;
                        const int px = x + (gi * 6 + col) * s, py = y + row * s;
                        if (pass == 0)
                        {
                            g.setColour (Colour (0xff15152e));
                            g.fillRect (px - 2, py - 2, s + 4, s + 4);
                            g.fillRect (px + 2, py + 3, s + 2, s + 2);
                        }
                        else
                        {
                            g.setColour (theme::rainbow ((float) row / 6.0f));
                            g.fillRect (px, py, s, s);
                        }
                    }
    }

    // ------------------------------------------------------------------------------------------
    //  band display: coloured regions per band, level blocks, draggable crossover handles
    // ------------------------------------------------------------------------------------------
    class BandDisplay : public Component, private Timer
    {
    public:
        explicit BandDisplay (PsyDriveProcessor& p) : proc (p) { startTimerHz (30); }

        void paint (Graphics& g) override
        {
            pixelBox (g, getLocalBounds(), theme::panel, theme::line);
            const auto in = inner();
            float f[3]; effFreqs (proc, f);
            const float edges[5] = { 20.0f, f[0], f[1], f[2], 20000.0f };

            bool anySolo = false;
            for (int k = 0; k < psydrive::kBands; ++k) anySolo = anySolo || proc.get ("b" + String (k + 1) + "solo") > 0.5f;

            for (int k = 0; k < psydrive::kBands; ++k)
            {
                const String id = "b" + String (k + 1);
                const bool on = proc.get (id + "on") > 0.5f, mute = proc.get (id + "mute") > 0.5f, solo = proc.get (id + "solo") > 0.5f;
                const bool audible = ! mute && (! anySolo || solo);
                const int x0 = xOf (edges[k]), x1 = xOf (edges[k + 1]);
                const auto reg = Rectangle<int> (x0, in.getY(), x1 - x0, in.getHeight());
                const Colour col = kBandCol[k];

                g.setColour (col.withAlpha (audible ? (on ? 0.20f : 0.10f) : 0.04f));
                g.fillRect (reg);

                // level blocks (post band processing)
                const float pk = proc.uiBand[k].load();
                const float db = 20.0f * std::log10 (pk + 1.0e-6f);
                const float v = jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);
                const int rows = jmax (1, (in.getHeight() - 58) / 10);       // the top strip is kept free for the band label
                const int lit = (int) std::lround (v * (float) rows);
                for (int cx = x0 + 4; cx + 10 <= x1 - 3; cx += 13)
                    for (int b = 0; b < lit; ++b)
                    {
                        g.setColour ((b >= rows - 2 ? theme::red : (b >= rows - 4 ? theme::yellow : col)).withAlpha (audible ? 0.95f : 0.25f));
                        g.fillRect (cx, in.getBottom() - (b + 1) * 10 + 1, 10, 8);
                    }

                g.setColour (audible ? theme::text : theme::dim);
                g.setFont (fnt (12.0f, true));
                const String style = psydrive::styleName ((int) proc.get (id + "style"));
                const String label = reg.getWidth() > 190 ? "BAND " + String (k + 1) + "  " + style : "B" + String (k + 1);
                g.drawText (label, reg.getX() + 8, reg.getY() + 22, reg.getWidth() - 12, 16, Justification::centredLeft);
                if (reg.getWidth() > 130)
                {
                    g.setColour (col);
                    g.setFont (fnt (11.0f, true));
                    g.drawText (String (proc.get (id + "drive"), 1) + " dB drive", reg.getX() + 8, reg.getY() + 38, reg.getWidth() - 12, 14, Justification::centredLeft);
                }
            }

            // frequency grid
            g.setFont (fnt (10.0f, true));
            for (float gf : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            {
                const int x = xOf (gf);
                g.setColour (theme::dim.withAlpha (0.35f));
                g.fillRect (x, in.getBottom() + 1, 1, 5);
                g.setColour (theme::dim);
                g.drawText (hz (gf), x - 30, in.getBottom() + 5, 60, 12, Justification::centred);
            }

            // crossover handles
            for (int k = 0; k < 3; ++k)
            {
                const int x = xOf (f[k]);
                const bool hot = (k == dragging) || (k == hover);
                g.setColour (hot ? Colours::white : theme::text.withAlpha (0.85f));
                g.fillRect (x - 1, in.getY(), 3, in.getHeight());
                const auto flag = Rectangle<int> (x - 31, in.getY() + 2, 62, 17);
                pixelBox (g, flag, hot ? theme::pink : theme::panel2, theme::bg, 2);
                g.setColour (hot ? theme::bg : theme::text);
                g.setFont (fnt (11.0f, true));
                g.drawText (hz (f[k]), flag, Justification::centred);
            }
        }

        void mouseMove (const MouseEvent& e) override
        {
            const int h = handleAt (e.x);
            if (h != hover) { hover = h; repaint(); }
            setMouseCursor (h >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
        }
        void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const MouseEvent& e) override
        {
            dragging = handleAt (e.x);
            if (dragging >= 0) if (auto* p = proc.apvts.getParameter ("xo" + String (dragging + 1))) p->beginChangeGesture();
        }
        void mouseDrag (const MouseEvent& e) override
        {
            if (dragging < 0) return;
            const auto in = inner();
            float f = 20.0f * std::pow (1000.0f, jlimit (0.0f, 1.0f, (float) (e.x - in.getX()) / (float) in.getWidth()));
            float cur[3]; effFreqs (proc, cur);
            if (dragging > 0) f = jmax (f, cur[dragging - 1] * 1.2f);
            if (dragging < 2) f = jmin (f, cur[dragging + 1] / 1.2f);
            if (auto* p = proc.apvts.getParameter ("xo" + String (dragging + 1)))
                p->setValueNotifyingHost (p->convertTo0to1 (f));
        }
        void mouseUp (const MouseEvent&) override
        {
            if (dragging >= 0) if (auto* p = proc.apvts.getParameter ("xo" + String (dragging + 1))) p->endChangeGesture();
            dragging = -1;
        }

    private:
        Rectangle<int> inner() const { return getLocalBounds().reduced (12, 8).withTrimmedBottom (18); }
        int xOf (float f) const
        {
            const auto in = inner();
            return in.getX() + (int) std::lround (std::log (jmax (20.0f, f) / 20.0f) / std::log (1000.0f) * (float) in.getWidth());
        }
        int handleAt (int x) const
        {
            float f[3]; effFreqs (proc, f);
            int best = -1, bd = 14;
            for (int k = 0; k < 3; ++k) { const int d = std::abs (x - xOf (f[k])); if (d < bd) { bd = d; best = k; } }
            return best;
        }
        void timerCallback() override { repaint(); }

        PsyDriveProcessor& proc;
        int dragging = -1, hover = -1;
    };

    // transfer curve of one band (shape + drive + bias), drawn as pixel dots
    class CurveView : public Component, private Timer
    {
    public:
        CurveView (PsyDriveProcessor& p, int band) : proc (p), k (band) { startTimerHz (15); }
        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds();
            pixelBox (g, r, Colour (0xff0b0d26), theme::line, 2);
            const auto in = r.reduced (6);
            g.setColour (theme::dim.withAlpha (0.25f));
            g.fillRect (in.getX(), in.getCentreY(), in.getWidth(), 1);
            g.fillRect (in.getCentreX(), in.getY(), 1, in.getHeight());
            const String id = "b" + String (k + 1);
            const int style = (int) proc.get (id + "style");
            const float drive = proc.get (id + "drive"), bias = proc.get (id + "bias") * 0.01f;
            const bool on = proc.get (id + "on") > 0.5f;
            for (int px = 0; px < in.getWidth(); px += 2)
            {
                const float x = -1.0f + 2.0f * (float) px / (float) (in.getWidth() - 1);
                g.setColour (theme::dim.withAlpha (0.30f));
                g.fillRect (in.getX() + px, in.getCentreY() - (int) std::lround (x * (float) in.getHeight() * 0.5f), 2, 2);
                const float y = jlimit (-1.0f, 1.0f, psydrive::transfer (style, x, drive, bias));
                g.setColour (on ? kBandCol[k] : theme::dim);
                g.fillRect (in.getX() + px, in.getCentreY() - (int) std::lround (y * (float) in.getHeight() * 0.5f) - 1, 3, 3);
            }
        }
    private:
        void timerCallback() override { repaint(); }
        PsyDriveProcessor& proc;
        int k;
    };

    class BandCard : public Component, private Timer
    {
    public:
        BandCard (PsyDriveProcessor& p, int band)
            : proc (p), k (band), col (kBandCol[band]), id ("b" + String (band + 1)),
              on (p.apvts, id + "on", "ACTIVE", col), mute (p.apvts, id + "mute", "MUTE", theme::red), solo (p.apvts, id + "solo", "SOLO", theme::yellow),
              style (p.apvts, id + "style", "STYLE"), curve (p, band),
              drive (p.apvts, id + "drive", "DRIVE dB"), level (p.apvts, id + "level", "LEVEL dB"), mix (p.apvts, id + "mix", "MIX %"),
              bias (p.apvts, id + "bias", "BIAS %"), dyn (p.apvts, id + "dyn", "DYNAMICS %"), width (p.apvts, id + "width", "WIDTH %")
        {
            for (auto* c : std::initializer_list<Component*> { &on, &mute, &solo, &style, &curve, &drive, &level, &mix, &bias, &dyn, &width })
                addAndMakeVisible (c);
            startTimerHz (8);
        }

        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds();
            pixelBox (g, r, theme::panel, col);
            g.setColour (col);
            g.fillRect (r.getX() + 4, r.getY() + 4, r.getWidth() - 8, 4);
            g.setColour (theme::text);
            g.setFont (fnt (13.0f, true));
            g.drawText ("BAND " + String (k + 1) + "  " + kBandName[k], r.getX() + 12, r.getY() + 10, r.getWidth() - 20, 20, Justification::centredLeft);
            float f[3]; effFreqs (proc, f);
            const float lo = k == 0 ? 20.0f : f[k - 1], hi = k == 3 ? 20000.0f : f[k];
            g.setColour (theme::dim);
            g.setFont (fnt (11.0f, true));
            g.drawText (hz (lo) + " - " + hz (hi), r.getX() + 12, r.getY() + 10, r.getWidth() - 24, 20, Justification::centredRight);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (8, 6);
            r.removeFromTop (30);
            auto row = r.removeFromTop (34);
            on.setBounds (row.removeFromLeft (row.getWidth() / 3));
            mute.setBounds (row.removeFromLeft (row.getWidth() / 2));
            solo.setBounds (row);
            style.setBounds (r.removeFromTop (52));
            curve.setBounds (r.removeFromTop (78).reduced (22, 3));
            const int kh = r.getHeight() / 2;
            layoutRow (r.removeFromTop (kh), { &drive, &level, &mix });
            layoutRow (r, { &bias, &dyn, &width });
        }
    private:
        void timerCallback() override { repaint (getLocalBounds().removeFromTop (34)); }

        PsyDriveProcessor& proc;
        int k; Colour col; String id;
        MiniToggle on, mute, solo;
        Choice style;
        CurveView curve;
        Knob drive, level, mix, bias, dyn, width;
    };

    class GlobalBar : public Component
    {
    public:
        explicit GlobalBar (PsyDriveProcessor& p)
            : inK (p.apvts, "inDb", "INPUT dB"), outK (p.apvts, "outDb", "OUTPUT dB"), mixK (p.apvts, "mix", "DRY / WET %"),
              x1 (p.apvts, "xo1", "XOVER 1 Hz"), x2 (p.apvts, "xo2", "XOVER 2 Hz"), x3 (p.apvts, "xo3", "XOVER 3 Hz"),
              os (p.apvts, "os", "OVERSAMPLING"), safety (p.apvts, "safety", "OUTPUT", "SAFETY CLIP", theme::green)
        {
            for (auto* c : std::initializer_list<Component*> { &inK, &x1, &x2, &x3, &os, &safety, &mixK, &outK })
                addAndMakeVisible (c);
        }
        void paint (Graphics& g) override { drawGroup (g, getLocalBounds(), "GLOBAL", theme::green); }
        void resized() override
        {
            layoutRow (getLocalBounds().reduced (10, 4).withTrimmedTop (18), { &inK, &x1, &x2, &x3, &os, &safety, &mixK, &outK });
        }
    private:
        Knob inK, outK, mixK, x1, x2, x3;
        Choice os;
        Toggle safety;
    };
}

// =====================================================================================
PsyDriveEditor::PsyDriveEditor (PsyDriveProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    display = std::make_unique<BandDisplay> (p);
    global = std::make_unique<GlobalBar> (p);
    addAndMakeVisible (*display);
    addAndMakeVisible (*global);
    for (int k = 0; k < psydrive::kBands; ++k)
    {
        auto* c = new BandCard (p, k);
        cards.add (c);
        addAndMakeVisible (c);
    }
    setSize (1100, 850);
}

PsyDriveEditor::~PsyDriveEditor() { setLookAndFeel (nullptr); }

void PsyDriveEditor::paint (Graphics& g)
{
    if (background.isNull() || background.getWidth() != getWidth() || background.getHeight() != getHeight())
        background = makeSunburst (getWidth(), getHeight());
    g.drawImageAt (background, 0, 0);

    drawLogo (g, 24, 16, 5);
    const String tag = "MULTIBAND DISTORTION / SATURATION FOR PSYTRANCE BASS   v0.1";
    g.setColour (Colour (0xff15152e));
    g.setFont (fnt (11.5f, true));
    g.drawText (tag, 25, 63, 560, 18, Justification::centredLeft);
    g.setColour (Colours::white);
    g.drawText (tag, 24, 62, 560, 18, Justification::centredLeft);

    drawPixelPlanet (g, getWidth() - 150, 36, 7, 4, theme::pinkLight, theme::cyan);
    drawPixelPlanet (g, getWidth() - 232, 22, 3, 4, theme::purple.brighter (0.4f), theme::yellow);
    drawBitmap (g, 640, 14, 5, { ".....KKKKKK.....", "....KbbbbbbK....", "..KKKKKKKKKKKK..", ".KRKYKGKCKPKRKYK", "KKKKKKKKKKKKKKKK" });
    g.setColour (theme::green.withAlpha (0.8f));
    g.fillRect (640 + 40, 14 + 25, 6, 18);
    drawBitmap (g, 430, 10, 4, { "....LLLL........", "..LLWWWWLL.LLL..", ".LWWWWWWWLLWWWL.", "LWWWWWWWWWWWWWWL", "LWWWWWWWWWWWWWWL", ".LLLLLLLLLLLLLL." });

    const int lat = psydrive::latencyFor ((int) proc.get ("os"));
    const auto pill = Rectangle<int> (getWidth() - 200, 78, 180, 22);
    pixelBox (g, pill, theme::panel, theme::bg, 2);
    g.setColour (theme::dim);
    g.setFont (fnt (11.5f, true));
    g.drawText ("LATENCY " + String (lat) + " SMP", pill, Justification::centred);

    drawBitmap (g, 14, getHeight() - 20, 2, { ".KK..KK.", "KMMKKMMK", "KMMMMMMK", "KMMMMMMK", ".KMMMMK.", "..KMMK..", "...KK..." });
    drawBitmap (g, getWidth() - 30, getHeight() - 22, 2, { ".KKKKKK.", "KWWWWWWK", "KWKWWKWK", "KWKWWKWK", "KWWWWWWK", ".KWKKWK.", ".KWWWWK.", "..KKKK.." });
}

void PsyDriveEditor::resized()
{
    background = Image();
    auto a = getLocalBounds().reduced (14, 0);
    a.removeFromTop (106);
    a.removeFromBottom (22);
    display->setBounds (a.removeFromTop (218));
    a.removeFromTop (8);
    auto bottom = a.removeFromBottom (120);
    a.removeFromBottom (8);
    const int gap = 8, w = (a.getWidth() - 3 * gap) / 4;
    for (int i = 0; i < cards.size(); ++i)
        cards[i]->setBounds (a.getX() + i * (w + gap), a.getY(), w, a.getHeight());
    global->setBounds (bottom);
}
