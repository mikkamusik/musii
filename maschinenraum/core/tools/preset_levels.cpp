// Spielt jeden Werksklang, prüft ihn und schreibt den Pegelausgleich nach core/bank/*_pegel.inl
#include <cstdio>
#include <fstream>
#include <thread>
#include "../mr/loudness.h"
#include "../mr/presets.h"
#include "../mr/synth.h"
using namespace mr;

struct Result { double lufs = -99, peak = 0, dc = 0, tail = 0, load = 0, width = 0; std::string error; };

static int noteFor (char bank, const Preset& p, const PresetValues& v)
{
    const std::string c = p.category;
    if (bank == 'w') return 33;
    if (c == "Bass") return 33;
    if (c == "Schlag") return std::string (p.name).rfind ("Kick", 0) == 0 ? 31 : 45;
    if (c == "Drone" || c == "Effekt" || c == "Hoover" || c == "Textur") return 45;
    if (c == "Orgel" && v.get ("o1_okt") < 0) return 45;
    return 57;
}

static Result play (char bank, int index, double trim)
{
    const auto& p = bank::of (bank)[(size_t) index]; auto v = parsePreset (p.data); Result r; r.error = v.error;
    v.v[(size_t) sy::glob (sy::gOutput)] = (float) trim;
    SynthEngine e; for (int i = 0; i < sy::total; ++i) e.setParam (i, v.v[(size_t) i]); e.prepare (48000);
    Transport t; t.playing = true; const int note = noteFor (bank, p, v); const std::string c = p.category;
    const double len = c == "Effekt" ? 6.0 : c == "Fläche" || c == "Drone" || c == "Textur" ? 4.0 : 0.6, total = len + 1.4;
    std::vector<int> notes { note }; if (c == "Fläche" && v.get ("g_akkord") == 0) notes = { note - 12, note - 5, note, note + 3 };
    if (c == "Klavier" && v.get ("g_akkord") == 0) notes = { note - 12, note, note + 3, note + 7 };
    for (int n : notes) e.noteOn (n, 0.85f);
    LoudnessMeter m; m.prepare (48000); double best = -99, e100 = 0, dcL = 0, sumL = 0, sumD = 0; int cnt = 0; std::array<double, 3> run { 0, 0, 0 };
    std::vector<float> L (256), R (256); bool off = false; const int n = (int) (total * 48000); const auto t0 = std::chrono::steady_clock::now(); int64_t samples = 0; double k1 = 0;
    BiquadState<D2> s1, s2; BiquadCoefs pre = design::shelf (false, 1500, 0.7071, 4, 48000), hp = design::highpass (38, 0.5, 48000);
    std::vector<D2> all; all.reserve ((size_t) n);
    for (int i = 0; i < n; i += 256)
    {
        if (! off && i >= len * 48000) { for (int q : notes) e.noteOff (q); off = true; }
        std::fill (L.begin(), L.end(), 0.f); std::fill (R.begin(), R.end(), 0.f); e.render (L.data(), R.data(), 256, t); t.ppq += 256 * t.bpm / (60 * 48000.0); samples += 256;
        for (int k = 0; k < 256; ++k) all.push_back ({ L[(size_t) k], R[(size_t) k] });
    }
    r.load = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / ((double) samples / 48000); (void) k1; (void) run;
    double lastE = 0;
    for (size_t i = 0; i < all.size(); ++i)
    {
        const D2 x = all[i]; if (! std::isfinite (x.l) || ! std::isfinite (x.r)) { r.error += " NaN"; break; }
        r.peak = std::max (r.peak, maxAbs (x)); dcL += x.l; const D2 y = s2.tick (s1.tick (x, pre), hp); e100 += y.l * y.l + y.r * y.r; sumL += x.l * x.l + x.r * x.r; sumD += (x.l - x.r) * (x.l - x.r) * 0.5;
        if (++cnt == 9600) { best = std::max (best, -0.691 + 10 * std::log10 (e100 / cnt + 1e-12)); lastE = e100; e100 = 0; cnt = 0; }      // lauteste 200 ms
    }
    r.lufs = best; r.dc = std::abs (dcL / (double) all.size()); r.tail = lastE; r.width = sumD / (sumL + 1e-12);
    return r;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "../bank"; const double target = -13.0; int bad = 0;
    for (char b : { 's', 'h', 'w' })
    {
        const auto& bank = bank::of (b); std::vector<Result> a (bank.size()), c (bank.size()); std::vector<double> trim (bank.size());
        std::atomic<int> next { 0 }; std::vector<std::thread> pool;
        for (int w = 0; w < 4; ++w) pool.emplace_back ([&] { for (int i; (i = next++) < (int) bank.size();) { a[(size_t) i] = play (b, i, 0); double g = target - a[(size_t) i].lufs; g = std::min (g, -1.0 - gainToDb (a[(size_t) i].peak)); trim[(size_t) i] = std::round (clamp (g, -30.0, 24.0) * 10) / 10; c[(size_t) i] = play (b, i, trim[(size_t) i]); } });
        for (auto& t : pool) t.join();
        std::ofstream f (dir + (b == 's' ? "/strom" : b == 'h' ? "/halle" : "/walze") + std::string ("_pegel.inl")); double lo = 99, hi = -99;
        for (size_t i = 0; i < bank.size(); ++i)
        {
            f << trim[i] << (i + 1 < bank.size() ? "," : "") << (i % 16 == 15 || i + 1 == bank.size() ? "\n" : " "); lo = std::min (lo, c[i].lufs); hi = std::max (hi, c[i].lufs);
            std::string flag = a[i].error; if (a[i].lufs < -45) flag += " STUMM"; if (c[i].dc > 0.01) flag += " DC"; if (c[i].load > 0.12) flag += " LAST"; if (trim[i] >= 24 || trim[i] <= -16) flag += " PEGEL";
            if (! flag.empty()) { ++bad; std::printf ("%c %-20s roh %6.1f  Ausgleich %5.1f  Spitze %5.1f dB  DC %.4f  Last %4.1f %% %s\n", b, bank[i].name, a[i].lufs, trim[i], gainToDb (c[i].peak), c[i].dc, c[i].load * 100, flag.c_str()); }
        }
        std::printf ("Bank %c: %zu Klaenge, nach Ausgleich %.1f bis %.1f LUFS\n", b, bank.size(), lo, hi);
    }
    std::printf ("%d Auffaelligkeiten\n", bad);
}
