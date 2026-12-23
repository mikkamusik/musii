// Oversampling 1x..64x: minimalphasig (Polyphasen-Allpass) oder linearphasig (Halbband-FIR)
#pragma once
#include "basics.h"

namespace mr
{
namespace halfband
{
    /** Koeffizienten eines elliptischen Polyphasen-Halbbandfilters.
        transition = Breite des Übergangsbands, bezogen auf die hohe Abtastrate. */
    inline std::vector<double> allpassCoefs (int count, double transition)
    {
        double k = std::tan ((1.0 - transition * 2.0) * kPi / 4.0);
        k *= k;
        const double root = std::pow (1.0 - k * k, 0.25);
        const double e = 0.5 * (1.0 - root) / (1.0 + root), e4 = e * e * e * e;
        const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
        const int order = count * 2 + 1;

        std::vector<double> out;
        for (int c = 1; c <= count; ++c)
        {
            double num = 0.0, den = 0.0;
            for (int i = 0; i < 64; ++i)
            {
                const double t = std::pow (q, (double) i * (i + 1)) * std::sin ((2 * i + 1) * c * kPi / order) * ((i & 1) ? -1.0 : 1.0);
                num += t;
                if (std::abs (t) < 1.0e-60) break;
            }
            for (int i = 1; i < 64; ++i)
            {
                const double t = std::pow (q, (double) i * i) * std::cos (2 * i * c * kPi / order) * ((i & 1) ? -1.0 : 1.0);
                den += t;
                if (std::abs (t) < 1.0e-60) break;
            }
            const double w = num * std::pow (q, 0.25) / (den + 0.5), w2 = w * w;
            const double x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2);
            out.push_back ((1.0 - x) / (1.0 + x));
        }
        return out;
    }

    inline double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int i = 1; i < 60; ++i) { term *= (x * 0.5 / i) * (x * 0.5 / i); sum += term; if (term < sum * 1.0e-17) break; }
        return sum;
    }

    /** Ungerade Halbband-Taps (Mitte = 0.5, gerade Taps = 0). Rückgabe: h[1], h[3], h[5], ... */
    inline std::vector<double> firTaps (int pairs, double beta)
    {
        std::vector<double> t ((size_t) pairs);
        const double half = 2.0 * pairs;                 // Fensterrand liegt knapp hinter dem letzten Tap
        double sum = 0.0;
        for (int i = 0; i < pairs; ++i)
        {
            const double n = 2.0 * i + 1.0, r = n / half;
            t[(size_t) i] = std::sin (kPi * n * 0.5) / (kPi * n) * besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
            sum += 2.0 * t[(size_t) i];
        }
        for (auto& v : t) v *= 0.5 / sum;                // exakte Verstärkung 1 bei DC
        return t;
    }
} // namespace halfband

/** Eine Zweifach-Stufe, Verarbeitung stereo. */
class HalfbandStage
{
public:
    void prepareIir (int coefCount, double transition)
    {
        linear = false;
        const auto c = halfband::allpassCoefs (coefCount, transition);
        evenC.clear(); oddC.clear();
        for (size_t i = 0; i < c.size(); ++i) ((i & 1) ? oddC : evenC).push_back (c[i]);
        reset();
    }

    void prepareFir (int pairs, double beta)
    {
        linear = true;
        taps = halfband::firTaps (pairs, beta);
        const int need = 2 * pairs;
        histSize = 1; while (histSize < need + 2) histSize <<= 1;
        reset();
    }

    void reset()
    {
        for (auto* v : { &upE, &upO, &dnE, &dnO }) for (auto& s : *v) s = {};
        upE.assign (evenC.size(), {}); upO.assign (oddC.size(), {});
        dnE.assign (evenC.size(), {}); dnO.assign (oddC.size(), {});
        upHist.assign ((size_t) std::max (1, histSize), D2 {}); dnOdd = upHist; dnEven = upHist;
        upPos = dnPos = 0;
    }

    /** Verzögerung von Hin- und Rückweg zusammen, in Samples der hohen Rate (nur FIR). */
    int firRoundTrip() const { return linear ? 2 * (2 * (int) taps.size() - 1) : 0; }

    void up (D2 x, D2& a, D2& b)
    {
        if (! linear)
        {
            a = chain (x, evenC, upE); b = chain (x, oddC, upO);
            return;
        }
        const int P = (int) taps.size(), m = histSize - 1;
        upHist[(size_t) upPos] = x;
        D2 acc;
        for (int i = 0; i < P; ++i)
        {
            const D2 s = upHist[(size_t) ((upPos - (P - 1 - i)) & m)] + upHist[(size_t) ((upPos - (P + i)) & m)];
            acc += s * D2 (taps[(size_t) i]);
        }
        // Mittelpunkt liegt zwischen den Samples P-1 und P: erst gefilterter, dann verzögerter Wert
        a = acc * D2 (2.0);
        b = upHist[(size_t) ((upPos - (P - 1)) & m)];
        upPos = (upPos + 1) & m;
    }

