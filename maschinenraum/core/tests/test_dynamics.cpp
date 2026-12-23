// Misst Filter, Weichen, Oversampling, Clipper, Limiter und Lautheit
#include "../mr/clipper.h"
#include "../mr/loudness.h"
#include "../mr/fft.h"
#include "check.h"
using namespace mr;

static double analogBell (double f, double f0, double q, double g)
{
    const double A = std::sqrt (dbToGain (g)), x = f / f0;
    const std::complex<double> s (0, x);
    return std::abs ((s * s + s * A / q + 1.0) / (s * s + s / (A * q) + 1.0));
}
static double analogShelf (bool low, double f, double f0, double q, double g)
{
    const double A = std::sqrt (dbToGain (g)), sA = std::sqrt (A);
    const std::complex<double> s (0, f / f0);
    const auto hi = A * s * s + sA / q * s + 1.0, lo = s * s + sA / q * s + A;
    return std::abs (low ? A * lo / hi : A * hi / lo);
}

static void filters()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        double worstBell = 0, worstShelf = 0, worstRbjBell = 0;
        for (double f0 : { 50.0, 500.0, 5000.0, 10000.0, 16000.0 })
            for (double g : { -12.0, -6.0, 6.0, 12.0 })
                for (double q : { 0.7, 2.0, 6.0 })
                {
                    const auto c = design::bell (f0, q, g, fs);
                    BiquadCoefs rbj;
                    { const double A = std::pow (10, g / 40), w = kTwoPi * f0 / fs, al = std::sin (w) / (2 * q), a0 = 1 + al / A;
                      rbj = { (1 + al * A) / a0, -2 * std::cos (w) / a0, (1 - al * A) / a0, -2 * std::cos (w) / a0, (1 - al / A) / a0 }; }
                    for (double f = 20; f <= 20000; f *= 1.03)
                    {
                        const double ref = gainToDb (analogBell (f, f0, q, g));
                        worstBell = std::max (worstBell, std::abs (gainToDb (c.magnitude (kTwoPi * f / fs)) - ref));
                        worstRbjBell = std::max (worstRbjBell, std::abs (gainToDb (rbj.magnitude (kTwoPi * f / fs)) - ref));
                    }
                }
        for (bool low : { true, false })
            for (double f0 : { 80.0, 400.0, 3000.0, 8000.0, 12000.0, 16000.0 })
                for (double g : { -12.0, -4.0, 4.0, 12.0 })
                {
                    const auto c = design::shelf (low, f0, 0.7071, g, fs);
                    for (double f = 20; f <= 20000; f *= 1.03)
                        worstShelf = std::max (worstShelf, std::abs (gainToDb (c.magnitude (kTwoPi * f / fs)) - gainToDb (analogShelf (low, f, f0, 0.7071, g))));
                }
        check (worstBell < 1.0,  "Glocke folgt dem analogen Vorbild bei " + num (fs, 0) + " Hz: max. Abweichung " + num (worstBell) + " dB (bilinear: " + num (worstRbjBell) + " dB)");
        check (worstShelf < 1.5, "Regal folgt dem analogen Vorbild bei " + num (fs, 0) + " Hz: max. Abweichung " + num (worstShelf) + " dB");
    }
    for (int slope : { 6, 12, 18, 24, 36, 48, 72, 96 })
    {
        CutCascade hp, lp; hp.set (true, 200, slope, 0.7071, 48000); lp.set (false, 1000, slope, 0.7071, 48000);
        auto db = [] (const CutCascade& c, double f) { return 20.0 * std::log10 (c.magnitude (kTwoPi * f / 48000)); };
        const double corner = db (hp, 200), oct = db (hp, 50) - db (hp, 25), lpOct = db (lp, 2000) - db (lp, 4000);
        check (std::abs (corner + 3.01) < 0.15 && std::abs (oct - slope) < 0.6 && std::abs (lpOct - slope) < 1.2,
               "Flanke " + std::to_string (slope) + " dB/Okt: Ecke " + num (corner) + " dB, Hochpass " + num (oct) + ", Tiefpass " + num (lpOct) + " dB/Okt");
    }
}

