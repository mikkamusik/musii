// Wellentische: alle Tabellen werden aus Formeln berechnet, es liegen keine Samples bei
#pragma once
#include <functional>
#include <mutex>
#include "fft.h"

namespace mr
{
/** Bandbegrenzte Tabelle. Pro halber Oktave eine Stufe, damit oben nichts faltet und wenig Höhen fehlen. */
class WaveTable
{
public:
    static constexpr int baseSize = 2048, maxHarmonics = 512, levels = 19;

    static int harmonicsOf (int level) { return std::max (1, (int) std::lround (maxHarmonics * std::exp2 (-0.5 * level))); }
    static int sizeOf (int level)
    {
        int s = 64; while (s < harmonicsOf (level) * 16) s <<= 1;      // reichlich Punkte je Teilton: hält Bildfrequenzen der Interpolation unten
        return std::min (s, baseSize);
    }

    /** spectra[f][h] = komplexe Amplitude des h-ten Teiltons (h ab 1). */
    void build (const std::vector<std::vector<std::complex<double>>>& spectra)
    {
        frames = (int) spectra.size();
        size_t total = 0;
        for (int l = 0; l < levels; ++l) { offset[(size_t) l] = total; stride[(size_t) l] = (size_t) sizeOf (l) + 4; total += stride[(size_t) l] * (size_t) frames; }
        data.assign (total, 0.0f);

        std::vector<double> gain ((size_t) frames, 1.0);
        for (int l = 0; l < levels; ++l)
        {
            const int n = sizeOf (l), H = std::min (harmonicsOf (l), n / 2 - 1);
            int order = 0; while ((1 << order) < n) ++order;
            const Fft<double> fft (order);
            std::vector<std::complex<double>> d ((size_t) n);
            for (int f = 0; f < frames; ++f)
            {
                std::fill (d.begin(), d.end(), std::complex<double> {});
                const auto& sp = spectra[(size_t) f];
                for (int h = 1; h <= H && h < (int) sp.size(); ++h) d[(size_t) h] = sp[(size_t) h];
                fft.inverse (d.data());
                if (l == 0)
                {
                    double pk = 1e-9, e = 0;
                    for (auto& v : d) { const double x = v.real() * n; pk = std::max (pk, std::abs (x)); e += x * x; }
                    // gleiche Lautheit über alle Stellungen, spitze Formen dürfen weiter ausschlagen
                    gain[(size_t) f] = std::min (0.5 / std::sqrt (e / n + 1e-12), 2.2 / pk);
                }
                float* t = data.data() + offset[(size_t) l] + stride[(size_t) l] * (size_t) f + 1;
                for (int i = 0; i < n; ++i) t[i] = (float) (d[(size_t) i].real() * n * gain[(size_t) f]);
                t[-1] = t[n - 1]; t[n] = t[0]; t[n + 1] = t[1]; t[n + 2] = t[2];
            }
        }
    }

    static int levelFor (double hz, double fs)
    {
        const double maxH = 0.47 * fs / std::max (1.0, hz);
        if (maxH >= maxHarmonics) return 0;
        return clamp ((int) std::ceil (2.0 * std::log2 (maxHarmonics / maxH)), 0, levels - 1);
    }

    struct View { const float *a = nullptr, *b = nullptr; float t = 0; int size = 0; };

    /** position 0..1 über alle Stellungen. */
    View view (float position, int level) const
    {
        const float p = clamp (position, 0.0f, 1.0f) * (float) (frames - 1);
        const int f = std::min ((int) p, std::max (0, frames - 2));
        const float* base = data.data() + offset[(size_t) level] + 1;
        const size_t s = stride[(size_t) level];
        return { base + s * (size_t) f, base + s * (size_t) std::min (f + 1, frames - 1), p - (float) f, sizeOf (level) };
    }

    static float read (const View& v, double phase)
    {
        const double x = phase * v.size;
        const int i = (int) x; const float f = (float) (x - i);
        auto cubic = [i, f] (const float* t)
        {
            const float a = t[i - 1], b = t[i], c = t[i + 1], d = t[i + 2];
            const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
            return ((c3 * f + c2) * f + c1) * f + b;
        };
        const float a = cubic (v.a);
        return v.t <= 0.0f ? a : a + (cubic (v.b) - a) * v.t;
    }

    int frameCount() const { return frames; }

private:
    int frames = 0;
    std::vector<float> data;
    std::array<size_t, (size_t) levels> offset {}, stride {};
};

//==============================================================================
namespace tables
{
    using Spectrum = std::vector<std::complex<double>>;
    inline constexpr int H = WaveTable::maxHarmonics;

