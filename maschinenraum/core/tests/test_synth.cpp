// Synth-Engine: Tonhöhe, Aliasing, Hüllkurven, Filter, Effekte, Stabilität, Rechenlast
#include <chrono>
#include <cstdlib>
#include "../mr/synth.h"
#include "check.h"
using namespace mr;

struct Rig
{
    SynthEngine e; std::vector<float> L, R; double fs; Transport t;
    explicit Rig (double sr = 48000) : fs (sr)
    {
        set ("g_toleranz", 0); set ("z_an", 0); set ("g_anschlag", 0); set ("h1_s", 1); set ("o1_breite", 0); set ("g_pegel", 0); set ("f1_mix", 0);
        e.prepare (sr);
    }
    Rig& set (const std::string& id, float v)
    {
        const int i = sy::indexOf (id); if (i < 0) { std::printf ("unbekannter Parameter %s\n", id.c_str()); std::exit (2); }
        e.setParam (i, v); return *this;
    }
    Rig& load() { e.loadSources(); return *this; }
    void run (double sec)
    {
        const size_t a = L.size(), n = (size_t) std::llround (sec * fs); L.resize (a + n); R.resize (a + n);
        for (size_t p = 0; p < n;) { const int k = (int) std::min<size_t> (n - p, 256); e.render (L.data() + a + p, R.data() + a + p, k, t); if (t.playing) t.ppq += k * t.bpm / (60 * fs); p += (size_t) k; }
    }
    double rms (double from, double to) const { double s = 0; size_t a = (size_t) (from * fs), b = std::min (L.size(), (size_t) (to * fs)); for (size_t i = a; i < b; ++i) s += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]); return std::sqrt (s / std::max<size_t> (1, b - a)); }
    double peak() const { double p = 0; for (size_t i = 0; i < L.size(); ++i) p = std::max ({ p, (double) std::abs (L[i]), (double) std::abs (R[i]) }); return p; }
};

#ifndef TEIL_FUZZ
/** Frequenz in der Nähe von hz über den Phasenfortschritt zweier Fenster, Ergebnis in Cent Abweichung. */
static double centsOff (const std::vector<float>& x, double fs, double hz, double from, double winSec = 0.25)
{
    const int N = (int) (winSec * fs), D = (int) (0.05 * fs), s = (int) (from * fs); std::complex<double> a, b;
    for (int i = 0; i < N; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / N); const auto r = std::polar (w, -kTwoPi * hz * i / fs);
        a += (double) x[(size_t) (s + i)] * r; b += (double) x[(size_t) (s + D + i)] * r;
    }
    b *= std::polar (1.0, -kTwoPi * hz * D / fs);
    return 1200.0 * std::log2 ((hz + std::arg (b * std::conj (a)) / (kTwoPi * D) * fs) / hz);
}

static std::vector<double> spectrum (const std::vector<float>& x, size_t from, int order)
{
    const int n = 1 << order; const Fft<double> f (order); std::vector<std::complex<double>> d ((size_t) n);
    for (int i = 0; i < n; ++i) { const double p = kTwoPi * i / n; d[(size_t) i] = x[from + (size_t) i] * (0.35875 - 0.48829 * std::cos (p) + 0.14128 * std::cos (2 * p) - 0.01168 * std::cos (3 * p)); }
    f.forward (d.data()); std::vector<double> m ((size_t) n / 2); for (size_t i = 0; i < m.size(); ++i) m[i] = std::abs (d[i]) * 2 / (n * 0.35875); return m;
}

static double secondsFor (const std::function<void()>& f) { const auto a = std::chrono::steady_clock::now(); f(); return std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); }

