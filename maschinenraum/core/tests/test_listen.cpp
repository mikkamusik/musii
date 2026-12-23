// Grundton-, Akkord-, Kick-Erkennung, Phasenvergleich, Ducking-Kurven, Pattern-Generator
#include "../mr/chords.h"
#include "../mr/duck.h"
#include "../mr/pattern.h"
#include "../mr/pitch.h"
#include "check.h"
#include <map>
#include <set>
#include <cstdlib>
using namespace mr;

static void roots()
{
    const double fs = 48000; Rng r (5);
    double worst = 0; int wrong = 0, total = 0;
    for (int note = 26; note <= 55; note += 1)
        for (double ct : { -35.0, 0.0, 22.0 })
        {
            RootDetector d; d.prepare (fs);
            const double f = noteToHz (note + ct / 100);
            for (int i = 0; i < fs * 1.5; ++i)
            {
                double x = 0; for (int h = 1; h <= 8; ++h) x += std::sin (kTwoPi * f * h * i / fs) / h;
                d.push (x * 0.3 + r.bi() * 0.01);
            }
            const auto q = d.result(); ++total;
            const double err = std::abs ((q.note + q.cents / 100 - note) * 100 - ct);
            if (! q.valid || err > 25) ++wrong; else worst = std::max (worst, err);
        }
    check (wrong == 0 && worst < 3.0, "Bass-Grundton D0..G2: " + std::to_string (total - wrong) + "/" + std::to_string (total) + " richtig, groesste Abweichung " + num (worst) + " Cent");

    worst = 0; wrong = 0; total = 0;
    for (int note : { 29, 31, 32, 33, 34, 36, 38, 41 })          // F0..F1, 130 BPM, Tonhöhenfahrt +30 Halbtöne
        for (double ct : { -28.0, 0.0, 17.0 })
        {
            RootDetector d; d.prepare (fs);
            const double base = noteToHz (note + ct / 100); double ph = 0;
            for (int i = 0; i < fs * 4; ++i)
            {
                const double t = (i % 22154) / fs;
                ph += kTwoPi * base * std::exp2 (30.0 * std::exp (-t / 0.016) / 12) / fs;
                d.push (std::tanh (1.6 * std::sin (ph)) * std::exp (-t * 7.5) + r.bi() * 0.25 * std::exp (-t * 300));
            }
            const auto q = d.result(); ++total;
            const double err = std::abs ((q.note + q.cents / 100 - note) * 100 - ct);
            if (! q.valid || err > 40) { ++wrong; std::printf ("       Kick %d%+.0f -> %d%+.1f (%.1f Hz)\n", note, ct, q.note, q.cents, q.hz); } else worst = std::max (worst, err);
        }
    check (wrong == 0 && worst < 8.0, "Kick mit +30 st Tonhoehenfahrt: " + std::to_string (total - wrong) + "/" + std::to_string (total) + " richtig, groesste Abweichung " + num (worst) + " Cent");
}

static std::vector<double> renderChord (const std::vector<int>& notes, double fs, double secs, int timbre, double detuneCt, Rng& r)
{
    std::vector<double> x ((size_t) (fs * secs));
    for (int n : notes)
    {
        const double f = noteToHz (n + detuneCt / 100), p0 = r.uni() * 6.28;
        for (int h = 1; h * f < 9000 && h < 40; ++h)
        {
            double a = 1.0 / h;
            if (timbre == 1) a = (h & 1) ? 1.0 / h : 0;                                    // Rechteck
            if (timbre == 2) a = std::exp (-(h - 1) * 0.55);                               // weich
            if (timbre == 3) a = 1.0 / h / std::sqrt (1 + std::pow (h * f / 1800, 4));     // gefilterter Saegezahn
            std::complex<double> z = std::polar (0.1 * a, p0 * h); const auto rot = std::polar (1.0, kTwoPi * f * h / fs);
            for (auto& v : x) { v += z.imag(); z *= rot; }
        }
    }
    for (auto& v : x) v += r.bi() * 0.004;
    return x;
}

