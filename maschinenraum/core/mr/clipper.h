// KANTE: Kennlinien, Drei-Band-Clipper, vorausschauender True-Peak-Limiter
#pragma once
#include "filters.h"
#include "oversample.h"

namespace mr
{
enum class ClipShape { hart, knie, rund, stufe, roehre };

/** Kennlinie, normiert auf eine Clipschwelle von 1.0. amount = 0..1 formt den Übergang. */
inline double clipCurve (ClipShape shape, double x, double amount)
{
    const double a = std::abs (x), s = x < 0.0 ? -1.0 : 1.0;
    switch (shape)
    {
        case ClipShape::hart:
            return clamp (x, -1.0, 1.0);

        case ClipShape::knie:
        {
            // Quadratisches Knie: linear bis 1-w, danach Parabel, ab 1+w konstant 1
            const double w = 0.02 + 0.78 * amount;
            if (a <= 1.0 - w) return x;
            if (a >= 1.0 + w) return s;
            const double d = a - (1.0 - w);
            return s * (a - d * d / (4.0 * w));
        }

        case ClipShape::rund:
        {
            // Durchgehend gekrümmt: x / (1 + |x|^p)^(1/p). Hohes p = später, härter.
            const double p = 8.0 - 6.0 * amount;
            return x / std::pow (1.0 + std::pow (a, p), 1.0 / p);
        }

        case ClipShape::stufe:
        {
            // Erst 2:1 ab dem Einsatzpunkt, dann harte Kante bei 1
            const double start = 1.0 - (0.15 + 0.6 * amount);
            if (a <= start) return x;
            return s * std::min (1.0, start + 0.5 * (a - start));
        }

        case ClipShape::roehre:
        {
            // Asymmetrisch: obere Halbwelle früher gesättigt -> geradzahlige Obertöne
            const double bias = 0.05 + 0.35 * amount;
            const double k = x >= 0.0 ? 1.0 + bias : 1.0 - 0.5 * bias;
            const double t = std::tanh (k * x) / k;
            return clamp (t, -1.0, 1.0);
        }
    }
    return x;
}

inline D2 clipStereo (ClipShape shape, D2 x, double amount, double threshold)
{
    const double inv = 1.0 / threshold;
    return { clipCurve (shape, x.l * inv, amount) * threshold, clipCurve (shape, x.r * inv, amount) * threshold };
}

struct ClipperParams
{
    double inputDb = 0.0, thresholdDb = -1.0, outputDb = 0.0, mix = 1.0, shapeAmount = 0.35;
    ClipShape shape = ClipShape::hart;
    bool multiband = false, delta = false;
    double f1 = 120.0, f2 = 2500.0;
    std::array<double, 3> bandDriveDb { 0.0, 0.0, 0.0 };
    std::array<bool, 3> bandClip { true, true, true };
    std::array<bool, 3> bandSolo { false, false, false };
};

class MultibandClipper
{
public:
    void prepare (double sampleRate, int osStages, bool linearPhase)
    {
        fs = sampleRate;
        os.prepare (osStages, linearPhase);
        bands.reset(); dryAlign.reset();
        lastF1 = lastF2 = -1.0;
        for (auto* s : { &inGain, &thr, &outGain, &mixS }) s->prepare (fs, 15.0);
        for (auto& s : drive) s.prepare (fs, 15.0);
        first = true;
    }

    int latencySamples() const { return os.latencySamples(); }

    void setParams (const ClipperParams& np)
    {
        p = np;
        inGain.set (dbToGain (p.inputDb)); thr.set (dbToGain (p.thresholdDb));
        outGain.set (dbToGain (p.outputDb)); mixS.set (p.mix);
        for (int i = 0; i < 3; ++i) drive[(size_t) i].set (dbToGain (p.bandDriveDb[(size_t) i]));
        if (p.f1 != lastF1 || p.f2 != lastF2)
        {
            bands.set (p.f1, p.f2, fs * os.factor());
            lastF1 = p.f1; lastF2 = p.f2;
        }
        if (first)
        {
            for (auto* s : { &inGain, &thr, &outGain, &mixS }) s->snap (s->target);
            for (auto& s : drive) s.snap (s.target);
            first = false;
        }
    }