static void body()
{
    std::printf ("-- Tonhoehe je Bauart\n");
    {
        struct Case { const char* name; int engine, source; double limit; };
        auto saw = std::make_shared<AudioData>(); saw->rate = 44100; saw->l.resize (88200); for (size_t i = 0; i < saw->l.size(); ++i) { double v = 0; for (int h = 1; h < 40; ++h) v += std::sin (kTwoPi * 220.0 * h * (double) i / 44100) / h; saw->l[i] = (float) (v * 0.4); } saw->r = saw->l;
        for (auto c : { Case { "Wellentisch", sy::eTable, 0, 0.05 }, Case { "Obertoene", sy::ePartials, 0, 0.1 }, Case { "Saite", sy::eString, 0, 1.0 }, Case { "Datei", sy::eSample, 0, 1.5 }, Case { "Obertoene aus Datei", sy::ePartials, 99, 1.5 }, Case { "Koerner aus Datei", sy::eGrains, 99, 4.0 } })
            for (double sr : { 44100.0, 96000.0 })
            {
                double worst = 0;
                for (int n : { 33, 45, 57, 69, 81 })
                {
                    Rig r (sr); if (c.engine == sy::eSample || c.source == 99) r.e.setUserAudio (0, saw);
                    r.set ("o1_typ", (float) c.engine).set ("o1_quelle", (float) (c.source == 99 ? 16 : c.source)).set ("o1_stellung", c.engine == sy::eTable ? 0.66f : 0.2f).set ("o1_verst", 0).set ("o1_zusatz", c.engine == sy::eSample ? 1.0f : c.engine == sy::eGrains ? 0.4f : 0.0f);
                    if (c.engine == sy::eSample) r.set ("o1_stellung", 0);
                    if (c.engine == sy::eGrains) r.set ("o1_form", 0.8f).set ("o1_lauf", 1.0f);
                    r.load(); r.e.noteOn (n, 1); r.run (0.45); worst = std::max (worst, std::abs (centsOff (r.L, sr, noteToHz (n), 0.1)));
                }
                check (worst < c.limit, std::string (c.name) + " bei " + num (sr / 1000, 1) + " kHz: groesste Abweichung " + num (worst, 3) + " Cent");
            }
    }

    std::printf ("-- Aliasing und Hoehen (Saege aus dem Wellentisch)\n");
    for (int n : { 45, 69, 88, 100 })
    {
        Rig r; r.set ("o1_stellung", 0.66667f).load(); r.e.noteOn (n, 1); r.run (1.6);
        const auto m = spectrum (r.L, 4800, 16); const double hz = noteToHz (n), bin = 48000.0 / 65536; double fund = 0, worst = 0; 
        for (size_t i = 8; i < m.size(); ++i) { const double f = i * bin, h = std::round (f / hz); if (h >= 1 && std::abs (f - h * hz) < 6 * bin) { if (h == 1) fund = std::max (fund, m[i]); } else worst = std::max (worst, m[i]); }
        check (gainToDb (worst / fund) < -70, "Note " + std::to_string (n) + ": staerkste Fremdlinie " + num (gainToDb (worst / fund), 1) + " dB unter Grundton");
        if (n == 45) { const double h = std::floor (15000 / hz); double a = 0; for (int k = -4; k <= 4; ++k) a = std::max (a, m[(size_t) (std::lround (h * hz / bin) + k)]); const double d = gainToDb (a / fund * h); check (std::abs (d) < 1.5, "Hoehen bei 15 kHz: " + num (d, 2) + " dB gegen die ideale Saege"); }
    }

    std::printf ("-- Pegel je Bauart und Quelle (Note 45/57, RMS in dB)\n");
    {
        double lo = 99, hi = -99;
        for (int e : { (int) sy::eTable, (int) sy::ePartials, (int) sy::eString, (int) sy::eGrains, (int) sy::eNoise })
        {
            std::printf ("     %-12s", sy::engineNames()[(size_t) e]);
            for (int s = 0; s < (int) sy::sourceList (e).size(); ++s)
            {
                double sum = 0;
                for (int n : { 45, 57 }) { Rig r; r.set ("o1_typ", (float) e).set ("o1_quelle", (float) s).set ("o1_stellung", 0.5f).set ("o1_form", e == sy::eGrains ? 0.6f : 0).set ("o1_zusatz", e == sy::eGrains ? 0.4f : 0).load(); r.e.noteOn (n, 1); r.run (0.5); const double v = r.rms (0.02, 0.35); sum += v * v / 2; }
                const double d = 10 * std::log10 (sum + 1e-12); std::printf (" %.1f", d); lo = std::min (lo, d); hi = std::max (hi, d);
            }
            std::printf ("\n");
        }
        check (hi - lo < 14, "Pegelspanne aller Quellen " + num (hi - lo, 1) + " dB");
    }

    std::printf ("-- Huellkurve\n");
    for (double sr : { 44100.0, 48000.0 })
    {
        Rig r (sr); r.set ("o1_stellung", 0).set ("h1_a", 100).set ("h1_h", 50).set ("h1_d", 200).set ("h1_s", 0.5f).set ("h1_r", 300).set ("h1_k", 0).load();
        r.e.noteOn (95, 1); r.run (0.6); r.e.noteOff (95); r.run (0.5);
        auto lev = [&] (double ms) { double p = 0; for (size_t i = (size_t) ((ms - 1) * sr / 1000), k = (size_t) ((ms + 1) * sr / 1000); i < k; ++i) p = std::max (p, (double) std::abs (r.L[i])); return p; };
        const double top = lev (125);
        const double e1 = lev (50) / top, e2 = lev (250) / top, e3 = lev (450) / top, e4 = lev (750) / top, e5 = lev (905) / top;
        check (std::abs (e1 - 0.5) < 0.02 && std::abs (e2 - 0.75) < 0.02 && std::abs (e3 - 0.5) < 0.01 && std::abs (e4 - 0.25) < 0.015 && e5 < 1e-4,
               "Attack 50 % = " + num (e1, 3) + ", Decay Mitte = " + num (e2, 3) + ", Sustain = " + num (e3, 3) + ", Release Mitte = " + num (e4, 3) + ", Ende = " + num (e5, 5));
        check (r.e.activeVoices() == 0, "Stimme nach dem Release frei");
    }

    std::printf ("-- Filterflanken und Eigenschwingung\n");
    {
        auto response = [] (int type, double hz, double res, double probe) { VoiceFilter f; f.prepare (192000); f.set (type, hz, res, 0); const int n = 192000; double re = 0, im = 0; for (int i = 0; i < n; ++i) { const double w = kTwoPi * probe * i / 192000; const double y = f.tick (D2 (0.001 * std::sin (w))).l; if (i >= n / 2) { re += y * std::cos (w); im += y * std::sin (w); } } return gainToDb (std::hypot (re, im) * 4 / n / 0.001); };
        struct S { int type; double slope; bool low; };
        for (auto s : { S { 0, 12, true }, S { 1, 24, true }, S { 2, 36, true }, S { 3, 12, false }, S { 4, 24, false }, S { 9, 24, true }, S { 10, 12, true }, S { 11, 24, true } })
        {
            const double pass = response (s.type, 1000, 0, s.low ? 60 : 12000), a = response (s.type, 1000, 0, s.low ? 4000 : 250), b = response (s.type, 1000, 0, s.low ? 8000 : 125);
            check (std::abs ((a - b) - s.slope) < (s.type == 11 ? 6 : 2.6) && std::abs (pass) < (s.type == 11 ? 2.5 : 1), std::string (filterNames()[(size_t) s.type]) + ": Durchlass " + num (pass, 2) + " dB, Flanke " + num (a - b, 1) + " dB/Okt");
        }
        for (int type : { 9, 11 })
        {
            double worst = 0;
            for (double hz : { 110.0, 440.0, 1760.0, 7040.0 })
            {
                VoiceFilter f; f.prepare (48000); f.set (type, hz, 1.0, 0); std::vector<float> x (48000); for (int i = 0; i < 48000; ++i) x[(size_t) i] = (float) f.tick (D2 (i < 32 ? 0.5 : 0.0)).l;
                double e = 0; for (int i = 40000; i < 48000; ++i) e = std::max (e, (double) std::abs (x[(size_t) i])); const double c = e > 0.001 ? centsOff (x, 48000, hz, 0.6) : 9999; worst = std::max (worst, std::abs (c));
            }
            check (worst < 60, std::string (filterNames()[(size_t) type]) + " schwingt bei 100 % Resonanz auf der eingestellten Frequenz, Abweichung bis " + num (worst, 1) + " Cent");
        }
    }

    std::printf ("-- Takt, LFO, Effekte\n");
    {
        Rig r; r.set ("o1_stellung", 0).set ("l1_form", 4).set ("l1_takt", 11).set ("l1_modus", 0).set ("x1_q", 5).set ("x1_z", (float) sy::indexOf ("o1_pegel")).set ("x1_b", -0.4f).set ("o1_pegel", 0.5f).load();
        r.t.bpm = 130; r.t.playing = true; r.e.noteOn (95, 1); r.run (3.0);
        std::vector<int> edges; double prev = 0; for (int i = 480; i + 48 < (int) r.L.size(); i += 24) { double p = 0; for (int k = 0; k < 48; ++k) p = std::max (p, (double) std::abs (r.L[(size_t) (i + k)])); if (prev > 0 && p > prev * 1.8 && (edges.empty() || i - edges.back() > 4000)) edges.push_back (i); prev = p; }
        const double per = edges.size() > 2 ? (double) (edges.back() - edges.front()) / (double) (edges.size() - 1) / 48.0 : 0;
        check (std::abs (per - 230.77) < 0.6, "LFO 1/8 bei 130 BPM: " + num (per, 2) + " ms (Soll 230.77)");

        Echo ec; ec.prepare (48000); ec.set (0.75 * 60 / 130, 0.5, 1, 0, 1); int at = 0; double pk = 0; for (int i = 0; i < 24000; ++i) { const double y = ec.tick (D2 (i == 0 ? 1.0 : 0.0)).l; if (i > 100 && std::abs (y) > pk) { pk = std::abs (y); at = i; } }
        check (std::abs (at / 48.0 - 346.15) < 0.4, "Echo 1/8. bei 130 BPM: " + num (at / 48.0, 2) + " ms (Soll 346.15)");

        for (double want : { 0.8, 2.0, 6.0 })
        {
            Reverb rv; rv.prepare (48000); rv.set (want, 0.5, 0, 0, 20, 1); for (int i = 0; i < 48000; ++i) rv.tick (D2());
            const int n = (int) (48000 * std::min (want * 1.2, 5.0)); std::vector<double> e ((size_t) n); Rng q (5); for (int i = 0; i < 480; ++i) rv.tick (D2 (q.bi(), q.bi())); for (int i = 0; i < n; ++i) { const D2 y = rv.tick (D2()); e[(size_t) i] = y.l * y.l + y.r * y.r; }
            for (int i = n - 2; i >= 0; --i) e[(size_t) i] += e[(size_t) i + 1];
            const int a = (int) (0.10 * n), b = (int) (0.45 * n); const double rt = 60.0 * (b - a) / 48000.0 / (10 * std::log10 (e[(size_t) a] / e[(size_t) b]));
            check (std::abs (rt / want - 1) < 0.2, "Hallzeit " + num (want, 1) + " s, gemessen " + num (rt, 2) + " s");
        }
    }

    std::printf ("-- Stimmen\n");
    {
        Rig r; r.set ("o1_stellung", 0).set ("g_pegel", -12).load(); for (int i = 0; i < 40; ++i) { r.e.noteOn (36 + i % 7, 1); r.run (0.02); }
        double jump = 0, bound = 0; for (size_t i = 1; i < r.L.size(); ++i) jump = std::max (jump, (double) std::abs (r.L[i] - r.L[i - 1]));
        bound = r.peak() * kTwoPi * noteToHz (42) / 48000 * 3.0 + 0.004;
        check (r.e.activeVoices() <= SynthEngine::maxVoices && jump < bound, "Stimmenklau mit 40 Tönen: groesster Sprung " + num (jump, 4) + " (Grenze " + num (bound, 4) + ")");

        Rig m; m.set ("g_modus", 2).set ("g_glide", 100).load(); m.e.noteOn (45, 1); m.run (0.3); m.e.noteOn (57, 1); m.run (0.5);
        check (m.e.activeVoices() == 1 && std::abs (centsOff (m.L, 48000, 220, 0.45)) < 1, "Legato gleitet auf den neuen Ton, eine Stimme"); m.e.noteOff (57); m.run (0.6);
        check (std::abs (centsOff (m.L, 48000, 110, 1.1)) < 1, "Loslassen fuehrt zur gehaltenen Taste zurueck");
        Rig c; c.set ("g_akkord", 1).set ("h1_r", 10).load(); c.e.noteOn (48, 1); c.run (0.1); const int v = c.e.activeVoices(); c.e.noteOff (48); c.run (0.2); check (v == 3 && c.e.activeVoices() == 0, "Akkordspeicher startet und beendet 3 Stimmen");
        Rig s; s.set ("h1_r", 10).load(); s.e.sustainPedal (true); s.e.noteOn (48, 1); s.run (0.05); s.e.noteOff (48); s.run (0.1); const int h = s.e.activeVoices(); s.e.sustainPedal (false); s.run (0.1); check (h == 1 && s.e.activeVoices() == 0, "Haltepedal haelt und loest");
    }

    std::printf ("-- Rechenlast (ein Kern, 16 Stimmen, 48 kHz)\n");
    {
        auto load = [] (const char* name, const std::function<void (Rig&)>& f, double limit)
        {
            Rig r; f (r); r.load(); for (int i = 0; i < 16; ++i) r.e.noteOn (40 + i, 1); r.run (0.1); const double s = secondsFor ([&] { r.run (1.0); }); check (s < limit, std::string (name) + ": " + num (s * 100, 1) + " % der Echtzeit");
        };
        load ("Wellentisch, 1 Stimme je Ton", [] (Rig& r) { r.set ("f1_mix", 1); }, 0.12);
        load ("3 Wellentische, je 7 Stimmen, Diodenleiter", [] (Rig& r) { for (auto o : { "o1_", "o2_", "o3_" }) r.set (std::string (o) + "typ", 1).set (std::string (o) + "stimmen", 7); r.set ("f1_mix", 1).set ("f1_typ", 11).set ("f1_reso", 0.5f); }, 0.5);
        load ("Obertoene", [] (Rig& r) { r.set ("o1_typ", 2); }, 0.35);
        load ("Fluegel", [] (Rig& r) { r.set ("o1_typ", 3); }, 0.25);
        load ("Alle Effekte an", [] (Rig& r) { for (auto o : { "v_an", "k_an", "t_an", "c_an", "p_an", "e_an", "r_an", "d_an", "b_an", "z_an" }) r.set (o, 1); }, 0.35);
    }
}
TEST_MAIN ("Synth", body)
#else
static void body()
{
    Rng q (20261223); const auto& d = sy::defs(); int bad = 0, silent = 0, stuck = 0, over = 0; double top = 0;
    const int runs = 500;
    for (int k = 0; k < runs; ++k)
    {
        const double sr = std::array<double, 4> { 44100, 48000, 88200, 192000 }[(size_t) (k % 40 == 0 ? 3 : q.below (3))];
        SynthEngine e; std::vector<float> n ((size_t) sy::total);
        for (int i = 0; i < sy::total; ++i) e.setParam (i, d[(size_t) i].toReal (q.chance (0.12) ? (q.chance (0.5) ? 1.0f : 0.0f) : (float) q.uni()));
        e.setParam (sy::glob (sy::gVolume), 0); const bool lim = k % 2 == 0; e.setParam (sy::fx (sy::xLimOn), lim ? 1.0f : 0.0f);
        std::array<int, sy::numFx> order = SynthEngine::defaultOrder(); if (! lim) for (int i = 9; i > 0; --i) std::swap (order[(size_t) i], order[(size_t) q.below (i + 1)]); e.setFxOrder (order);
        for (int i = 0; i < sy::numEnv; ++i) { e.setParam (sy::env (i, sy::eRel), 20); e.setParam (sy::env (i, sy::eAtt), (float) q.uni() * 20); }
        e.prepare (sr); Transport t; t.bpm = 60 + q.uni() * 140; t.playing = q.chance (0.5);
        std::vector<float> L (4096), R (4096); double pk = 0; bool finite = true;
        const int blocks = (int) (sr * 0.35 / 512);
        for (int b = 0; b < blocks; ++b)
        {
            if (b % 5 == 0) e.noteOn (12 + q.below (110), 0.1f + 0.9f * (float) q.uni());
            if (b % 7 == 3) { const int i = q.below (sy::slotBase); e.setParam (i, d[(size_t) i].toReal ((float) q.uni())); }
            if (b % 11 == 0) e.pitchBend ((float) q.bi());
            const int len = 1 + q.below (512); std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f); e.render (L.data(), R.data(), len, t); t.ppq += len * t.bpm / (60 * sr);
            for (int i = 0; i < len; ++i) { if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i])) finite = false; pk = std::max ({ pk, (double) std::abs (L[(size_t) i]), (double) std::abs (R[(size_t) i]) }); }
        }
        if (! finite) { ++bad; std::printf ("     Lauf %d: NaN/Inf\n", k); }
        if (lim && pk > 1.0001) ++over;
        if (pk < 1e-5) ++silent;
        for (int i = 0; i < sy::numEnv; ++i) e.setParam (sy::env (i, sy::eRel), 5);
        for (int i = 0; i < sy::numSlots; ++i) e.setParam (sy::slot (i, sy::mAmt), 0);
        e.allNotesOff(); for (int b = 0; b < 40; ++b) e.render (L.data(), R.data(), 512, t);
        if (e.activeVoices() > 0) ++stuck;
        top = std::max (top, pk);
    }
    check (bad == 0, std::to_string (runs) + " Zufallsklaenge ohne NaN/Inf, Fehler: " + std::to_string (bad) + ", hoechste Spitze " + num (gainToDb (top), 1) + " dB");
    check (over == 0, "Begrenzer laesst nie mehr als 0 dBFS durch, Verstoesse: " + std::to_string (over));
    check (stuck == 0, "Keine haengenden Stimmen: " + std::to_string (stuck));
    check (silent < runs / 4, "Stumme Zufallsklaenge: " + std::to_string (silent) + " von " + std::to_string (runs));
}
TEST_MAIN ("Synth Zufallspruefung", body)
#endif
