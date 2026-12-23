// LOT: Grundton von Kick, 808 und Bass – mit Cent-Genauigkeit
#pragma once
#include "filters.h"

namespace mr
{
inline const char* noteName (int midiNote)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((midiNote % 12) + 12) % 12];
}

struct RootResult
{
    bool valid = false;
    double hz = 0.0, cents = 0.0, confidence = 0.0;
    int note = 0;                // MIDI-Note
};

/** Sammelt das Signal dezimiert auf rund 4 kHz und schätzt daraus den Grundton (McLeod-Verfahren).
    Kicks mit Tonhöhenfahrt: ein Histogramm gewichtet stabile, laute Abschnitte, dadurch zählt der Ausklang. */
class RootDetector
{
public:
    static constexpr int histBins = 12 * 100 / 5;              // 5-Cent-Raster über eine Oktave

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        decim = std::max (1, (int) std::floor (fs / 4000.0));
        rate = fs / decim;
        aa1.set (rate * 0.36, 0.5412, fs); aa2.set (rate * 0.36, 1.3066, fs);
        frame = (int) (rate * 0.12);                            // 120 ms: drei Perioden bei 25 Hz
        hop = (int) (rate * 0.02);
        ring.assign ((size_t) frame * 2, 0.0f);
        reset();
    }

    void reset()
    {
        aa1.reset(); aa2.reset(); std::fill (ring.begin(), ring.end(), 0.0f);
        wp = 0; phase = 0; since = 0; filled = 0; hist.fill (0.0); octave.fill (0.0); lastPitch = 0.0; peakEnergy = 1.0e-9;
    }

    /** Ein Mono-Sample. Liefert true, wenn ein neues Teilergebnis vorliegt. */
    bool push (double x)
    {
        aa1.tick (x); aa2.tick (aa1.lp);
        if (++phase < decim) return false;
        phase = 0;
        ring[(size_t) wp] = (float) aa2.lp; wp = (wp + 1) % (int) ring.size();
        filled = std::min (filled + 1, (int) ring.size());
        if (++since < hop || filled < frame) return false;
        since = 0;
        analyse();
        return true;
    }

    RootResult result() const
    {
        RootResult r;
        double best = 0.0, total = 0.0; int bi = -1;
        for (int i = 0; i < histBins; ++i)
        {
            const double v = hist[(size_t) ((i + histBins - 1) % histBins)] + 2.0 * hist[(size_t) i] + hist[(size_t) ((i + 1) % histBins)];
            total += hist[(size_t) i];
            if (v > best) { best = v; bi = i; }
        }
        if (bi < 0 || total < 1.0e-3) return r;
        // Schwerpunkt um das Maximum: genauer als das Raster
        double num = 0.0, den = 0.0;
        for (int k = -3; k <= 3; ++k)
        {
            const size_t b = (size_t) ((bi + k + histBins) % histBins);
            num += hist[b] * (bi + k + centre[b]); den += hist[b];
        }
        const double semis = (num / den) * 12.0 / histBins;     // Halbtöne über C
        int bestOct = 0;
        for (int o = 1; o < (int) octave.size(); ++o) if (octave[(size_t) o] > octave[(size_t) bestOct]) bestOct = o;
        const double note = bestOct * 12.0 + semis;
        r.note = (int) std::lround (note);
        r.cents = (note - r.note) * 100.0;
        r.hz = noteToHz (note);
        r.confidence = clamp (den / total, 0.0, 1.0);
        r.valid = true;
        return r;
    }

private:
    void analyse()
    {
        const int N = frame;
        std::vector<float>& x = work; x.resize ((size_t) N);
        double e = 0.0;
        for (int i = 0; i < N; ++i) { x[(size_t) i] = ring[(size_t) ((wp - N + i + 2 * (int) ring.size()) % (int) ring.size())]; e += (double) x[(size_t) i] * x[(size_t) i]; }
        e /= N;
        peakEnergy = std::max (peakEnergy * 0.98, e);
        for (auto& h : hist) h *= 0.985;
        for (auto& o : octave) o *= 0.985;
        if (e < 1.0e-8 || e < peakEnergy * 0.002) { lastPitch = 0.0; return; }

        // normierte quadrierte Differenz (NSDF)
        const int minLag = std::max (2, (int) (rate / 420.0)), maxLag = std::min (N * 2 / 3, (int) (rate / 24.0));
        nsdf.assign ((size_t) maxLag + 2, 0.0);
        for (int lag = minLag - 1; lag <= maxLag + 1 && lag < N; ++lag)
        {
            double ac = 0.0, m = 0.0;
            for (int i = 0; i + lag < N; ++i) { const double a = x[(size_t) i], b = x[(size_t) (i + lag)]; ac += a * b; m += a * a + b * b; }
            nsdf[(size_t) lag] = m > 0.0 ? 2.0 * ac / m : 0.0;
        }
        double top = 0.0;
        for (int l = minLag; l <= maxLag; ++l) if (isPeak (l)) top = std::max (top, nsdf[(size_t) l]);
        if (top < 0.6) { lastPitch = 0.0; return; }
        for (int l = minLag; l <= maxLag; ++l)
            if (isPeak (l) && nsdf[(size_t) l] >= top * 0.94)
            {
                const double a = nsdf[(size_t) l - 1], b = nsdf[(size_t) l], c = nsdf[(size_t) l + 1];
                const double d = 0.5 * (a - c) / (a - 2.0 * b + c);
                add (hzToNote (rate / (l + d)), b, e);
                return;
            }
    }

    bool isPeak (int l) const { return nsdf[(size_t) l] > 0.0 && nsdf[(size_t) l] >= nsdf[(size_t) l - 1] && nsdf[(size_t) l] > nsdf[(size_t) l + 1]; }

    void add (double note, double clarity, double energy)
    {
        const double drift = lastPitch > 0.0 ? std::abs (note - lastPitch) : 0.5;
        lastPitch = note;
        const double stable = std::exp (-drift * drift / (2.0 * 0.12 * 0.12));      // Tonhöhenfahrten zählen kaum
        const double w = stable * std::pow (clarity, 4.0) * std::sqrt (energy / peakEnergy);
        if (w < 1.0e-4) return;
        double semis = note - 12.0 * std::floor (note / 12.0);
        const double pos = semis * histBins / 12.0;
        const int b = ((int) std::floor (pos + 0.5)) % histBins;
        const double off = pos - std::floor (pos + 0.5);
        const double old = hist[(size_t) b];
        centre[(size_t) b] = (centre[(size_t) b] * old + off * w) / (old + w);
        hist[(size_t) b] = old + w;
        // Oktave getrennt führen; Töne knapp unter C gehören zur nächsten Oktave
        const int oct = clamp ((int) std::floor ((note + (b == 0 && semis > 6.0 ? 0.5 : 0.0)) / 12.0), 0, 10);
        octave[(size_t) oct] += w;
    }

    double fs = 48000.0, rate = 4000.0, lastPitch = 0.0, peakEnergy = 1.0e-9;
    int decim = 12, frame = 480, hop = 80, wp = 0, phase = 0, since = 0, filled = 0;
    Svf<double> aa1, aa2;
    std::vector<float> ring, work;
    std::vector<double> nsdf;
    std::array<double, (size_t) histBins> hist {}, centre {};
    std::array<double, 11> octave {};
};
} // namespace mr
