// Lautheit nach ITU-R BS.1770-4 / EBU R128: Momentan, Kurzzeit, Integriert, True Peak
#pragma once
#include "filters.h"
#include "clipper.h"

namespace mr
{
class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // K-Bewertung, aus den analogen Kenngrößen für jede Abtastrate berechnet
        {
            const double K = std::tan (kPi * 1681.974450955533 / fs), Q = 0.7071752369554196;
            const double Vh = std::pow (10.0, 3.999843853973347 / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            pre = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                    2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        }
        {
            const double K = std::tan (kPi * 38.13547087602444 / fs), Q = 0.5003270373238773;
            const double a0 = 1.0 + K / Q + K * K;
            rlb = { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        }
        hop = (int) std::lround (fs * 0.1);
        reset();
    }

    void reset()
    {
        s1.reset(); s2.reset(); acc = 0.0; count = 0; filled = 0; idx = 0;
        blocks.fill (0.0); histogram.fill (0); histEnergy.fill (0.0);
        momentary = shortTerm = integrated = -144.0; tp = 0.0; det.reset();
    }

    void push (D2 x)
    {
        tp = std::max (tp, det.tick (x));
        const D2 k = s2.tick (s1.tick (x, pre), rlb);
        acc += k.l * k.l + k.r * k.r;
        if (++count < hop) return;

        blocks[(size_t) idx] = acc / hop; idx = (idx + 1) % 30; filled = std::min (30, filled + 1);
        acc = 0.0; count = 0;
        const double m = mean (4);
        momentary = toLufs (m);
        shortTerm = toLufs (mean (30));
        if (filled >= 4 && momentary > -70.0)
        {
            const int bin = clamp ((int) std::floor ((momentary + 70.0) * 10.0), 0, bins - 1);
            ++histogram[(size_t) bin]; histEnergy[(size_t) bin] += m;
            integrated = gated();
        }
    }

    double momentaryLufs() const  { return momentary; }
    double shortTermLufs() const  { return shortTerm; }
    double integratedLufs() const { return integrated; }
    double truePeakDb() const     { return gainToDb (tp); }

private:
    static constexpr int bins = 1000;
    static double toLufs (double e) { return e <= 1.0e-15 ? -144.0 : -0.691 + 10.0 * std::log10 (e); }

    double mean (int n) const
    {
        const int k = std::min (n, filled);
        if (k == 0) return 0.0;
        double s = 0.0;
        for (int i = 0; i < k; ++i) s += blocks[(size_t) ((idx - 1 - i + 30) % 30)];
        return s / k;
    }

    double gated() const
    {
        auto energyFrom = [&] (int from)
        {
            double e = 0.0; int64_t n = 0;
            for (int i = from; i < bins; ++i) { e += histEnergy[(size_t) i]; n += histogram[(size_t) i]; }
            return n > 0 ? e / (double) n : 0.0;
        };
        const double abs = toLufs (energyFrom (0));
        const int rel = clamp ((int) std::ceil ((abs - 10.0 + 70.0) * 10.0), 0, bins - 1);
        return toLufs (energyFrom (rel));
    }

    double fs = 48000.0, acc = 0.0, momentary = -144.0, shortTerm = -144.0, integrated = -144.0, tp = 0.0;
    int hop = 4800, count = 0, filled = 0, idx = 0;
    BiquadCoefs pre, rlb;
    BiquadState<D2> s1, s2;
    std::array<double, 30> blocks {};
    std::array<int64_t, bins> histogram {};
    std::array<double, bins> histEnergy {};
    TruePeakDetector det;
};
} // namespace mr
