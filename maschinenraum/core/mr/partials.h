// Teiltonbank: Obertonsynthese, Resynthese aus Audiodateien, angeschlagene Saiten
#pragma once
#include <mutex>
#include "fft.h"

namespace mr
{
/** Sinus und Kosinus für kleine und große Winkel mit hoher relativer Genauigkeit (Eingang 0..pi). */
inline void fastSinCos (float x, float& s, float& c)
{
    const float half = 1.57079632679f;
    const bool flip = x > half;
    const float y = flip ? 3.14159265359f - x : x, y2 = y * y;
    s = y * (1.0f + y2 * (-1.0f / 6 + y2 * (1.0f / 120 + y2 * (-1.0f / 5040 + y2 * (1.0f / 362880 - y2 / 39916800)))));
    const float k = 1.0f + y2 * (-0.5f + y2 * (1.0f / 24 + y2 * (-1.0f / 720 + y2 * (1.0f / 40320 - y2 * (1.0f / 3628800 - y2 / 479001600)))));
    c = flip ? -k : k;
}

class PartialBank
{
public:
    static constexpr int maxPartials = 512, lanes = 8;

    void clear() { n = 0; }
    void setCount (int count)
    {
        const int want = (std::min (count, maxPartials) + lanes - 1) / lanes * lanes;
        for (int k = n; k < want; ++k) { re[(size_t) k] = 1; im[(size_t) k] = 0; aL[(size_t) k] = aR[(size_t) k] = tL[(size_t) k] = tR[(size_t) k] = 0; cs[(size_t) k] = 1; sn[(size_t) k] = 0; }
        n = want;
    }
    int count() const { return n; }

    void setPhase (int k, float phase) { re[(size_t) k] = std::cos (phase); im[(size_t) k] = std::sin (phase); }

    /** w = Kreisfrequenz in rad/Sample; oberhalb von Nyquist wird stummgeschaltet. */
    void setFrequency (int k, float w)
    {
        if (w >= 3.0f) { cs[(size_t) k] = 1; sn[(size_t) k] = 0; mute[(size_t) k] = 0.0f; return; }
        mute[(size_t) k] = w < 2.7f ? 1.0f : (3.0f - w) * (1.0f / 0.3f);
        fastSinCos (w, sn[(size_t) k], cs[(size_t) k]);
    }

    void setTarget (int k, float l, float r) { tL[(size_t) k] = l * mute[(size_t) k]; tR[(size_t) k] = r * mute[(size_t) k]; }
    void snap() { aL = tL; aR = tR; }

    /** Beginnt einen linearen Lauf der Amplituden auf ihre Ziele, verteilt auf die nächsten samples Samples. */
    void beginRamp (int samples)
    {
        const float inv = 1.0f / (float) samples;
        for (size_t q = 0; q < (size_t) n; ++q)
        {
            dL[q] = (tL[q] - aL[q]) * inv; dR[q] = (tR[q] - aR[q]) * inv;
            const float g = 1.5f - 0.5f * (re[q] * re[q] + im[q] * im[q]);      // Rundungsdrift ausgleichen
            re[q] *= g; im[q] *= g;
        }
    }