static void chordsTest()
{
    const double fs = 12000; Rng r (11); int okAll = 0, okRoot = 0, total = 0, okSlash = 0, nSlash = 0;
    std::map<std::string, std::pair<int, int>> per;
    const auto& T = chordTypes();
    for (int root = 0; root < 12; ++root)
        for (int t = 0; t < (int) T.size(); ++t)
            for (int timbre = 0; timbre < 4; ++timbre)
            {
                std::vector<int> n; const int b = 48 + root; for (int x : T[(size_t) t].tones) n.push_back (b + (x == 2 && T[(size_t) t].tones.size() == 4 ? 14 : x));
                if (t != 3 && t != 10) n.push_back (b - 12);
                ChordDetector d; d.prepare (fs);
                for (double v : renderChord (n, fs, 0.75, timbre, r.bi() * 20, r)) d.push (v);
                const auto c = d.analyse(); ++total;
                const bool hit = c.valid && c.root == root && c.type == t && c.bass == root;
                okAll += hit; okRoot += c.valid && c.root == root; per[T[(size_t) t].suffix].second++; per[T[(size_t) t].suffix].first += hit;
            }
    for (int root = 0; root < 12; ++root)
        for (int t : { 0, 1 })
            for (int inv : { 1, 2 })
            {
                std::vector<int> n; for (int x : T[(size_t) t].tones) n.push_back (55 + root + x);
                const int bass = (root + 7 + T[(size_t) t].tones[(size_t) inv]) % 12; n.push_back (36 + bass);
                ChordDetector d; d.prepare (fs);
                for (double v : renderChord (n, fs, 0.75, 3, 0, r)) d.push (v);
                const auto c = d.analyse(); ++nSlash; okSlash += c.valid && c.root == (root + 7) % 12 && c.type == t && c.bass == bass;
            }
    std::string detail; for (auto& [k, v] : per) detail += (k.empty() ? "Dur" : k) + " " + std::to_string (v.first) + "/" + std::to_string (v.second) + "  ";
    std::printf ("       %s\n", detail.c_str());
    check (okAll > total * 0.93, "Akkorde (17 Typen, 12 Grundtoene, 4 Klangfarben): " + std::to_string (okAll) + "/" + std::to_string (total) + " exakt, Grundton " + std::to_string (okRoot));
    check (okSlash >= nSlash * 0.9, "Slash-Akkorde: " + std::to_string (okSlash) + "/" + std::to_string (nSlash));

    ChordDetector d; d.prepare (fs); Rng q (2); std::string prog;
    for (auto n : std::vector<std::vector<int>> { { 41, 53, 56, 60 }, { 37, 49, 53, 56 }, { 39, 51, 55, 58 }, { 36, 48, 51, 55 } })
        for (double v : renderChord (n, fs, 1.846, 3, 0, q)) d.push (v);
    for (auto& c : d.progression()) prog += c.name() + " ";
    check (prog == "Fm C# D# Cm ", "Folge aus vier Akkorden: " + prog);
}

static void ducking()
{
    int bad = 0;
    for (auto& s : factoryShapes()) { DuckTable t; t.build (s.nodes, {}); float lo = 2, hi = -1; for (float v : t.v) { lo = std::min (lo, v); hi = std::max (hi, v); } if (lo > 0.21f || hi < 0.99f || lo < 0) ++bad; }
    check (factoryShapes().size() == 16 && bad == 0, "16 Kurven, alle nutzen den vollen Hub");

    const double fs = 48000, beat = fs * 60 / 130; DuckTable t; t.build (factoryShapes()[0].nodes, {});
    DuckEnvelope e; e.prepare (fs); DuckSettings s; s.depth = 1; e.set (s);
    double lo = 1, hi = 0, step = 0, prev = 1; std::vector<double> g;
    for (int i = 0; i < (int) (beat * 8); ++i) { const double v = e.tickSync (t, std::fmod (i / beat, 1.0)); g.push_back (v); if (i > beat) { lo = std::min (lo, v); hi = std::max (hi, v); step = std::max (step, std::abs (v - prev)); } prev = v; }
    check (lo < 0.02 && hi > 0.98 && step < 0.02, "Taktgebunden 130 BPM: " + num (gainToDb (lo), 1) + " dB bis " + num (gainToDb (hi), 2) + " dB, groesster Sprung pro Sample " + num (step, 4));

    KickTrigger k; k.prepare (fs); k.set (-24, 120); Rng r (4); int hits = 0, late = 0; double ph = 0; int lastStart = -1;
    for (int i = 0; i < fs * 12; ++i)
    {
        const int pos = i % (int) beat; if (pos == 0) lastStart = i;
        const double tt = pos / fs; ph = pos == 0 ? 0 : ph + kTwoPi * (48 + 240 * std::exp (-tt * 40)) / fs;
        const double hat = (pos > beat / 2 && pos < beat / 2 + 2000) ? r.bi() * 0.4 : 0;
        if (k.tick (0.8 * std::sin (ph) * std::exp (-tt * 6) + hat)) { ++hits; if (i - lastStart > fs * 0.004) ++late; }
    }
    const int want = (int) ((fs * 12 - 1000) / (int) beat) + 1;
    check (hits == want && late == 0, "Kick-Erkennung mit Hats: " + std::to_string (hits) + "/" + std::to_string (want) + ", spaeter als 4 ms: " + std::to_string (late));

    std::vector<float> a, b, c; for (int i = 0; i < 24000; ++i) { a.push_back ((float) std::sin (kTwoPi * 50 * i / fs)); b.push_back (-a.back()); c.push_back ((float) std::sin (kTwoPi * 50 * (i - 144) / fs)); }
    const auto p1 = comparePhase (a, a, fs), p2 = comparePhase (a, b, fs), p3 = comparePhase (a, c, fs);
    check (p1.correlation > 0.99 && p2.correlation < -0.99 && std::abs (p3.bestShiftMs + 3.0) < 0.1, "Phasenvergleich: gleich " + num (p1.correlation) + ", gedreht " + num (p2.correlation) + ", 3 ms zu spaet erkannt als " + num (p3.bestShiftMs) + " ms");
}