    inline const std::vector<const char*>& names()
    {
        static const std::vector<const char*> n
        {
            "Grundform", "Pulsweite", "Schweller", "Vokal", "Schnarre", "Glocke", "Blech", "Hart-Sync",
            "Falte", "Zugriegel", "Kamm", "Kehle", "Treppe", "Rauschkorn", "Hohlkörper", "Säure"
        };
        return n;
    }

    /** Zeitfunktion (Phase 0..1) in Teiltöne zerlegen, 8-fach überabgetastet. */
    inline Spectrum fromTime (const std::function<double (double)>& fn)
    {
        constexpr int order = 14, n = 1 << order;
        static const Fft<double> fft (order);
        std::vector<std::complex<double>> d ((size_t) n);
        for (int i = 0; i < n; ++i) d[(size_t) i] = fn ((double) i / n);
        fft.forward (d.data());
        Spectrum s ((size_t) H + 1);
        for (int h = 1; h <= H; ++h) s[(size_t) h] = d[(size_t) h] * (2.0 / n);
        return s;
    }

    inline double resonance (double hz, double centre, double width) { const double d = std::log2 (hz / centre) / width; return std::exp (-0.5 * d * d); }

    inline Spectrum frame (int table, double m)
    {
        Spectrum s ((size_t) H + 1);
        const std::complex<double> j (0, 1);
        auto saw = [&] (int h) { return -j / (double) h; };
        switch (table)
        {
            case 0: // Sinus -> Dreieck -> Säge -> Rechteck
                for (int h = 1; h <= H; ++h)
                {
                    const double sine = h == 1 ? 1 : 0, tri = (h & 1) ? ((h / 2) & 1 ? -0.81 : 0.81) / (h * h) : 0, sw = 0.6 / h, sq = (h & 1) ? 0.9 / h : 0;
                    const double x = m * 3; const int k = std::min (2, (int) x); const double t = x - k;
                    const double a[] = { sine, tri, sw, sq };
                    s[(size_t) h] = -j * mix (a[k], a[k + 1], t);
                }
                return s;
            case 1: // Puls 50 % -> 2 %
            {
                const double w = 0.5 * std::pow (0.04, m);
                for (int h = 1; h <= H; ++h) s[(size_t) h] = std::sin (kPi * h * w) / h * std::polar (1.0, -kPi * h * w);
                return s;
            }
            case 2: // Säge mit wandernder Resonanz
            {
                const double c = 1.5 * std::pow (60.0, m);
                for (int h = 1; h <= H; ++h) s[(size_t) h] = saw (h) * (0.18 + 5.0 * resonance (h, c, 0.28)) * (h > c * 3 ? 0.35 : 1.0);
                return s;
            }
            case 3: // Vokale a-e-i-o-u, gerechnet bei 110 Hz
            {
                static const double F[5][3] = { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 280, 2250, 2900 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
                const double x = m * 4; const int k = std::min (3, (int) x); const double t = x - k;
                for (int h = 1; h <= H; ++h)
                {
                    const double hz = h * 110.0; double a = 0.03;
                    for (int f = 0; f < 3; ++f) a += resonance (hz, F[k][f] * std::pow (F[k + 1][f] / F[k][f], t), 0.13) * (f == 0 ? 1.0 : f == 1 ? 0.7 : 0.35) * std::sqrt (hz / 110.0) * 0.55;
                    s[(size_t) h] = saw (h) * a;
                }
                return s;
            }
            case 4: // Schnarre: Säge, vom Puls zerhackt, mit Suboktave (Teiltöne auf doppelter Grundperiode)
                return fromTime ([m] (double p)
                {
                    const double w = 0.5 + 0.44 * m, q = std::fmod (p * 2, 1.0), r = std::fmod (p * 4, 1.0);
                    const double gate = r < w ? 1.0 : 0.0;
                    return (2 * q - 1) * gate * 0.8 + (p < 0.5 ? 0.45 : -0.45) + (q < w ? 0.25 : -0.25);
                });
            case 5: // Glocke: dünn besetzte hohe Teiltöne
            {
                static const int set[] = { 1, 3, 7, 11, 17, 23, 31, 41, 53, 67, 83 };
                for (int i = 0; i < 11; ++i) s[(size_t) set[i]] = std::polar (std::exp (-i * (1.6 - 1.35 * m)), i * i * 0.7);
                return s;
            }
            case 6: // Blech: FM 1:1 mit wachsendem Index plus leichter Verstimmung der Phasen
                return fromTime ([m] (double p) { return std::sin (kTwoPi * p + (0.2 + 7.0 * m) * std::sin (kTwoPi * p + 0.6 * std::sin (kTwoPi * 3 * p) * m)); });
            case 7: // Hart-Sync 1x -> 8x
            {
                const double r = std::pow (8.0, m);
                return fromTime ([r] (double p) { const double q = p * r; return (2 * (q - std::floor (q)) - 1) * (1.0 - std::pow (p, 24.0)); });
            }
            case 8: // Wellenfalter
                return fromTime ([m] (double p) { return std::sin ((1.0 + 9.0 * m) * std::sin (kTwoPi * p) + 0.5 * m); });
            case 9: // Zugriegel: Register kommen nacheinander dazu
            {
                static const int foot[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
                static const double lvl[] = { 1, .8, .9, .55, .5, .6, .3, .35, .5 };
                for (int i = 0; i < 9; ++i) s[(size_t) foot[i]] += -j * lvl[i] * clamp (m * 9.0 - i + 1.6, 0.0, 1.0);
                return s;
            }
            case 10: // Kammfilter über eine Säge
            {
                const double d = 0.03 + 0.42 * m;
                for (int h = 1; h <= H; ++h) s[(size_t) h] = saw (h) * (1.0 + 0.95 * std::polar (1.0, -kTwoPi * h * d));
                return s;
            }
            case 11: // Kehle: zwei gegenläufige Formanten mit Knurren
                for (int h = 1; h <= H; ++h)
                {
                    const double a = resonance (h, 3.0 * std::pow (7.0, m), 0.35) + 0.8 * resonance (h, 40.0 * std::pow (0.2, m), 0.25);
                    s[(size_t) h] = saw (h) * (0.08 + 3.0 * a) * std::polar (1.0, std::sin (h * 1.7) * 2.0 * m);
                }
                return s;
            case 12: // Treppe: Sinus mit immer weniger Stufen
            {
                const double q = 24.0 * std::pow (1.5 / 24.0, m);
                return fromTime ([q] (double p) { return std::round (std::sin (kTwoPi * p) * q) / q; });
            }
            case 13: // Rauschkorn: feste Zufallsphasen, Spektrum öffnet sich
            {
                Rng r (4711); const double c = 3.0 * std::pow (90.0, m);
                for (int h = 1; h <= H; ++h) { const double ph = r.uni() * kTwoPi, a = 0.3 + 0.7 * r.uni(); s[(size_t) h] = std::polar (a / std::sqrt (1.0 + std::pow (h / c, 4.0)), ph); }
                return s;
            }
            case 14: // Hohlkörper: ungerade Teiltöne mit Resonanzlöchern
                for (int h = 1; h <= H; h += 2) s[(size_t) h] = -j * (1.0 / std::pow (h, 1.7 - m)) * (0.55 + 0.45 * std::cos (h * (0.35 + 0.8 * m)));
                return s;
            case 15: // Säure: Säge -> Rechteck mit überhöhter Ecke
            {
                const double c = 6.0 + 30.0 * m;
                for (int h = 1; h <= H; ++h)
                {
                    const double x = h / c, res = 1.0 / std::sqrt ((1 - x * x) * (1 - x * x) + 0.05 * x * x + 0.02);
                    s[(size_t) h] = saw (h) * ((h & 1) ? 1.0 : 1.0 - m) * std::min (res, 5.0);
                }
                return s;
            }
        }
        s[1] = -j;
        return s;
    }

    /** Tabelle holen; beim ersten Zugriff berechnet und danach von allen Instanzen geteilt. */
    inline std::shared_ptr<const WaveTable> get (int index)
    {
        static std::mutex lock;
        static std::array<std::weak_ptr<const WaveTable>, 32> cache;
        index = clamp (index, 0, (int) names().size() - 1);
        const std::lock_guard<std::mutex> g (lock);
        if (auto t = cache[(size_t) index].lock()) return t;
        const int frames = index == 7 ? 48 : 24;
        std::vector<Spectrum> sp;
        for (int f = 0; f < frames; ++f) sp.push_back (frame (index, (double) f / (frames - 1)));
        auto t = std::make_shared<WaveTable>();
        t->build (sp);
        cache[(size_t) index] = t;
        return t;
    }
} // namespace tables
} // namespace mr
