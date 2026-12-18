#pragma once
// PsyDrive DSP: 4-band phase-aligned (Linkwitz-Riley 24 dB/oct) multiband distortion with
// 13 saturation styles, per-band drive / level / mix / bias / dynamics / width and 1x/2x/4x oversampling.
// Header only, no JUCE dependency (unit tested on its own).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace psydrive
{
constexpr int kBands = 4;
constexpr double kPi = 3.14159265358979323846;

// ----------------------------------------------------------------------------- styles
enum Style
{
    StyleCleanTube = 0, StyleWarmTube, StyleSmoothTape, StyleSoftClip, StyleHeavy, StyleHardClip,
    StyleDiode, StyleFuzz, StyleRectify, StyleFoldback, StyleSineFold, StyleBitcrush, StyleSubHarmonics,
    kNumStyles
};

inline const char* styleName (int s)
{
    static const char* n[kNumStyles] = { "Clean Tube", "Warm Tube", "Smooth Tape", "Soft Clip", "Heavy", "Hard Clip",
                                         "Diode", "Fuzz", "Rectify", "Foldback", "Sine Fold", "Bitcrush", "Sub Harmonics" };
    return n[std::max (0, std::min (kNumStyles - 1, s))];
}

inline float shape (int style, float x)
{
    x = std::max (-1000.0f, std::min (1000.0f, x));
    switch (style)
    {
        case StyleCleanTube:   { const float a = std::tanh (x); return a + 0.10f * a * a; }
        case StyleWarmTube:    { return std::tanh (x + 0.30f) - std::tanh (0.30f); }
        case StyleSmoothTape:  { return (2.0f / (float) kPi) * std::atan (x * 1.4f); }
        case StyleSoftClip:    { const float c = std::max (-1.0f, std::min (1.0f, x)); return 1.5f * c - 0.5f * c * c * c; }
        case StyleHeavy:       { return std::tanh (3.0f * x); }
        case StyleHardClip:    { return std::max (-1.0f, std::min (1.0f, x)); }
        case StyleDiode:       { return x >= 0.0f ? 1.0f - std::exp (-x) : -0.6f * (1.0f - std::exp (1.8f * x)); }
        case StyleFuzz:        { return std::tanh (4.0f * x + 0.45f) - std::tanh (0.45f); }
        case StyleRectify:     { return 0.7f * std::tanh (std::fabs (x)) + 0.3f * std::tanh (x); }
        case StyleFoldback:
        {
            if (std::fabs (x) <= 1.0f) return x;
            float p = std::fmod (x + 1.0f, 4.0f);
            if (p < 0.0f) p += 4.0f;
            return 1.0f - std::fabs (p - 2.0f);
        }
        case StyleSineFold:    { return std::sin (1.5707963f * x); }
        case StyleBitcrush:    { return std::round (std::tanh (x) * 24.0f) / 24.0f; }
        case StyleSubHarmonics:
        {
            const float t = std::tanh (x);
            return 0.6f * t + 0.25f * (2.0f * t * t - 1.0f) + 0.35f * (4.0f * t * t * t - 3.0f * t);
        }
        default: return x;
    }
}

// the curve a band applies, including bias and the output compensation (used by the UI preview too)
inline float driveComp (float gain) { return 1.0f / std::pow (std::max (1.0f, gain), 0.35f); }
inline float transfer (int style, float x, float driveDb, float bias)
{
    const float g = std::pow (10.0f, driveDb / 20.0f);
    const float bo = bias * 1.5f;
    return (shape (style, g * x + bo) - shape (style, bo)) * driveComp (g);
}

inline float safeClip (float x)
{
    const float T = 0.85f, a = std::fabs (x);
    if (a <= T) return x;
    const float r = T + (1.0f - T) * std::tanh ((a - T) / (1.0f - T));
    return x < 0.0f ? -r : r;
}

// ----------------------------------------------------------------------------- parameters
struct BandParams
{
    bool  on = true, mute = false, solo = false;
    int   style = 0;
    float driveDb = 12.0f, levelDb = 0.0f, mix = 1.0f;
    float bias = 0.0f;       // -1..1
    float dyn = 0.0f;        // -1..1
    float width = 1.0f;      // 0..2
};

struct Params
{
    float inDb = 0.0f, outDb = 0.0f, mix = 1.0f;
    float xo[3] = { 110.0f, 500.0f, 3500.0f };
    int   os = 1;            // 0 = off, 1 = 2x, 2 = 4x
    bool  safety = true;
    BandParams b[kBands];
};

inline int latencyFor (int os) { return os <= 0 ? 0 : (os == 1 ? 24 : 36); }

// ----------------------------------------------------------------------------- building blocks
struct Smooth
{
    float v = 0.0f, c = 0.003f; bool init = false;
    void snap (float t) { v = t; init = true; }
    float tick (float t) { if (! init) { v = t; init = true; } v += (t - v) * c; return v; }
};

struct SvfCoef { float a1 = 0, a2 = 0, a3 = 0; };
inline SvfCoef makeSvf (double fc, double sr)
{
    fc = std::max (10.0, std::min (fc, sr * 0.45));
    const float g = (float) std::tan (kPi * fc / sr), k = 1.41421356f;
    SvfCoef c; c.a1 = 1.0f / (1.0f + g * (g + k)); c.a2 = g * c.a1; c.a3 = g * c.a2;
    return c;
}
struct Svf
{
    float ic1 = 0, ic2 = 0;
    inline void run (float x, const SvfCoef& c, float& lp, float& hp)
    {
        const float v3 = x - ic2, v1 = c.a1 * ic1 + c.a2 * v3, v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; hp = x - 1.41421356f * v1 - v2;
    }
};
// Linkwitz-Riley 4th order split: lo + hi is an all-pass of the input
struct LR4
{
    Svf a, b, c;
    inline void split (float x, const SvfCoef& k, float& lo, float& hi)
    {
        float lp1, hp1, lp2, hp2, t;
        a.run (x, k, lp1, hp1);
        b.run (lp1, k, lp2, t);
        c.run (hp1, k, t, hp2);
        lo = lp2; hi = hp2;
    }
    inline float allpass (float x, const SvfCoef& k) { float lo, hi; split (x, k, lo, hi); return lo + hi; }
};

// half-band FIR (49 taps, Kaiser) shared by all oversampling stages
struct HalfBand
{
    float h[49], g[24], c;
    HalfBand()
    {
        auto i0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
        const double beta = 8.0; double sum = 0;
        double hd[49];
        for (int k = 0; k < 49; ++k)
        {
            const int m = k - 24;
            const double ideal = m == 0 ? 0.5 : std::sin (kPi * m / 2.0) / (kPi * m);
            const double r = (double) m / 24.0;
            hd[k] = ideal * i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0 (beta);
            sum += hd[k];
        }
        for (int k = 0; k < 49; ++k) h[k] = (float) (hd[k] / sum);
        c = h[24];
        for (int j = 0; j < 24; ++j) g[j] = 2.0f * h[2 * j + 1];
    }
};
inline const HalfBand& halfBand() { static const HalfBand t; return t; }

struct Up2
{
    float x[24] = {}; int p = 0;
    inline void tick (float in, float& y0, float& y1)
    {
        const auto& H = halfBand();
        p = (p + 23) % 24; x[p] = in;
        y0 = x[(p + 12) % 24];
        float s = 0;
        for (int j = 0; j < 12; ++j) s += H.g[j] * (x[(p + j) % 24] + x[(p + 23 - j) % 24]);
        y1 = s;
    }
};
struct Dn2
{
    float v[50] = {}; int p = 0;
    inline void push (float s) { p = (p + 49) % 50; v[p] = s; }
    inline float at (int k) const { return v[(p + k) % 50]; }
    inline float tick (float a, float b)
    {
        const auto& H = halfBand();
        push (a); push (b);
        float s = H.c * at (25);
        for (int j = 0; j < 12; ++j) s += H.h[2 * j + 1] * (at (2 * j + 2) + at (48 - 2 * j));
        return s;
    }
};

// ----------------------------------------------------------------------------- engine
class DriveEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void reset()
    {
        for (auto& c : xo) c = Xover();
        for (auto& b : band) b = Band();
        for (auto& d : dryDel) for (auto& v : d) v = 0;
        dryPos = 0;
        for (auto& s : sIn) s = Smooth();
        sOut = sMix = Smooth();
        for (int k = 0; k < 3; ++k) fSm[k] = Smooth();
        counter = 0;
    }

    int latency() const { return latencyFor (os); }
    float bandPeak (int k) const { return peak[k]; }

    void process (float* L, float* R, int n, const Params& p)
    {
        if (p.os != os) { os = p.os; const double s = sr; for (auto& b : band) b = Band(); prepare (s); }

        const bool anySolo = p.b[0].solo || p.b[1].solo || p.b[2].solo || p.b[3].solo;
        const int lat = latencyFor (os);
        const float aAtt = 1.0f - std::exp (-1.0f / (0.004f * (float) sr)), aRel = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
        SvfCoef C[3];

        for (int i = 0; i < n; ++i, ++counter)
        {
            // keep the crossover coefficients fresh (smoothed frequency, ordered)
            if ((counter & 15u) == 0)
            {
                float f[3];
                for (int k = 0; k < 3; ++k) f[k] = fSm[k].tick (p.xo[k]);
                f[1] = std::max (f[1], f[0] * 1.2f);
                f[2] = std::max (f[2], f[1] * 1.2f);
                for (int k = 0; k < 3; ++k) coef[k] = makeSvf (f[k], sr);
            }
            for (int k = 0; k < 3; ++k) C[k] = coef[k];

            const float raw[2] = { L[i], R[i] };
            const float inG = std::pow (10.0f, sIn[0].tick (p.inDb) / 20.0f);
            const float outG = std::pow (10.0f, sOut.tick (p.outDb) / 20.0f);
            const float gm = sMix.tick (p.mix);

            // delayed dry for the global mix
            for (int c = 0; c < 2; ++c) dryDel[c][(size_t) dryPos] = raw[c];
            float dry[2];
            for (int c = 0; c < 2; ++c) dry[c] = dryDel[c][(size_t) ((dryPos - lat + 128) & 127)];
            dryPos = (dryPos + 1) & 127;

            float bandIn[kBands][2];
            for (int c = 0; c < 2; ++c)
            {
                const float x = raw[c] * inG;
                auto& X = xo[c];
                float lo, hi, b0, b1, b2, b3;
                X.s2.split (x, C[1], lo, hi);
                X.s1.split (lo, C[0], b0, b1);
                X.s3.split (hi, C[2], b2, b3);
                bandIn[0][c] = X.ap3a.allpass (b0, C[2]);
                bandIn[1][c] = X.ap3b.allpass (b1, C[2]);
                bandIn[2][c] = X.ap1a.allpass (b2, C[0]);
                bandIn[3][c] = X.ap1b.allpass (b3, C[0]);
            }

            float sum[2] = { 0, 0 };
            for (int k = 0; k < kBands; ++k)
            {
                auto& B = band[k];
                const auto& P = p.b[k];
                const float in0 = bandIn[k][0], in1 = bandIn[k][1];

                // envelope for the dynamics control (every sample, cheap)
                const float lvl = std::max (std::fabs (in0), std::fabs (in1));
                B.env += (lvl - B.env) * (lvl > B.env ? aAtt : aRel);
                if ((counter & 7u) == 0 || ! B.init)
                {
                    const float db = 20.0f * std::log10 (B.env + 1e-5f);
                    const float norm = std::max (-1.0f, std::min (1.0f, (db + 24.0f) / 24.0f));
                    const float dd = std::max (0.0f, std::min (60.0f, B.driveSm + P.dyn * norm * 12.0f));
                    B.gTarget = std::pow (10.0f, dd / 20.0f);
                }
                B.driveSm = B.sDrive.tick (P.driveDb);
                if (! B.init) { B.g = B.gTarget; B.init = true; }
                B.g += (B.gTarget - B.g) * 0.1f;
                if (B.g <= 0.0f) B.g = 1.0f;
                const float bo = B.sBias.tick (P.bias) * 1.5f;
                const float stat = shape (P.style, bo);
                const float comp = driveComp (B.g);

                auto dist = [&] (float v) { return (shape (P.style, B.g * v + bo) - stat) * comp; };

                float wet[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float v = c == 0 ? in0 : in1;
                    auto& Q = B.ch[c];
                    float y;
                    if (os == 0) y = dist (v);
                    else if (os == 1)
                    {
                        float a, b;
                        Q.u1.tick (v, a, b);
                        y = Q.d1.tick (dist (a), dist (b));
                    }
                    else
                    {
                        float a, b, a0, a1, b0, b1;
                        Q.u1.tick (v, a, b);
                        Q.u2.tick (a, a0, a1);
                        Q.u2.tick (b, b0, b1);
                        const float d0 = Q.d2.tick (dist (a0), dist (a1));
                        const float d1 = Q.d2.tick (dist (b0), dist (b1));
                        y = Q.d1.tick (d0, d1);
                    }
                    // remove the DC the shaper may add (wet only)
                    const float hp = y - Q.dcX + 0.9996f * Q.dcY;
                    Q.dcX = y; Q.dcY = hp;
                    wet[c] = hp;
                    Q.del[(size_t) B.delPos] = v;
                }
                float dd2[2];
                for (int c = 0; c < 2; ++c) dd2[c] = B.ch[c].del[(size_t) ((B.delPos - lat + 128) & 127)];
                B.delPos = (B.delPos + 1) & 127;

                // width (mid/side) on the wet signal
                const float w = B.sWidth.tick (P.width);
                {
                    const float m = 0.5f * (wet[0] + wet[1]), s = 0.5f * (wet[0] - wet[1]) * w;
                    wet[0] = m + s; wet[1] = m - s;
                }
                const float mix = B.sMix.tick (P.on ? P.mix : 0.0f);
                const bool audible = ! P.mute && (! anySolo || P.solo);
                const float lev = B.sLevel.tick (audible ? std::pow (10.0f, P.levelDb / 20.0f) : 0.0f);
                for (int c = 0; c < 2; ++c)
                {
                    const float o = (dd2[c] * (1.0f - mix) + wet[c] * mix) * lev;
                    sum[c] += o;
                    peak[k] = std::max (std::fabs (o), peak[k] * 0.99985f);
                }
            }

            for (int c = 0; c < 2; ++c)
            {
                float y = sum[c] * outG;
                if (p.safety) y = safeClip (y);
                y = dry[c] * (1.0f - gm) + y * gm;
                if (! std::isfinite (y)) y = 0.0f;
                (c == 0 ? L : R)[i] = y;
            }
        }
    }

private:
    struct Xover { LR4 s1, s2, s3, ap3a, ap3b, ap1a, ap1b; };
    struct BandCh
    {
        Up2 u1, u2; Dn2 d1, d2;
        float dcX = 0, dcY = 0;
        float del[128] = {};
    };
    struct Band
    {
        BandCh ch[2];
        Smooth sDrive, sBias, sMix, sLevel, sWidth;
        float env = 0, g = 1.0f, gTarget = 1.0f, driveSm = 0;
        int delPos = 0;
        bool init = false;
    };

    double sr = 48000.0;
    int os = 1;
    Xover xo[2];
    Band band[kBands];
    SvfCoef coef[3];
    Smooth sIn[1], sOut, sMix, fSm[3];
    float dryDel[2][128] = {};
    int dryPos = 0;
    uint32_t counter = 0;
    float peak[kBands] = {};
};
}
