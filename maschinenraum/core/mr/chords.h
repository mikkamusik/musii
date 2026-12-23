// LOT: Akkorderkennung – Obertöne abtragen, Töne sammeln, Schablonen vergleichen
#pragma once
#include "fft.h"
#include "filters.h"
#include "pitch.h"

namespace mr
{
struct ChordType { const char* suffix; std::vector<int> tones; double bias; };

inline const std::vector<ChordType>& chordTypes()
{
    static const std::vector<ChordType> t
    {
        { "",      { 0, 4, 7 },     0.030 }, { "m",     { 0, 3, 7 },     0.030 },
        { "dim",   { 0, 3, 6 },     0.0   }, { "aug",   { 0, 4, 8 },     0.0   },
        { "sus2",  { 0, 2, 7 },    -0.005 }, { "sus4",  { 0, 5, 7 },     0.0   },
        { "7",     { 0, 4, 7, 10 }, 0.0   }, { "maj7",  { 0, 4, 7, 11 }, 0.0   },
        { "m7",    { 0, 3, 7, 10 }, 0.005 }, { "m7b5",  { 0, 3, 6, 10 }, 0.0   },
        { "dim7",  { 0, 3, 6, 9 },  0.0   }, { "mMaj7", { 0, 3, 7, 11 },-0.01  },
        { "add9",  { 0, 2, 4, 7 },  0.0   }, { "madd9", { 0, 2, 3, 7 },  0.0   },
        { "6",     { 0, 4, 7, 9 }, -0.01  }, { "m6",    { 0, 3, 7, 9 }, -0.01  },
        { "5",     { 0, 7 },       -0.02  },
    };
    return t;
}

struct ChordResult
{
    bool valid = false;
    int root = 0, type = 0, bass = 0;
    double score = 0.0;
    std::array<float, 12> chroma {};

    std::string name() const
    {
        if (! valid) return {};
        std::string s = std::string (noteName (root)) + chordTypes()[(size_t) type].suffix;
        if (bass != root) s += std::string ("/") + noteName (bass);
        return s;
    }
    bool same (const ChordResult& o) const { return valid == o.valid && root == o.root && type == o.type && bass == o.bass; }
};

/** Wie gut ein Akkord zu den Tonklassen c passt. */
inline double chordScore (const std::array<double, 12>& c, double total, int root, int type, int bassClass)
{
    const auto& ty = chordTypes()[(size_t) type]; double in = 0.0, weakest = 1.0;
    for (int x : ty.tones) { const double v = c[(size_t) ((root + x) % 12)]; in += v; weakest = std::min (weakest, v); }
    return in / total * 0.62 + (in / (double) ty.tones.size()) * 0.30 + weakest * 0.20 + ty.bias + (root == bassClass ? 0.055 : 0.0);
}

/** Bestimmt aus gewichteten Tonklassen den passendsten Akkord. */
inline ChordResult matchChord (const std::array<double, 12>& weight, int bassClass)
{
    ChordResult best;
    double peak = 0.0;
    for (double w : weight) peak = std::max (peak, w);
    if (peak <= 0.0) return best;
    std::array<double, 12> c {};
    double total = 0.0;
    for (size_t i = 0; i < 12; ++i) { c[i] = std::sqrt (weight[i] / peak); total += c[i]; best.chroma[i] = (float) c[i]; }

    best.score = -1.0e9;
    const auto& types = chordTypes();
    for (int r = 0; r < 12; ++r)
        for (int t = 0; t < (int) types.size(); ++t)
        {
            const double s = chordScore (c, total, r, t, bassClass);
            if (s > best.score) { best.score = s; best.root = r; best.type = t; }
        }
    best.bass = bassClass;
    // Ein fremder Basston zählt nur als Slash-Akkord, wenn er wirklich da ist
    if (c[(size_t) bassClass] < 0.3) best.bass = best.root;
    best.valid = best.score > 0.72;
    return best;
}

class ChordDetector
{
public:
    static constexpr int order = 13, fftSize = 1 << order;

    ChordDetector() : fft (order) {}

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        decim = std::max (1, (int) std::floor (fs / 11000.0)); rate = fs / decim;
        aa1.set (rate * 0.40, 0.5412, fs); aa2.set (rate * 0.40, 1.3066, fs);
        window = std::min (fftSize, (int) (rate * 0.5));
        hann = hannWindow (window);
        ring.assign ((size_t) fftSize, 0.0f);
        hop = (int) (rate * 0.07);
        reset();
    }

    void reset()
    {
        aa1.reset(); aa2.reset(); std::fill (ring.begin(), ring.end(), 0.0f);
        wp = 0; phase = 0; since = 0; pendingCount = 0; current = {}; pending = {}; history.clear(); silence = 0;
    }

    /** Ein Mono-Sample. true = neue Analyse liegt vor. */
    bool push (double x)
    {
        aa1.tick (x); aa2.tick (aa1.lp);
        if (++phase < decim) return false;
        phase = 0;
        ring[(size_t) wp] = (float) aa2.lp; wp = (wp + 1) & (fftSize - 1);
        if (++since < hop) return false;
        since = 0;
        settle (analyse());
        return true;
    }

    const ChordResult& chord() const                      { return current; }
    const std::vector<ChordResult>& progression() const   { return history; }
    void clearProgression()                               { history.clear(); }