    /** Addiert count Samples. */
    void render (float* L, float* R, int count)
    {
        constexpr int most = 64;
        while (count > 0)
        {
            const int m = std::min (count, most);
            const float zero[4] {}; F4 sl[most], sr[most];
            for (int i = 0; i < m; ++i) sl[i] = sr[i] = load4 (zero);
            for (size_t k = 0; k < (size_t) n; k += 8)          // zwei Vierergruppen im Wechsel, damit keine auf die andere wartet
            {
                F4 x0 = load4 (&re[k]), y0 = load4 (&im[k]), a0 = load4 (&aL[k]), b0 = load4 (&aR[k]), x1 = load4 (&re[k + 4]), y1 = load4 (&im[k + 4]), a1 = load4 (&aL[k + 4]), b1 = load4 (&aR[k + 4]);
                const F4 c0 = load4 (&cs[k]), s0 = load4 (&sn[k]), da0 = load4 (&dL[k]), db0 = load4 (&dR[k]), c1 = load4 (&cs[k + 4]), s1 = load4 (&sn[k + 4]), da1 = load4 (&dL[k + 4]), db1 = load4 (&dR[k + 4]);
                for (int i = 0; i < m; ++i)
                {
                    const F4 u0 = x0 * c0 - y0 * s0, u1 = x1 * c1 - y1 * s1;
                    y0 = x0 * s0 + y0 * c0; y1 = x1 * s1 + y1 * c1; x0 = u0; x1 = u1;
                    a0 = a0 + da0; b0 = b0 + db0; a1 = a1 + da1; b1 = b1 + db1;
                    sl[i] = sl[i] + y0 * a0 + y1 * a1; sr[i] = sr[i] + y0 * b0 + y1 * b1;
                }
                store4 (&re[k], x0); store4 (&im[k], y0); store4 (&aL[k], a0); store4 (&aR[k], b0); store4 (&re[k + 4], x1); store4 (&im[k + 4], y1); store4 (&aL[k + 4], a1); store4 (&aR[k + 4], b1);
            }
            for (int i = 0; i < m; ++i) { L[i] += sum4 (sl[i]); R[i] += sum4 (sr[i]); }
            L += m; R += m; count -= m;
        }
    }

private:
    int n = 0;
    using Lane = std::array<float, (size_t) maxPartials>;
    alignas (32) Lane re {}, im {}, cs {}, sn {}, aL {}, aR {}, tL {}, tR {}, dL {}, dR {}, mute {};
};

//==============================================================================
/** Zeitlicher Verlauf der Teiltöne eines Klangs: Amplituden und Verstimmung je Rahmen. */
struct PartialModel
{
    int partials = 0, frames = 0;
    double frameRate = 100.0, baseHz = 110.0;
    std::string name;
    std::vector<float> amp, ratio;             // [frame * partials + k]; ratio = Frequenz / (Grundton * (k+1))

