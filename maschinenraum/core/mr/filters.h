// Filter: analog angepasste Biquads, Butterworth-Kaskaden, TPT-SVF, phasentreue Frequenzweichen
#pragma once
#include "basics.h"

namespace mr
{
struct BiquadCoefs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    /** Betrag bei Kreisfrequenz w (rad/Sample). */
    double magnitude (double w) const
    {
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        return std::abs ((b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2));
    }
};

template <class S>
struct BiquadState
{
    S z1 {}, z2 {};
    void reset() { z1 = z2 = S {}; }
    S tick (S x, const BiquadCoefs& c)
    {
        const S y = x * S (c.b0) + z1;
        z1 = x * S (c.b1) - y * S (c.a1) + z2;
        z2 = x * S (c.b2) - y * S (c.a2);
        return y;
    }
};

//==============================================================================
/*  Entwurf mit Betragsanpassung statt bilinearer Transformation: die Pole werden
    impulsinvariant abgebildet, die Nullstellen so gewählt, dass der Betrag bei DC,
    Arbeitsfrequenz und Nyquist dem analogen Vorbild folgt. Dadurch gibt es kein
    Zusammenstauchen der Höhen.                                                    */
namespace design
{
    struct Poles { double a1, a2, A0, A1, A2; };

    inline Poles matchedPoles (double w0, double q)
    {
        const double k = 0.5 / q;
        double a1;
        const double e = std::exp (-k * w0);
        if (k <= 1.0) a1 = -2.0 * e * std::cos (std::sqrt (1.0 - k * k) * w0);
        else          a1 = -2.0 * e * std::cosh (std::sqrt (k * k - 1.0) * w0);
        const double a2 = e * e;
        const double s0 = 1.0 + a1 + a2, s1 = 1.0 - a1 + a2;
        return { a1, a2, s0 * s0, s1 * s1, -4.0 * a2 };
    }

    /** Löst b0..b2 aus den Betragsquadraten B0 (DC), B1 (Nyquist), B2. */
    inline BiquadCoefs fromSquares (double B0, double B1, double B2, const Poles& p)
    {
        BiquadCoefs c;
        const double r0 = std::sqrt (std::max (0.0, B0)), r1 = std::sqrt (std::max (0.0, B1));
        const double W = 0.5 * (r0 + r1);
        c.b0 = 0.5 * (W + std::sqrt (std::max (0.0, W * W + B2)));
        c.b1 = 0.5 * (r0 - r1);
        c.b2 = std::abs (c.b0) > 1.0e-15 ? -B2 / (4.0 * c.b0) : 0.0;
        c.a1 = p.a1; c.a2 = p.a2;
        return c;
    }

    inline double clampW (double hz, double fs) { return kTwoPi * clamp (hz, 1.0, fs * 0.495) / fs; }

    inline BiquadCoefs lowpass (double hz, double q, double fs)
    {
        const double w0 = clampW (hz, fs);
        const auto p = matchedPoles (w0, q);
        const double s = std::sin (w0 * 0.5), f1 = s * s, f0 = 1.0 - f1, f2 = 4.0 * f0 * f1;
        const double R = kPi / w0, den = (1.0 - R * R) * (1.0 - R * R) + R * R / (q * q);
        const double B0 = p.A0, B1 = p.A1 / den;
        const double target = (p.A0 * f0 + p.A1 * f1 + p.A2 * f2) * q * q;
        return fromSquares (B0, B1, (target - B0 * f0 - B1 * f1) / f2, p);
    }

    inline BiquadCoefs highpass (double hz, double q, double fs)
    {
        const double w0 = clampW (hz, fs);
        const auto p = matchedPoles (w0, q);
        const double s = std::sin (w0 * 0.5), f1 = s * s, f0 = 1.0 - f1, f2 = 4.0 * f0 * f1;
        BiquadCoefs c;
        c.b0 = q * std::sqrt (std::max (0.0, p.A0 * f0 + p.A1 * f1 + p.A2 * f2)) / (4.0 * f1);
        c.b1 = -2.0 * c.b0; c.b2 = c.b0; c.a1 = p.a1; c.a2 = p.a2;
        return c;
    }