static void crossovers()
{
    ThreeBand<D2> tb; tb.set (120, 2500, 48000);
    const int n = 1 << 15;
    std::vector<std::complex<double>> h ((size_t) n);
    for (int i = 0; i < n; ++i) { D2 a, b, c; tb.split (D2 (i == 0 ? 1.0 : 0.0), a, b, c); h[(size_t) i] = (a + b + c).l; }
    Fft<double> fft (15); fft.forward (h.data());
    double lo = 1e9, hi = -1e9;
    for (int k = (int) (20.0 * n / 48000); k < n / 2; ++k) { const double d = gainToDb (std::abs (h[(size_t) k])); lo = std::min (lo, d); hi = std::max (hi, d); }
    check (hi - lo < 0.01, "Drei-Band-Weiche summiert flach: Welligkeit " + num (hi - lo, 4) + " dB");
}

static std::vector<double> spectrumDb (const std::vector<double>& x, int order)
{
    const int n = 1 << order; Fft<double> fft (order);
    std::vector<std::complex<double>> d ((size_t) n);
    double wsum = 0;
    for (int i = 0; i < n; ++i)
    {   // Blackman-Harris, 4 Terme
        const double t = kTwoPi * i / n, w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        d[(size_t) i] = x[x.size() - (size_t) n + (size_t) i] * w; wsum += w;
    }
    fft.forward (d.data());
    std::vector<double> m ((size_t) n / 2);
    for (int i = 0; i < n / 2; ++i) m[(size_t) i] = gainToDb (2.0 * std::abs (d[(size_t) i]) / wsum, -200);
    return m;
}

static void oversampling()
{
    for (bool lin : { false, true })
        for (int st = 1; st <= 6; ++st)
        {
            Oversampler os; os.prepare (st, lin);
            // Durchlassband + Laufzeit mit unverändertem Signal
            double worst = 0;
            for (double f : { 100.0, 1000.0, 10000.0, 18000.0, 20000.0 })
            {
                os.reset(); double e = 0, eo = 0;
                for (int i = 0; i < 12000; ++i)
                {
                    const double x = std::sin (kTwoPi * f * i / 48000);
                    const double y = os.process (D2 (x), [] (D2 v) { return v; }).l;
                    if (i > 4000) { e += x * x; eo += y * y; }
                }
                worst = std::max (worst, std::abs (10 * std::log10 (eo / e)));
            }
            // Laufzeit prüfen
            os.reset(); double err = 0, ref = 0; const int L = os.latencySamples();
            for (int i = 0; i < 6000; ++i)
            {
                const double y = os.process (D2 (std::sin (kTwoPi * 200.0 * i / 48000)), [] (D2 v) { return v; }).l;
                if (i > 3000) { const double x = std::sin (kTwoPi * 200.0 * (i - L) / 48000); err += (x - y) * (x - y); ref += x * x; }
            }
            check (worst < 0.05 && 10 * std::log10 (err / ref) < (lin ? -90 : -35),
                   std::string (lin ? "linearphasig " : "minimalphasig ") + std::to_string (1 << st) + "x: Durchlass bis 20 kHz " + num (worst, 4) + " dB, Laufzeit " + std::to_string (L) + " Samples, Restfehler " + num (10 * std::log10 (err / ref + 1e-30), 0) + " dB");
        }

    // Aliasing: 5 kHz Sinus, 12 dB in die harte Kante
    double prev = 0;
    for (int st = 0; st <= 6; ++st)
    {
        MultibandClipper c; c.prepare (48000, st, false);
        ClipperParams p; p.inputDb = 12; p.thresholdDb = 0; c.setParams (p);
        const int n = 1 << 15; std::vector<double> y; double cut = 0;
        const double f = 48000.0 * 3413 / 32768.0;           // liegt exakt auf einem FFT-Bin
        for (int i = 0; i < n + 8192; ++i) y.push_back (c.process (D2 (std::sin (kTwoPi * f * i / 48000)), cut).l);
        const auto m = spectrumDb (y, 15);
        double alias = -200;
        for (int k = 40; k < 32768 / 2 - 8; ++k)
        {
            bool harm = false;
            for (int h = 1; h * 3413 < 16384; ++h) if (std::abs (k - h * 3413) < 6) harm = true;
            if (! harm) alias = std::max (alias, m[(size_t) k]);
        }
        if (st == 0) prev = alias;
        else check (alias < prev - 3 || alias < -100, "Aliasing bei " + std::to_string (1 << st) + "x: " + num (alias, 1) + " dBFS (ohne Oversampling " + num (prev, 1) + ")");
    }
}