    float ampAt (double frame, int k) const
    {
        if (k >= partials || frames == 0) return 0.0f;
        const double p = clamp (frame, 0.0, (double) frames - 1.0); const int f = std::min ((int) p, std::max (0, frames - 2)); const float t = (float) (p - f);
        const size_t a = (size_t) (f * partials + k), b = (size_t) (std::min (f + 1, frames - 1) * partials + k);
        return amp[a] + (amp[b] - amp[a]) * t;
    }
    float ratioAt (double frame, int k) const
    {
        if (k >= partials || frames == 0) return 1.0f;
        return ratio[(size_t) (clamp ((int) std::lround (frame), 0, frames - 1) * partials + k)];
    }
};

/** Zerlegt eine Aufnahme in Teiltöne: Grundton per Autokorrelation, danach Spitzen je Rahmen verfolgen. */
inline std::shared_ptr<PartialModel> resynthesize (const std::vector<float>& mono, double fs, int maxPartials = 256, double forcedBaseHz = 0.0)
{
    auto m = std::make_shared<PartialModel>();
    if (mono.size() < 2048) return m;
    const int len = (int) std::min<size_t> (mono.size(), (size_t) (fs * 12.0));

    // Grundton am lautesten Abschnitt bestimmen
    double base = forcedBaseHz;
    if (base <= 0.0)
    {
        const int win = std::min (len / 2, (int) (fs * 0.12));
        int bestPos = 0; double bestE = 0.0;
        for (int p = 0; p + 2 * win <= len; p += win / 2) { double e = 0; for (int i = 0; i < win; i += 4) e += (double) mono[(size_t) (p + i)] * mono[(size_t) (p + i)]; if (e > bestE) { bestE = e; bestPos = p; } }
        const int lo = (int) (fs / 1200.0), hi = std::min (win - 1, (int) (fs / 30.0));
        std::vector<double> nsdf ((size_t) hi + 2, 0.0);
        for (int l = lo - 1; l <= hi; ++l)
        {
            double ac = 0, e = 0;
            for (int i = 0; i < win; i += 2) { const double a = mono[(size_t) (bestPos + i)], b = mono[(size_t) (bestPos + i + l)]; ac += a * b; e += a * a + b * b; }
            nsdf[(size_t) l] = e > 0 ? 2 * ac / e : 0;
        }
        double top = 0; for (int l = lo; l < hi; ++l) if (nsdf[(size_t) l] > nsdf[(size_t) l - 1] && nsdf[(size_t) l] >= nsdf[(size_t) l + 1]) top = std::max (top, nsdf[(size_t) l]);
        base = 110.0;
        for (int l = lo; l < hi; ++l)
            if (nsdf[(size_t) l] > nsdf[(size_t) l - 1] && nsdf[(size_t) l] >= nsdf[(size_t) l + 1] && nsdf[(size_t) l] >= top * 0.92 && top > 0.3)
            {
                const double a = nsdf[(size_t) l - 1], b = nsdf[(size_t) l], c = nsdf[(size_t) l + 1];
                base = fs / (l + 0.5 * (a - c) / (a - 2 * b + c)); break;
            }
    }
    m->baseHz = base;
    m->partials = clamp ((int) (fs * 0.48 / base), 1, maxPartials);

    int order = 11; while ((1 << order) < fs / base * 4.0 && order < 14) ++order;
    const int n = 1 << order, hop = std::max (64, (int) (fs / 100.0));
    m->frameRate = fs / hop; m->frames = std::max (1, len / hop);
    m->amp.assign ((size_t) (m->frames * m->partials), 0.0f);
    m->ratio.assign ((size_t) (m->frames * m->partials), 1.0f);
    const Fft<double> fft (order); const auto w = hannWindow (n);
    std::vector<std::complex<double>> d ((size_t) n); std::vector<double> mag ((size_t) n / 2 + 1);
    float peak = 1.0e-9f;
    for (int f = 0; f < m->frames; ++f)
    {
        const int start = f * hop - n / 2;
        for (int i = 0; i < n; ++i) { const int p = start + i; d[(size_t) i] = p >= 0 && p < len ? (double) mono[(size_t) p] * w[(size_t) i] : 0.0; }
        fft.forward (d.data());
        for (int i = 0; i <= n / 2; ++i) mag[(size_t) i] = std::abs (d[(size_t) i]) * 4.0 / n;
        for (int k = 0; k < m->partials; ++k)
        {
            const double centre = base * (k + 1) * n / fs, reach = std::max (1.0, 0.45 * base * n / fs);
            const int lo = std::max (1, (int) std::floor (centre - std::min (reach, 1.5 + centre * 0.03))), hi = std::min (n / 2 - 1, (int) std::ceil (centre + std::min (reach, 1.5 + centre * 0.03)));
            int b = lo; for (int i = lo; i <= hi; ++i) if (mag[(size_t) i] > mag[(size_t) b]) b = i;
            const double a0 = mag[(size_t) b - 1], a1 = mag[(size_t) b], a2 = mag[(size_t) b + 1];
            // Lage zwischen den Stützstellen: für das Hann-Fenster exakt, nicht nur genähert
            const double al = std::max (a0, a2) / std::max (a1, 1e-15), off = clamp ((2 * al - 1) / (al + 1), 0.0, 0.5) * (a2 >= a0 ? 1.0 : -1.0);
            const size_t q = (size_t) (f * m->partials + k);
            m->amp[q] = (float) (a1 * (std::abs (off) < 1e-6 ? 1.0 : kPi * off / std::sin (kPi * off) * (1 - off * off))) * 0.5f;
            m->ratio[q] = (float) clamp ((b + off) / centre, 0.94, 1.06);
            peak = std::max (peak, m->amp[q]);
        }
    }
    for (auto& a : m->amp) a /= peak;
    // Grundton nachziehen: Lage der kräftigen unteren Teiltöne, nach Pegel gewichtet
    double lg = 0, wt = 0;
    for (int f = 0; f < m->frames; ++f)
        for (int k = 0; k < std::min (12, m->partials); ++k)
        {
            const size_t q = (size_t) (f * m->partials + k); const double w = (double) m->amp[q] * m->amp[q] * std::sqrt (k + 1.0);
            if (m->amp[q] > 0.03f && std::abs (m->ratio[q] - 1.0f) < 0.03f) { lg += w * std::log2 ((double) m->ratio[q]); wt += w; }
        }
    if (wt > 0 && forcedBaseHz <= 0) { const double c = std::exp2 (lg / wt); m->baseHz *= c; for (auto& r : m->ratio) r = (float) (r / c); }
    // Leise Teiltöne bekommen keine zufällige Verstimmung
    for (size_t i = 0; i < m->amp.size(); ++i) if (m->amp[i] < 0.0008f) m->ratio[i] = 1.0f;
    return m;
}

/** Berechnete Obertonverläufe, solange keine eigene Datei geladen ist. */
namespace spectra
{
    inline const std::vector<const char*>& names()
    {
        static const std::vector<const char*> n { "Säge offen", "Orgel", "Chor", "Metallplatte", "Atem", "Glasrand", "Turbine", "Ungerade" };
        return n;
    }