    inline BiquadCoefs bandpass (double hz, double q, double fs)
    {
        const double w0 = clampW (hz, fs);
        const auto p = matchedPoles (w0, q);
        const double s = std::sin (w0 * 0.5), f1 = s * s, f0 = 1.0 - f1, f2 = 4.0 * f0 * f1;
        const double R1 = p.A0 * f0 + p.A1 * f1 + p.A2 * f2;
        const double R2 = -p.A0 + p.A1 + 4.0 * (f0 - f1) * p.A2;
        const double B2 = (R1 - R2 * f1) / (4.0 * f1 * f1);
        const double B1 = R2 + 4.0 * (f1 - f0) * B2;
        BiquadCoefs c;
        c.b1 = -0.5 * std::sqrt (std::max (0.0, B1));
        c.b0 = 0.5 * (std::sqrt (std::max (0.0, B2 + c.b1 * c.b1)) - c.b1);
        c.b2 = -c.b0 - c.b1; c.a1 = p.a1; c.a2 = p.a2;
        return c;
    }

    inline BiquadCoefs notch (double hz, double q, double fs)
    {
        const double w0 = clampW (hz, fs);
        const auto p = matchedPoles (w0, q);
        const double cs = std::cos (w0), g = (1.0 + p.a1 + p.a2) / (2.0 - 2.0 * cs);
        return { g, -2.0 * cs * g, g, p.a1, p.a2 };
    }

    inline BiquadCoefs bell (double hz, double q, double gainDb, double fs)
    {
        if (std::abs (gainDb) < 1.0e-4) return {};
        const bool cut = gainDb < 0.0;
        const double G = dbToGain (std::abs (gainDb)), A = std::sqrt (G);
        const double w0 = clampW (hz, fs);
        // Absenkung = exakte Umkehrung der Anhebung, damit +6/-6 dB sich aufheben.
        const auto p = matchedPoles (w0, q * A);
        const double s = std::sin (w0 * 0.5), f1 = s * s, f0 = 1.0 - f1, f2 = 4.0 * f0 * f1;
        const double R1 = (p.A0 * f0 + p.A1 * f1 + p.A2 * f2) * G * G;
        const double R2 = (-p.A0 + p.A1 + 4.0 * (f0 - f1) * p.A2) * G * G;
        const double B0 = p.A0;
        const double B2 = (R1 - R2 * f1 - B0) / (4.0 * f1 * f1);
        const double B1 = R2 + B0 + 4.0 * (f1 - f0) * B2;
        auto c = fromSquares (B0, B1, B2, p);
        if (! cut) return c;
        const double g = 1.0 / c.b0;
        return { g, c.a1 * g, c.a2 * g, c.b1 * g, c.b2 * g };
    }

    /** Tiefen- (low = true) oder Höhenregal, 12 dB/Okt. */
    inline BiquadCoefs shelf (bool low, double hz, double q, double gainDb, double fs)
    {
        if (std::abs (gainDb) < 1.0e-4) return {};
        const bool cut = gainDb < 0.0;
        const double A = std::sqrt (dbToGain (std::abs (gainDb))), sA = std::sqrt (A);
        const double w0 = clampW (hz, fs);
        // Analoges Vorbild: |H|^2 bei normierter Frequenz x
        auto magSq = [&] (double x)
        {
            const double x2 = x * x, t = A * x2 / (q * q);
            const double hi = (1.0 - A * x2) * (1.0 - A * x2) + t;      // A s^2 + sqrt(A)/Q s + 1
            const double lo = (A - x2) * (A - x2) + t;                  //   s^2 + sqrt(A)/Q s + A
            return low ? A * A * lo / hi : A * A * hi / lo;
        };
        // Polfrequenz der Anhebung. Die Grenzen (0.96 pi, 0.44 pi) stammen aus einer Rastersuche über
        // Frequenz, Güte und Hub: sie halten die Kurve auch dann sauber, wenn der Pol über Nyquist läge.
        const double wp = std::min (low ? w0 / sA : w0 * sA, 0.96 * kPi);
        const auto p = matchedPoles (wp, q);
        const double wm = std::min (w0, 0.44 * kPi);
        const double s = std::sin (wm * 0.5), f1 = s * s, f0 = 1.0 - f1, f2 = 4.0 * f0 * f1;
        const double B0 = p.A0 * magSq (0.0), B1 = p.A1 * magSq (kPi / w0);
        const double target = (p.A0 * f0 + p.A1 * f1 + p.A2 * f2) * magSq (wm / w0);
        auto c = fromSquares (B0, B1, (target - B0 * f0 - B1 * f1) / f2, p);
        if (! cut) return c;
        const double g = 1.0 / c.b0;
        return { g, c.a1 * g, c.a2 * g, c.b1 * g, c.b2 * g };
    }

    inline BiquadCoefs lowpass1 (double hz, double fs)
    {
        const double w0 = clampW (hz, fs), p = std::exp (-w0), x = kPi / w0;
        const double r0 = 1.0 - p, r1 = (1.0 + p) / std::sqrt (1.0 + x * x);
        return { 0.5 * (r0 + r1), 0.5 * (r0 - r1), 0.0, -p, 0.0 };
    }