    D2 down (D2 a, D2 b)
    {
        if (! linear)
            return (chain (b, evenC, dnE) + chain (a, oddC, dnO)) * D2 (0.5);

        const int P = (int) taps.size(), m = histSize - 1;
        dnEven[(size_t) dnPos] = a; dnOdd[(size_t) dnPos] = b;
        D2 acc = dnOdd[(size_t) ((dnPos - P) & m)] * D2 (0.5);
        for (int i = 0; i < P; ++i)
            acc += (dnEven[(size_t) ((dnPos - (P - 1 - i)) & m)] + dnEven[(size_t) ((dnPos - (P + i)) & m)]) * D2 (taps[(size_t) i]);
        dnPos = (dnPos + 1) & m;
        return acc;
    }

private:
    struct Ap { D2 x, y; };

    static D2 chain (D2 v, const std::vector<double>& c, std::vector<Ap>& s)
    {
        for (size_t i = 0; i < c.size(); ++i)
        {
            const D2 y = (v - s[i].y) * D2 (c[i]) + s[i].x;
            s[i].x = v; s[i].y = y; v = y;
        }
        return v;
    }

    bool linear = false;
    std::vector<double> evenC, oddC, taps;
    std::vector<Ap> upE, upO, dnE, dnO;
    std::vector<D2> upHist, dnOdd, dnEven;
    int histSize = 1, upPos = 0, dnPos = 0;
};

/** Kaskade aus bis zu sechs Stufen. process() ruft fn(D2) -> D2 mit der hohen Rate auf. */
class Oversampler
{
public:
    static constexpr int maxStages = 6;

    void prepare (int stageCount, bool linearPhase)
    {
        stages = clamp (stageCount, 0, maxStages);
        linear = linearPhase;
        // Die erste Stufe muss steil sein (Audioband endet knapp unter fs/2), danach wächst der Freiraum.
        static constexpr int    iirCount[] = { 12, 6, 4, 3, 3, 2 };
        static constexpr double iirTrans[] = { 0.0105, 0.10, 0.17, 0.21, 0.23, 0.24 };
        static constexpr int    firPairs[] = { 64, 14, 8, 6, 5, 5 };
        for (int i = 0; i < stages; ++i)
        {
            if (linear) st[(size_t) i].prepareFir (firPairs[i], 10.5);
            else        st[(size_t) i].prepareIir (iirCount[i], iirTrans[i]);
        }
        pad = 0; latency = 0;
        if (linear && stages > 0)
        {
            // Gesamtlaufzeit in Samples der höchsten Rate, auf ganze Samples der Grundrate aufgefüllt
            const int factor = 1 << stages;
            int total = 0;
            for (int i = 0; i < stages; ++i) total += st[(size_t) i].firRoundTrip() * (factor >> (i + 1));
            pad = (factor - total % factor) % factor;
            latency = (total + pad) / factor;
        }
        else if (stages > 0)
            latency = measureIirDelay();
        padLine.assign ((size_t) std::max (1, pad), D2 {});
        reset();
    }

    void reset()
    {
        for (auto& s : st) s.reset();
        std::fill (padLine.begin(), padLine.end(), D2 {});
        padPos = 0;
    }

    int factor() const         { return 1 << stages; }
    int latencySamples() const { return latency; }

    template <class Fn>
    D2 process (D2 x, Fn&& fn)
    {
        std::array<D2, 64> buf;
        buf[0] = x;
        int n = 1;
        for (int s = 0; s < stages; ++s)
        {
            for (int i = n - 1; i >= 0; --i) upTmp[(size_t) i] = buf[(size_t) i];
            for (int i = 0; i < n; ++i) st[(size_t) s].up (upTmp[(size_t) i], buf[(size_t) (2 * i)], buf[(size_t) (2 * i + 1)]);
            n <<= 1;
        }
        for (int i = 0; i < n; ++i)
        {
            D2 v = fn (buf[(size_t) i]);
            if (pad > 0) { std::swap (v, padLine[(size_t) padPos]); if (++padPos >= pad) padPos = 0; }
            buf[(size_t) i] = v;
        }
        for (int s = stages - 1; s >= 0; --s)
        {
            n >>= 1;
            for (int i = 0; i < n; ++i) buf[(size_t) i] = st[(size_t) s].down (buf[(size_t) (2 * i)], buf[(size_t) (2 * i + 1)]);
        }
        return buf[0];
    }

private:
    int measureIirDelay()
    {
        // Gruppenlaufzeit im Bassbereich über den Schwerpunkt der Impulsantwort
        reset();
        const int savedPad = pad; pad = 0;
        double sum = 0.0, moment = 0.0;
        for (int i = 0; i < 4096; ++i)
        {
            const double y = process (D2 (i == 0 ? 1.0 : 0.0), [] (D2 v) { return v; }).l;
            sum += y; moment += y * i;
        }
        pad = savedPad;
        return (int) std::lround (sum != 0.0 ? moment / sum : 0.0);
    }

    std::array<HalfbandStage, maxStages> st;
    std::array<D2, 64> upTmp {};
    std::vector<D2> padLine;
    int stages = 0, pad = 0, padPos = 0, latency = 0;
    bool linear = false;
};
} // namespace mr