    /** Einzelanalyse des aktuellen Fensters. */
    ChordResult analyse()
    {
        spec.assign ((size_t) fftSize, {});
        double energy = 0.0;
        for (int i = 0; i < window; ++i)
        {
            const float v = ring[(size_t) ((wp - window + i + fftSize) & (fftSize - 1))] * hann[(size_t) i];
            spec[(size_t) i] = v; energy += (double) v * v;
        }
        if (energy / window < 1.0e-7) return {};
        fft.forward (spec.data());

        const int half = fftSize / 2;
        mag.resize ((size_t) half);
        for (int i = 0; i < half; ++i) mag[(size_t) i] = std::abs (spec[(size_t) i]);

        // Nur Spitzen zählen: Rauschen und Fensterflanken fallen heraus
        peaks.clear();
        double top = 0.0;
        for (int i = 3; i < half - 2; ++i)
        {
            const double m = mag[(size_t) i];
            if (m > mag[(size_t) i - 1] && m >= mag[(size_t) i + 1] && m > mag[(size_t) i - 2] && m > mag[(size_t) i + 2])
            {
                const double a = std::log (mag[(size_t) i - 1] + 1e-12), b = std::log (m + 1e-12), c = std::log (mag[(size_t) i + 1] + 1e-12);
                const double d = clamp (0.5 * (a - c) / (a - 2 * b + c - 1e-12), -0.5, 0.5);
                const double hz = (i + d) * rate / fftSize;
                if (hz < 38.0 || hz > 4200.0) continue;
                peaks.push_back ({ hzToNote (hz), m }); top = std::max (top, m);
            }
        }
        if (peaks.empty()) return {};
        // Kompression hebt leise Akkordtöne gegen laute Grundtöne an
        std::vector<Peak> p;
        for (auto& k : peaks) if (k.amp > top * 0.012) p.push_back ({ k.note, std::pow (k.amp / top, 0.6) });

        // Stimmung des Materials schätzen (Abweichung vom 440-Hz-Raster)
        std::complex<double> tune;
        for (auto& k : p) tune += k.amp * std::polar (1.0, kTwoPi * k.note);
        const double detune = std::arg (tune) / kTwoPi;

        std::array<double, 12> classes {};
        int lowest = 127; double lowestAmp = 0.0, firstSal = 0.0;
        for (int iter = 0; iter < 7; ++iter)
        {
            double bestS = 0.0; int bestN = -1;
            for (int n = 28; n <= 84; ++n)
            {
                const double s = salience (p, n + detune);
                if (s > bestS) { bestS = s; bestN = n; }
            }
            if (bestN < 0) break;
            if (iter == 0) firstSal = bestS;
            if (bestS < firstSal * 0.24) break;
            classes[(size_t) (bestN % 12)] = std::max (classes[(size_t) (bestN % 12)], bestS);
            if (bestN < lowest && bestS > firstSal * 0.3) { lowest = bestN; lowestAmp = bestS; }
            remove (p, bestN + detune);
        }
        (void) lowestAmp;
        return lowest == 127 ? ChordResult {} : matchChord (classes, lowest % 12);
    }

private:
    struct Peak { double note, amp; };

    static double harmonicOffset (int h) { static const double o[] = { 0, 12, 19.01955, 24, 27.86314, 31.01955, 33.68826, 36, 38.0391, 39.86314 }; return o[h - 1]; }

    static double at (const std::vector<Peak>& p, double note)
    {
        double v = 0.0;
        for (const auto& k : p)
        {
            const double d = std::abs (k.note - note);
            if (d < 0.45) v = std::max (v, k.amp * (d < 0.25 ? 1.0 : 1.0 - (d - 0.25) * 4.0));
        }
        return v;
    }

    static double salience (const std::vector<Peak>& p, double note)
    {
        const double f = at (p, note);
        if (f < 0.04) return 0.0;                                   // ohne Grundton kein Ton: verhindert Suboktaven
        double s = f, w = 0.62;
        for (int h = 2; h <= 6; ++h, w *= 0.72) s += w * std::min (at (p, note + harmonicOffset (h)), f * 1.6);
        return s;
    }

    static void remove (std::vector<Peak>& p, double note)
    {
        const double f = at (p, note);
        for (int h = 1; h <= 10; ++h)
            for (auto& k : p)
                if (std::abs (k.note - (note + harmonicOffset (h))) < 0.45)
                    k.amp = std::max (0.0, k.amp - (h == 1 ? 1.0e9 : f * std::pow ((double) h, -0.55) * 1.05));
    }

    void settle (const ChordResult& r)
    {
        current.chroma = r.chroma;
        int klassen = 0; for (float x : r.chroma) klassen += x > 0.15f;
        if (! r.valid || klassen < 3) { if (++silence > 14) { current.valid = false; pendingCount = 0; } return; }
        silence = 0;
        if (current.valid && (r.root != current.root || r.type != current.type))
        {   // Der laufende Akkord bleibt stehen, bis ein anderer deutlich besser passt
            std::array<double, 12> c {}; double total = 1.0e-9;
            for (size_t i = 0; i < 12; ++i) { c[i] = r.chroma[i]; total += c[i]; }
            if (r.score < chordScore (c, total, current.root, current.type, r.bass) + 0.04) { pendingCount = 0; return; }
        }
        if (r.same (pending)) ++pendingCount; else { pending = r; pendingCount = 1; }
        if (pendingCount >= 3 && ! r.same (current))
        {
            current = r;
            if (history.empty() || ! history.back().same (r)) history.push_back (r);
            if (history.size() > 16) history.erase (history.begin());
        }
    }

    double fs = 48000.0, rate = 12000.0;
    int decim = 4, window = 6000, hop = 800, wp = 0, phase = 0, since = 0, pendingCount = 0, silence = 0;
    Svf<double> aa1, aa2;
    Fft<double> fft;
    std::vector<float> ring, hann;
    std::vector<std::complex<double>> spec;
    std::vector<double> mag;
    std::vector<Peak> peaks;
    ChordResult current, pending;
    std::vector<ChordResult> history;
};
} // namespace mr