static void patterns()
{
    int outOfScale = 0, empty = 0, onKick = 0, notes = 0, overlap = 0; int distinct = 0;
    for (int g = 0; g < (int) grooves().size(); ++g)
        for (int sc = 0; sc < (int) scales().size(); ++sc)
        {
            std::set<std::string> uniq;
            for (uint64_t seed = 1; seed <= 40; ++seed)
            {
                PatternSettings s; s.groove = g; s.scale = sc; s.seed = seed; s.bars = 2; s.kickGap = 1; s.movement = 0.6; s.density = (double) (seed % 11) / 10;
                const auto n = generatePattern (s); if (n.empty()) { ++empty; continue; }
                std::string key; double last = -1;
                for (size_t i = 0; i < n.size(); ++i)
                {
                    ++notes; const int pc = ((n[i].pitch - s.root) % 12 + 12) % 12; const auto& st = scales()[(size_t) sc].steps;
                    if (std::find (st.begin(), st.end(), pc) == st.end()) ++outOfScale;
                    if (std::fmod (n[i].start, 1.0) == 0) ++onKick;
                    if (n[i].start <= last) ++overlap;
                    last = n[i].start;
                    if (i + 1 < n.size() && ! n[i].glide && n[i].start + n[i].length > n[i + 1].start + 1e-9) ++overlap;
                    key += std::to_string ((int) (n[i].start * 4)) + ":" + std::to_string (n[i].pitch) + ",";
                }
                uniq.insert (key);
            }
            distinct += (int) uniq.size();
        }
    check (outOfScale == 0 && empty == 0 && overlap == 0, "3200 Patterns, " + std::to_string (notes) + " Toene: alle in der Skala, keine Ueberlappung ohne Glide, keins leer");
    check (onKick < notes * 0.01, "Kick-Luecke 100 %: " + std::to_string (onKick) + " Toene auf der Viertel");
    check (distinct > 3000, "Vielfalt: " + std::to_string (distinct) + " von 3200 Patterns sind innerhalb ihrer Einstellung einmalig");
    PatternSettings s; s.seed = 9; const auto a = generatePattern (s), b = generatePattern (s);
    bool same = a.size() == b.size(); for (size_t i = 0; same && i < a.size(); ++i) same = a[i].pitch == b[i].pitch && a[i].start == b[i].start;
    s.density = 0; const auto thin = generatePattern (s).size(); s.density = 1; const auto thick = generatePattern (s).size();
    check (same && thick > thin * 2, "Gleicher Seed = gleiches Pattern, Dichte 0/100 %: " + std::to_string (thin) + "/" + std::to_string (thick) + " Toene");
    check (std::abs (swungPosition (0.25, 62) - 0.31) < 1e-9 && swungPosition (0.5, 62) == 0.5 && swungPosition (1.75, 50) == 1.75, "Swing 62 % setzt die zweite Sechzehntel auf 62 % der Achtel");
    if (const char* out = std::getenv ("MR_MIDI_OUT")) { const auto m = writeMidi (a, 130, 56, 8, "WALZE"); if (FILE* f = std::fopen (out, "wb")) { std::fwrite (m.data(), 1, m.size(), f); std::fclose (f); } }
}

#if defined (TEIL_AKKORDE)
static void all() { chordsTest(); }
#else
static void all() { roots(); ducking(); patterns(); }
#endif
TEST_MAIN ("Hoeren und Komponieren", all)