    inline std::shared_ptr<const PartialModel> get (int index)
    {
        static std::mutex lock; static std::array<std::shared_ptr<const PartialModel>, 16> cache;
        index = clamp (index, 0, (int) names().size() - 1);
        const std::lock_guard<std::mutex> g (lock);
        if (cache[(size_t) index]) return cache[(size_t) index];
        auto m = std::make_shared<PartialModel>();
        m->name = names()[(size_t) index]; m->partials = 256; m->frames = 48; m->frameRate = 16; m->baseHz = 110;
        m->amp.assign ((size_t) (m->frames * m->partials), 0.0f); m->ratio.assign (m->amp.size(), 1.0f);
        Rng r (99 + (uint64_t) index);
        std::array<double, 256> rnd, rnd2; for (auto& v : rnd) v = r.uni(); for (auto& v : rnd2) v = r.bi();
        for (int f = 0; f < m->frames; ++f)
            for (int k = 0; k < m->partials; ++k)
            {
                const double t = (double) f / (m->frames - 1), h = k + 1; double a = 0, q = 1;
                switch (index)
                {
                    case 0: a = 1.0 / h / std::sqrt (1 + std::pow (h / (2 + 200 * t), 4)); break;
                    case 1: { const int hh = k + 1; a = (hh == 1 || hh == 2 || hh == 3 || hh == 4 || hh == 6 || hh == 8 || hh == 12 || hh == 16) ? 1.0 / std::sqrt (h) * (0.5 + 0.5 * std::sin (h + t * 6)) : 0.004 / h; break; }
                    case 2: { const double hz = h * 110, c1 = mix (650.0, 330.0, t), c2 = mix (1100.0, 2200.0, t); a = (0.02 + std::exp (-0.5 * std::pow (std::log2 (hz / c1) / 0.2, 2)) + 0.6 * std::exp (-0.5 * std::pow (std::log2 (hz / c2) / 0.16, 2)) + 0.25 * std::exp (-0.5 * std::pow (std::log2 (hz / 2900) / 0.12, 2))) / std::sqrt (h) * (0.7 + 0.3 * std::sin (rnd[(size_t) k] * 40 + t * 9)); q = 1 + rnd2[(size_t) k] * 0.0015; break; }
                    case 3: a = rnd[(size_t) k] * std::exp (-h * 0.03) * (0.3 + 0.7 * std::sin (kPi * std::fmod (t * 2 + rnd[(size_t) k], 1.0))); q = 1 + rnd2[(size_t) k] * 0.035 + 0.0006 * h; break;
                    case 4: a = (0.4 + 0.6 * std::abs (std::sin (t * 11 + rnd[(size_t) k] * 50))) / h / (1 + h * 0.05) + 0.02 * rnd[(size_t) k] * std::exp (-std::pow ((h - 30 - 40 * t) / 25, 2)); q = 1 + rnd2[(size_t) k] * 0.01; break;
                    case 5: { static const double pk[] = { 1, 4, 9, 16, 25, 36 }; for (double p : pk) if (std::abs (h - p) < 0.5) a = 1 / std::sqrt (p) * (0.4 + 0.6 * std::cos (t * 5 + p)); a = std::abs (a) + (k < 3 ? 0.05 : 0); q = 1 + rnd2[(size_t) k] * 0.002; break; }
                    case 6: { const double c = 4 * std::pow (30.0, t); a = 1 / h * (0.1 + 4 * std::exp (-0.5 * std::pow (std::log2 (h / c) / 0.18, 2)) + 2 * std::exp (-0.5 * std::pow (std::log2 (h / (c * 2.6)) / 0.1, 2))); break; }
                    default: a = (k & 1) ? 0.0 : 1.0 / std::pow (h, 1.6 - t); break;
                }
                m->amp[(size_t) (f * m->partials + k)] = (float) a; m->ratio[(size_t) (f * m->partials + k)] = (float) q;
            }
        for (int f = 0; f < m->frames; ++f)                 // jede Stellung gleich laut
        {
            float* a = &m->amp[(size_t) (f * m->partials)]; double e = 1e-12; for (int k = 0; k < m->partials; ++k) e += (double) a[k] * a[k];
            const float g = (float) (1.0 / std::sqrt (e)); for (int k = 0; k < m->partials; ++k) a[k] *= g;
        }
        cache[(size_t) index] = m;
        return m;
    }
} // namespace spectra
} // namespace mr