    inline BiquadCoefs highpass1 (double hz, double fs)
    {
        const double w0 = clampW (hz, fs), p = std::exp (-w0), x = kPi / w0;
        const double b = 0.5 * (1.0 + p) * x / std::sqrt (1.0 + x * x);
        return { b, -b, 0.0, -p, 0.0 };
    }
} // namespace design

//==============================================================================
/** Hoch-/Tiefpass mit 6 bis 96 dB/Okt als Butterworth-Kaskade. */
struct CutCascade
{
    static constexpr int maxSections = 8;
    std::array<BiquadCoefs, maxSections> sections {};
    int count = 0;

    void set (bool lowCut, double hz, int dbPerOct, double resonance, double fs)
    {
        const int order = clamp (dbPerOct / 6, 1, 16);
        int n = 0;
        if (order & 1) sections[(size_t) n++] = lowCut ? design::highpass1 (hz, fs) : design::lowpass1 (hz, fs);
        const int pairs = order / 2;
        for (int k = 0; k < pairs; ++k)
        {
            const double angle = (order & 1) ? kPi * (k + 1) / order : kPi * (2 * k + 1) / (2.0 * order);
            double q = 0.5 / std::cos (angle);
            if (k == pairs - 1) q *= clamp (resonance / 0.70710678, 0.25, 12.0);   // Resonanz nur auf der steilsten Stufe
            sections[(size_t) n++] = lowCut ? design::highpass (hz, q, fs) : design::lowpass (hz, q, fs);
        }
        count = n;
    }

    double magnitude (double w) const
    {
        double m = 1.0;
        for (int i = 0; i < count; ++i) m *= sections[(size_t) i].magnitude (w);
        return m;
    }
};

//==============================================================================
/** Zustandsvariables Filter (trapezintegriert). Liefert Tief-, Band- und Hochpass zugleich. */
template <class S>
struct Svf
{
    S s1 {}, s2 {};
    double g = 0.1, k = 1.41421356, h1 = 0.0, h2 = 0.0, h3 = 0.0;
    S lp {}, bp {}, hp {};

    void reset() { s1 = s2 = S {}; }
    void set (double hz, double q, double fs)
    {
        g  = std::tan (kPi * clamp (hz, 1.0, fs * 0.49) / fs);
        k  = 1.0 / q;
        h1 = 1.0 / (1.0 + g * (g + k)); h2 = g * h1; h3 = g * h2;
    }
    void tick (S x)
    {
        const S v3 = x - s2;
        const S v1 = s1 * S (h1) + v3 * S (h2);
        const S v2 = s2 + s1 * S (h2) + v3 * S (h3);
        s1 = v1 + v1 - s1; s2 = v2 + v2 - s2;
        lp = v2; bp = v1; hp = x - v1 * S (k) - v2;
    }
    S allpass (S x) { tick (x); return x - bp * S (2.0 * k); }
};

/** Linkwitz-Riley-Weiche 4. Ordnung: tief + hoch ergibt einen reinen Allpass (Betrag überall 1). */
template <class S>
struct Crossover
{
    Svf<S> first, lowSecond, highSecond;
    void reset() { first.reset(); lowSecond.reset(); highSecond.reset(); }
    void set (double hz, double fs)
    {
        constexpr double q = 0.70710678118654752;
        first.set (hz, q, fs); lowSecond.set (hz, q, fs); highSecond.set (hz, q, fs);
    }
    void split (S x, S& low, S& high)
    {
        first.tick (x);
        const S l = first.lp, h = first.hp;
        lowSecond.tick (l);  low  = lowSecond.lp;
        highSecond.tick (h); high = highSecond.hp;
    }
};

/** Drei Bänder, deren Summe betragslinear bleibt (Tiefband läuft durch den Allpass der oberen Weiche). */
template <class S>
struct ThreeBand
{
    Crossover<S> lowMid, midHigh;
    Svf<S> align;
    void reset() { lowMid.reset(); midHigh.reset(); align.reset(); }
    void set (double f1, double f2, double fs)
    {
        lowMid.set (f1, fs);
        midHigh.set (std::max (f2, f1 * 1.2), fs);
        align.set (std::max (f2, f1 * 1.2), 0.70710678118654752, fs);
    }
    void split (S x, S& low, S& mid, S& high)
    {
        S l, rest;
        lowMid.split (x, l, rest);
        midHigh.split (rest, mid, high);
        low = align.allpass (l);
    }
};
} // namespace mr