    /** Verarbeitet ein Sample. cutDb liefert, wie viel die Kante abgetragen hat. */
    D2 process (D2 in, double& cutDb)
    {
        const double g = inGain.tick(), t = std::max (1.0e-4, thr.tick()), o = outGain.tick(), m = mixS.tick();
        std::array<double, 3> d;
        for (size_t i = 0; i < 3; ++i) d[i] = drive[i].tick();
        const bool anySolo = p.multiband && (p.bandSolo[0] || p.bandSolo[1] || p.bandSolo[2]);
        double peakIn = 0.0, peakOut = 0.0;

        const D2 y = os.process (in * D2 (g), [&] (D2 x)
        {
            D2 dry = x, wet;
            if (p.multiband)
            {
                std::array<D2, 3> b;
                bands.split (x, b[0], b[1], b[2]);
                dry = D2 {}; D2 driven;
                for (size_t i = 0; i < 3; ++i)
                {
                    if (anySolo && ! p.bandSolo[i]) continue;
                    dry += b[i];
                    const D2 v = b[i] * D2 (d[i]);
                    driven += v;
                    wet += p.bandClip[i] ? clipStereo (p.shape, v, p.shapeAmount, t) : v;
                }
                peakIn = std::max (peakIn, maxAbs (driven));
                // Die Summe der Bänder kann die Schwelle wieder überschreiten: harte Endkante
                wet = clipStereo (ClipShape::hart, wet, 0.0, t);
            }
            else
            {
                peakIn = std::max (peakIn, maxAbs (x));
                wet = clipStereo (p.shape, x, p.shapeAmount, t);
            }
            peakOut = std::max (peakOut, maxAbs (wet));
            if (p.delta) return dry - wet;
            return dry * D2 (1.0 - m) + wet * D2 (m);
        });

        cutDb = peakIn > t * 0.05 && peakOut > 0.0 ? std::max (0.0, gainToDb (peakIn) - gainToDb (peakOut)) : 0.0;
        return y * D2 (o);
    }

private:
    double fs = 48000.0, lastF1 = -1.0, lastF2 = -1.0;
    bool first = true;
    Oversampler os;
    ThreeBand<D2> bands, dryAlign;
    ClipperParams p;
    Smoother inGain, thr, outGain, mixS;
    std::array<Smoother, 3> drive;
};

//==============================================================================
/** Schätzt den True Peak durch achtfache Interpolation (Kaiser-Sinc, 32 Taps je Phase). */
class TruePeakDetector
{
public:
    static constexpr int phases = 8, tapsPerPhase = 32, delay = tapsPerPhase / 2;

    TruePeakDetector()
    {
        for (int ph = 0; ph < phases; ++ph)
        {
            double sum = 0.0;
            for (int i = 0; i < tapsPerPhase; ++i)
            {
                const double t = (i - (tapsPerPhase / 2 - 1)) - (double) ph / phases;
                const double r = t / (tapsPerPhase / 2.0);
                const double sinc = std::abs (t) < 1.0e-9 ? 1.0 : std::sin (kPi * t) / (kPi * t);
                const double w = std::abs (r) >= 1.0 ? 0.0 : halfband::besselI0 (6.0 * std::sqrt (1.0 - r * r)) / halfband::besselI0 (6.0);
                h[(size_t) ph][(size_t) i] = sinc * w; sum += sinc * w;
            }
            for (auto& v : h[(size_t) ph]) v /= sum;
        }
    }

    void reset() { hist.fill (D2 {}); pos = 0; }

