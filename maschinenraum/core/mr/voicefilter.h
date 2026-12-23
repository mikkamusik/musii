// Filter für die Synth-Stimmen: 16 Bauarten, stereo
#pragma once
#include "filters.h"

namespace mr
{
inline const std::vector<const char*>& filterNames()
{
    static const std::vector<const char*> n
    {
        "Tiefpass 12", "Tiefpass 24", "Tiefpass 36", "Hochpass 12", "Hochpass 24", "Bandpass 12", "Bandpass 24", "Kerbe",
        "Spitze", "Leiter 24", "Leiter 12", "Säure 24", "Kamm +", "Kamm -", "Vokal", "Phasenschieber"
    };
    return n;
}

/** Diodenleiter als gekoppeltes System: jede Stufe belastet ihre Nachbarn, die erste Kapazität ist halbiert. */
class DiodeLadder
{
public:
    static constexpr double critical = 22.1458;        // Rückkopplung, ab der die lineare Schleife schwingt (berechnet)

    void reset() { s = {}; }
    void set (double hz, double res, double fs)
    {
        const double g = std::tan (kPi * clamp (hz, 10.0, fs * 0.45) / fs) * 0.6876;   // Schwingfrequenz = eingestellte Frequenz
        k = res * critical * 1.03; out = 1.0 + k * 0.05;
        // (I - g M) v = s + g b u ; tridiagonal, Eliminationsfaktoren vorab
        const double d0 = 1 + 4 * g, u0 = -2 * g, l = -g, d = 1 + 2 * g, d3 = 1 + g;
        c0 = u0 / d0; const double m1 = d - l * c0; c1 = l / m1; const double m2 = d - l * c1; c2 = l / m2; const double m3 = d3 - l * c2;
        i0 = 1 / d0; i1 = 1 / m1; i2 = 1 / m2; i3 = 1 / m3; low = l; gb = 2 * g;
        beta = gb * i0 * (-l * i1) * (-l * i2) * (-l * i3);
    }
    D2 tick (D2 x)
    {
        x = x * D2 (1.0 + k * 0.15);                    // Bassverlust durch Resonanz teils hier, teils am Ausgang ausgleichen
        // Vorwärts ohne Eingang, daraus v4 = alpha + beta * u
        D2 y0 = s[0] * D2 (i0), y1 = (s[1] - y0 * D2 (low)) * D2 (i1), y2 = (s[2] - y1 * D2 (low)) * D2 (i2), y3 = (s[3] - y2 * D2 (low)) * D2 (i3);
        const D2 e = (x - y3 * D2 (k)) * D2 (1.0 / (1.0 + k * beta));
        const D2 u { std::tanh (e.l), std::tanh (e.r) };
        y0 = (s[0] + u * D2 (gb)) * D2 (i0); y1 = (s[1] - y0 * D2 (low)) * D2 (i1); y2 = (s[2] - y1 * D2 (low)) * D2 (i2); y3 = (s[3] - y2 * D2 (low)) * D2 (i3);
        const D2 v3 = y3, v2 = y2 - v3 * D2 (c2), v1 = y1 - v2 * D2 (c1), v0 = y0 - v1 * D2 (c0);
        s[0] = v0 + v0 - s[0]; s[1] = v1 + v1 - s[1]; s[2] = v2 + v2 - s[2]; s[3] = v3 + v3 - s[3];
        return v3 * D2 (out);
    }
private:
    std::array<D2, 4> s {};
    double out = 1, k = 0, c0 = 0, c1 = 0, c2 = 0, i0 = 1, i1 = 1, i2 = 1, i3 = 1, low = 0, gb = 0, beta = 0;
};

class VoiceFilter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        int need = (int) (fs / 18.0) + 8, size = 1; while (size < need) size <<= 1;
        comb.assign ((size_t) size, D2 {}); mask = size - 1; reset();
    }

    void reset()
    {
        for (auto& f : sv) f.reset();
        lad = {}; diode.reset(); apx = {}; apy = {}; apFb = {}; damp = {}; pos = 0;
        std::fill (comb.begin(), comb.end(), D2 {});
        delay = -1.0;
    }

    /** cutoff in Hz, res 0..1, driveDb 0..30 */
    void set (int newType, double cutoff, double res, double driveDb)
    {
        if (newType != type) { type = newType; reset(); }
        const double hz = clamp (cutoff, 16.0, std::min (20000.0, fs * 0.45));
        res = clamp (res, 0.0, 1.0);
        drive = driveDb > 0.05 ? dbToGain (driveDb) : 0.0;
        switch (type)
        {
            case 0: case 3: case 5: case 7: case 8: sv[0].set (hz, 0.7071 * std::pow (35.0, res), fs); break;
            case 1: case 4: case 6: sv[0].set (hz, 1.3066 * std::pow (12.0, res), fs); sv[1].set (hz, 0.5412 * std::pow (1.8, res), fs); break;
            case 2: sv[0].set (hz, 1.9319 * std::pow (8.0, res), fs); sv[1].set (hz, 0.7071, fs); sv[2].set (hz, 0.5176, fs); break;
            case 9: case 10: g = std::tan (kPi * std::min (hz, fs * 0.45) / fs); k = 4.05 * res; break;
            case 11: diode.set (hz, res, fs); break;
            case 12: case 13: target = clamp (fs / hz, 2.0, (double) mask - 4.0); if (delay < 0.0) delay = target; fb = std::min (0.985, res * 0.99) * (type == 12 ? 1.0 : -1.0); break;
            case 14:
            {
                static const double F[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
                const double x = clamp (std::log2 (hz / 80.0) / std::log2 (150.0), 0.0, 1.0) * 4.0; const int i = std::min (3, (int) x); const double t = x - i;
                for (int f = 0; f < 3; ++f) sv[(size_t) f].set (F[i][f] * std::pow (F[i + 1][f] / F[i][f], t), 4.0 + 14.0 * res, fs);
                break;
            }
            case 15: { const double t = std::tan (kPi * std::min (hz, fs * 0.45) / fs); apc = (t - 1.0) / (t + 1.0); fb = res * 0.92; break; }
            default: break;
        }
    }

    D2 tick (D2 x)
    {
        if (drive > 0.0) x = { std::tanh (x.l * drive) * driveMakeup(), std::tanh (x.r * drive) * driveMakeup() };
        switch (type)
        {
            case 0: sv[0].tick (x); return sv[0].lp;
            case 1: sv[1].tick (x); sv[0].tick (sv[1].lp); return sv[0].lp;
            case 2: sv[2].tick (x); sv[1].tick (sv[2].lp); sv[0].tick (sv[1].lp); return sv[0].lp;
            case 3: sv[0].tick (x); return sv[0].hp;
            case 4: sv[1].tick (x); sv[0].tick (sv[1].hp); return sv[0].hp;
            case 5: sv[0].tick (x); return sv[0].bp * D2 (std::sqrt (sv[0].k));
            case 6: sv[0].tick (x); sv[1].tick (sv[0].bp); return sv[1].bp * D2 (std::sqrt (sv[0].k * sv[1].k) * 1.3);
            case 7: sv[0].tick (x); return x - sv[0].bp * D2 (sv[0].k);
            case 8: sv[0].tick (x); return x + sv[0].bp * D2 (1.6);
            case 9: case 10: return ladder (x);
            case 11: return diode.tick (x);
            case 12: case 13:
            {
                delay += (target - delay) * 0.004;
                const double p = (double) pos - delay; const double fl = std::floor (p); const int i = (int) fl; const double f = p - fl;
                const D2 y = comb[(size_t) (i & mask)] * D2 (1 - f) + comb[(size_t) ((i + 1) & mask)] * D2 (f);
                damp += (y - damp) * D2 (0.72);
                const D2 v = x + damp * D2 (fb);
                comb[(size_t) (pos & mask)] = { std::tanh (v.l * 0.5) * 2.0, std::tanh (v.r * 0.5) * 2.0 }; pos = (pos + 1) & 0x3FFFFFFF;
                return (x + y * D2 (fb >= 0 ? 0.9 : -0.9)) * D2 (0.6);
            }
            case 14: { D2 y; static const double lv[] = { 1.0, 0.7, 0.4 }; for (size_t f = 0; f < 3; ++f) { sv[f].tick (x); y += sv[f].bp * D2 (sv[f].k * lv[f] * 1.8); } return y; }
            case 15:
            {
                D2 v = x + apFb * D2 (fb);
                for (size_t i = 0; i < 6; ++i) { const D2 y = v * D2 (apc) + apx[i] - apy[i] * D2 (apc); apx[i] = v; apy[i] = y; v = y; }
                apFb = { std::tanh (v.l), std::tanh (v.r) };
                return (x + v) * D2 (0.6);
            }
            default: return x;
        }
    }

private:
    double driveMakeup() const { return 1.0 / std::pow (drive, 0.62); }

    D2 ladder (D2 x)
    {
        const double h = 1.0 / (1.0 + g), G = g * h;
        x = x * D2 (1.0 + k * 0.35);
        const D2 S = (lad[0] * D2 (G * G * G) + lad[1] * D2 (G * G) + lad[2] * D2 (G) + lad[3]) * D2 (h);
        const D2 e = (x - S * D2 (k)) * D2 (1.0 / (1.0 + k * G * G * G * G));
        D2 v { std::tanh (e.l), std::tanh (e.r) }, second;
        for (size_t i = 0; i < 4; ++i)
        {
            const D2 d = (v - lad[i]) * D2 (G), y = d + lad[i];
            lad[i] = y + d; v = y;
            if (i == 1) second = y;
        }
        return type == 10 ? second : v;
    }

    int type = -1, mask = 0, pos = 0;
    double fs = 48000.0, drive = 0.0, g = 0.1, k = 0.0, fb = 0.0, delay = -1.0, target = 100.0, apc = 0.0;
    std::array<Svf<D2>, 3> sv;
    std::array<D2, 4> lad {};
    std::array<D2, 6> apx {}, apy {};
    D2 apFb, damp;
    DiodeLadder diode;
    std::vector<D2> comb;
};
} // namespace mr