static void clipping()
{
    for (auto s : { ClipShape::hart, ClipShape::knie, ClipShape::rund, ClipShape::stufe, ClipShape::roehre })
    {
        bool bounded = true, mono = true, unity = true;
        for (double a : { 0.0, 0.35, 1.0 })
        {
            double last = -10;
            for (double x = -8; x <= 8; x += 0.001) { const double y = clipCurve (s, x, a); bounded &= std::abs (y) <= 1.0 + 1e-12; mono &= y >= last - 1e-12; last = y; }
            unity &= std::abs (clipCurve (s, 0.001, a) / 0.001 - 1.0) < 0.01;
        }
        check (bounded && mono && unity, "Kennlinie " + std::to_string ((int) s) + ": begrenzt, monoton, Verstaerkung 1 bei kleinen Pegeln");
    }
    // Mischung 0 % und Delta müssen sich exakt ergänzen
    MultibandClipper wet, delta, dry; ClipperParams p; p.inputDb = 9; p.thresholdDb = -3; p.multiband = true;
    for (auto* c : { &wet, &delta, &dry }) c->prepare (48000, 3, true);
    wet.setParams (p); p.delta = true; delta.setParams (p); p.delta = false; p.mix = 0; dry.setParams (p);
    Rng r (7); double worst = 0, cut;
    for (int i = 0; i < 20000; ++i) { const D2 x (r.bi() * 0.7, r.bi() * 0.7); const D2 a = wet.process (x, cut), b = delta.process (x, cut), c = dry.process (x, cut); worst = std::max (worst, maxAbs (a + b - c)); }
    check (worst < 1e-9, "Delta + bearbeitetes Signal = Original (Fehler " + num (gainToDb (worst), 0) + " dB)");
}

static double truePeak16 (const std::vector<double>& x)
{   // unabhängige Referenz: 16-fach mit langem Fenster-Sinc
    double pk = 0; const int T = 32;
    for (size_t i = (size_t) T; i + (size_t) T < x.size(); ++i)
        for (int ph = 0; ph < 16; ++ph)
        {
            double a = 0; const double fr = ph / 16.0;
            if (std::abs (x[i]) < 0.5 && std::abs (x[i + 1]) < 0.5) break;
            for (int k = -T + 1; k <= T; ++k) { const double t = fr - k; const double s = std::abs (t) < 1e-9 ? 1 : std::sin (kPi * t) / (kPi * t); a += x[(size_t) ((long) i + k)] * s * (0.5 + 0.5 * std::cos (kPi * t / (T + 1))); }
            pk = std::max (pk, std::abs (a));
        }
    return gainToDb (pk);
}