    double tick (D2 x)
    {
        hist[(size_t) pos] = x;
        double pk = maxAbs (x);
        for (int ph = 1; ph < phases; ++ph)
        {
            D2 a;
            for (int i = 0; i < tapsPerPhase; ++i)
                a += hist[(size_t) ((pos - (tapsPerPhase - 1) + i + 32) & 31)] * D2 (h[(size_t) ph][(size_t) i]);
            pk = std::max (pk, maxAbs (a));
        }
        pos = (pos + 1) & 31;
        return pk;
    }

private:
    std::array<std::array<double, tapsPerPhase>, phases> h {};
    std::array<D2, 32> hist {};
    int pos = 0;
};

/** Limiter mit Vorausschau: gleitendes Minimum + doppelte Mittelung, dadurch nie zu spät und ohne Knick. */
class TruePeakLimiter
{
public:
    void prepare (double sampleRate, double lookaheadMs = 2.0)
    {
        fs = sampleRate;
        half = std::max (4, (int) std::lround (fs * lookaheadMs * 0.0005));
        window = 2 * half;
        delayLen = window + TruePeakDetector::delay;
        delayLine.assign ((size_t) delayLen, D2 {});
        minQueue.assign ((size_t) delayLen * 2 + 8, { 0, 1.0 });
        box1.assign ((size_t) half, 1.0); box2.assign ((size_t) half, 1.0);
        reset();
    }

    int latencySamples() const { return delayLen; }

    void reset()
    {
        std::fill (delayLine.begin(), delayLine.end(), D2 {});
        std::fill (box1.begin(), box1.end(), 1.0); std::fill (box2.begin(), box2.end(), 1.0);
        sum1 = sum2 = half; dPos = b1 = b2 = 0; qHead = qTail = 0; clock = 0; env = 1.0;
        detector.reset();
    }

    void set (double ceilingDb, double releaseMs)
    {
        ceiling = dbToGain (ceilingDb - 0.24);          // Reserve: Schätzfehler + Überschwinger durch die bewegte Verstärkung
        rel = 1.0 - std::exp (-1000.0 / (std::max (1.0, releaseMs) * fs));
    }

    D2 process (D2 x, double& reductionDb)
    {
        const double pk = detector.tick (x);
        const double need = pk > ceiling ? ceiling / pk : 1.0;

        // gleitendes Minimum über das Fenster (monotone Schlange)
        const int cap = (int) minQueue.size();
        while (qTail != qHead && minQueue[(size_t) ((qTail - 1 + cap) % cap)].second >= need) qTail = (qTail - 1 + cap) % cap;
        minQueue[(size_t) qTail] = { clock, need }; qTail = (qTail + 1) % cap;
        // Rohsamples werden sofort erkannt, interpolierte Spitzen um "delay" später: das Fenster deckt beide ab
        while (minQueue[(size_t) qHead].first < clock - delayLen) qHead = (qHead + 1) % cap;
        ++clock;
        const double low = minQueue[(size_t) qHead].second;

        env = low < env ? low : env + (low - env) * rel;

        sum1 += env - box1[(size_t) b1]; box1[(size_t) b1] = env; if (++b1 >= half) { b1 = 0; sum1 = 0; for (double v : box1) sum1 += v; }
        const double s1 = sum1 / half;
        sum2 += s1 - box2[(size_t) b2]; box2[(size_t) b2] = s1; if (++b2 >= half) { b2 = 0; sum2 = 0; for (double v : box2) sum2 += v; }
        const double g = std::min (1.0, sum2 / half);

        std::swap (x, delayLine[(size_t) dPos]);
        if (++dPos >= delayLen) dPos = 0;
        reductionDb = -gainToDb (g);
        return x * D2 (g);
    }

private:
    double fs = 48000.0, ceiling = 1.0, rel = 0.001, env = 1.0, sum1 = 0.0, sum2 = 0.0;
    int half = 48, window = 96, delayLen = 102, dPos = 0, b1 = 0, b2 = 0, qHead = 0, qTail = 0;
    int64_t clock = 0;
    TruePeakDetector detector;
    std::vector<D2> delayLine;
    std::vector<std::pair<int64_t, double>> minQueue;
    std::vector<double> box1, box2;
};
} // namespace mr