static void limiter()
{
    double maxGr = 0, gr = 0, cut = 0;
    // Praxisfall: Kick + Rauschen hart in die Kante gefahren, danach der Limiter
    {
        MultibandClipper c; c.prepare (48000, 3, false); ClipperParams p; p.inputDb = 10; p.thresholdDb = 0; c.setParams (p);
        TruePeakLimiter lim; lim.prepare (48000, 2.0); lim.set (-1.0, 80);
        Rng r (3); std::vector<double> y; double ph = 0;
        for (int i = 0; i < 96000; ++i)
        {
            const double t = (i % 22154) / 48000.0;                         // 130 BPM
            ph += kTwoPi * (50 + 250 * std::exp (-t * 35)) / 48000;
            const double x = std::sin (ph) * std::exp (-t * 6) + 0.5 * r.bi() * std::exp (-std::fmod (t, 0.115) * 40);
            y.push_back (lim.process (c.process (D2 (x), cut), gr).l); maxGr = std::max (maxGr, gr);
        }
        const double tp = truePeak16 (y);
        check (tp <= -0.95 && tp > -1.4, "Limiter haelt -1.0 dBTP nach dem Clipper: gemessen " + num (tp) + " dBTP bei bis zu " + num (maxGr, 1) + " dB Absenkung");
    }
    // Extremfall: Rauschen bis Nyquist mit 13 dB Uebersteuerung
    TruePeakLimiter lim; lim.prepare (48000, 2.0); lim.set (-1.0, 80);
    {
        Rng r (3); std::vector<double> y; double lp = 0; maxGr = 0;
        for (int i = 0; i < 96000; ++i)
        {
            lp += 0.5 * (r.bi() - lp);
            const double x = lp * 2.2 + (i % 12000 < 60 ? 2.5 * std::sin (i * 1.57) : 0);
            y.push_back (lim.process (D2 (x), gr).l); maxGr = std::max (maxGr, gr);
        }
        const double tp = truePeak16 (y);
        check (tp <= -0.6, "Extremfall Rauschen bis Nyquist: " + num (tp) + " dBTP bei " + num (maxGr, 1) + " dB Absenkung");
    }
    // unter der Decke bleibt das Signal unangetastet
    lim.reset(); double worst = 0; std::vector<double> in;
    for (int i = 0; i < 20000; ++i) { in.push_back (0.5 * std::sin (kTwoPi * 997 * i / 48000)); const double o = lim.process (D2 (in.back()), gr).l; if (i >= lim.latencySamples()) worst = std::max (worst, std::abs (o - in[(size_t) (i - lim.latencySamples())])); }
    check (worst < 1e-9, "Limiter ist unterhalb der Decke bitgenau durchlaessig");
}

static void loudness()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        LoudnessMeter m; m.prepare (fs);
        for (int i = 0; i < (int) fs * 10; ++i) m.push (D2 (dbToGain (-23.0) * std::sin (kTwoPi * 997.0 * i / fs)));
        check (std::abs (m.integratedLufs() + 23.0) < 0.1 && std::abs (m.shortTermLufs() + 23.0) < 0.1, "997 Hz stereo bei -23 dBFS (" + num (fs, 0) + " Hz): " + num (m.integratedLufs()) + " LUFS");
    }
    LoudnessMeter g; g.prepare (48000);        // EBU Tech 3341, Fall 3: Gating
    for (auto [db, sec] : { std::pair { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 } })
        for (int i = 0; i < (int) (48000 * sec); ++i) g.push (D2 (dbToGain (db) * std::sin (kTwoPi * 997.0 * i / 48000)));
    check (std::abs (g.integratedLufs() + 23.0) < 0.1, "EBU-Gating-Fall (-36/-23/-36): " + num (g.integratedLufs()) + " LUFS");
    LoudnessMeter t; t.prepare (48000);        // fs/4-Sinus mit 45 Grad: Samples -3 dB, wahrer Peak 0 dB
    for (int i = 0; i < 48000; ++i) t.push (D2 (dbToGain (-6.0) * std::sin (kTwoPi * 0.25 * i + kPi / 4)));
    check (std::abs (t.truePeakDb() + 6.0) < 0.3, "True Peak fs/4, 45 Grad: " + num (t.truePeakDb()) + " dBTP (Soll -6.0)");
}

static void all() { filters(); crossovers(); oversampling(); clipping(); limiter(); loudness(); }
TEST_MAIN ("Dynamik und Filter", all)
