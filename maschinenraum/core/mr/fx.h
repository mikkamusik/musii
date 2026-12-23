// Effekte der Instrumente. Jeder Block: prepare, set(...), tick(D2) -> D2
#pragma once
#include "clipper.h"

namespace mr
{
struct DelayLine
{
    std::vector<float> b; int mask = 0, w = 0;
    void prepare (int maxSamples) { int s = 1; while (s < maxSamples + 4) s <<= 1; b.assign ((size_t) s, 0.0f); mask = s - 1; w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void push (double x) { b[(size_t) w] = (float) x; w = (w + 1) & mask; }
    double tap (int d) const { return b[(size_t) ((w - d) & mask)]; }
    double tapf (double d) const
    {
        const int i = (int) d; const double f = d - i;
        return b[(size_t) ((w - i) & mask)] * (1.0 - f) + b[(size_t) ((w - i - 1) & mask)] * f;
    }
};

//==============================================================================
class Distortion
{
public:
    static const std::vector<const char*>& names() { static const std::vector<const char*> n { "Band", "Röhre", "Kante", "Falter", "Gleichrichter", "Diode" }; return n; }

    void prepare (double sampleRate) { fs = sampleRate; os.prepare (2, false); dry.prepare (sampleRate); reset(); }
    void reset() { os.reset(); pre.reset(); post.reset(); dcL.reset(); dcR.reset(); dry.clear(); }
    void set (int t, double amount, double tone, double wet)
    {
        type = t; gain = dbToGain (amount * 40.0); m = wet;
        // Klang: vor der Verzerrung kippen, danach zurückkippen
        const double tilt = (tone - 0.5) * 18.0;
        cPre = design::shelf (false, 900.0, 0.5, tilt, fs); cPost = design::shelf (false, 900.0, 0.5, -tilt * 0.5, fs);
        make = 1.0 / std::pow (gain, type == 3 ? 0.35 : 0.7);
        dcL.prepare (fs, 8.0); dcR.prepare (fs, 8.0);
    }
    D2 tick (D2 x)
    {
        const D2 p = pre.tick (x, cPre) * D2 (gain);
        D2 y = os.process (p, [this] (D2 v) { return D2 (shape (v.l), shape (v.r)); });
        y = post.tick (y, cPost); y = D2 (dcL.tick (y.l), dcR.tick (y.r)) * D2 (make);
        // trockenes Signal um die Laufzeit des Oversamplings verzögert, sonst entsteht ein Kammfilter
        return dry.tick (x, os.latencySamples()) * D2 (1.0 - m) + y * D2 (m);
    }
private:
    struct Align { std::array<D2, 32> b {}; int w = 0; void prepare (double) { clear(); } void clear() { b.fill ({}); w = 0; } D2 tick (D2 x, int d) { b[(size_t) w] = x; const D2 y = b[(size_t) ((w - d) & 31)]; w = (w + 1) & 31; return y; } };
    double shape (double x) const
    {
        switch (type)
        {
            case 0: return std::tanh (x);
            case 1: return x >= 0 ? 1.0 - std::exp (-x) : -0.85 * (1.0 - std::exp (x / 0.85 * 0.8));
            case 2: return clamp (x, -1.0, 1.0);
            case 3: return std::sin (x * 1.2);
            case 4: return std::tanh (mix (x, std::abs (x), 0.65));
            default: { const double a = std::abs (x); return (x < 0 ? -1.0 : 1.0) * (a < 0.35 ? a * a / 0.7 : std::min (1.0, a - 0.175)); }
        }
    }
    double fs = 48000, gain = 1, m = 1, make = 1; int type = 0;
    Oversampler os; BiquadCoefs cPre, cPost; BiquadState<D2> pre, post; DcBlocker dcL, dcR; Align dry;
};

/** Körnung: Abtastrate und Wortbreite alter Sampler. */
class Grit
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { hold = {}; ph = 1.0; f1.reset(); }
    void set (double rateHz, double bits, double wet) { step = std::min (1.0, rateHz / fs); q = std::exp2 (bits - 1.0); m = wet; f1.set (std::min (rateHz * 0.75, fs * 0.45), 0.7071, fs); }
    D2 tick (D2 x)
    {
        ph += step;
        if (ph >= 1.0) { ph -= 1.0; hold = { std::round (x.l * q) / q, std::round (x.r * q) / q }; }
        f1.tick (hold);
        return x * D2 (1.0 - m) + f1.lp * D2 (m);
    }
private:
    double fs = 48000, step = 1, q = 32768, m = 1, ph = 1; D2 hold; Svf<D2> f1;
};

class ToneStage
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { a.reset(); b.reset(); c.reset(); }
    void set (double low, double midHz, double mid, double high)
    {
        if (low == l0 && midHz == f0 && mid == m0 && high == h0) return;
        l0 = low; f0 = midHz; m0 = mid; h0 = high;
        ca = design::shelf (true, 110.0, 0.7071, low, fs); cb = design::bell (midHz, 0.9, mid, fs); cc = design::shelf (false, 5500.0, 0.7071, high, fs);
    }
    D2 tick (D2 x) { return c.tick (b.tick (a.tick (x, ca), cb), cc); }
private:
    double fs = 48000, l0 = 0, f0 = 0, m0 = 0, h0 = 0; BiquadCoefs ca, cb, cc; BiquadState<D2> a, b, c;
};

class Chorus
{
public:
    void prepare (double sampleRate) { fs = sampleRate; l.prepare ((int) (fs * 0.06)); r.prepare ((int) (fs * 0.06)); reset(); }
    void reset() { l.clear(); r.clear(); }
    void set (double hz, double depth, double wet) { inc = hz / fs; dep = depth; m = wet; }
    D2 tick (D2 x)
    {
        l.push (x.l); r.push (x.r);
        ph += inc; if (ph >= 1.0) ph -= 1.0;
        D2 y;
        for (int i = 0; i < 3; ++i)
        {
            const double p = ph + i / 3.0, s = std::sin (kTwoPi * p), c = std::sin (kTwoPi * (p + 0.23));
            const double base = 0.0075 + 0.0042 * i, d = 0.0032 * dep;
            const double a = l.tapf ((base + d * (1 + s)) * fs), b = r.tapf ((base * 1.07 + d * (1 + c)) * fs);
            y += i == 0 ? D2 (a, b) : i == 1 ? D2 (b * 0.6 + a * 0.4, a * 0.6 + b * 0.4) : D2 (a * 0.8, b * 0.8);
        }
        return x * D2 (1.0 - 0.5 * m) + y * D2 (0.5 * m);
    }
private:
    double fs = 48000, inc = 0, dep = 0, m = 0, ph = 0; DelayLine l, r;
};

class Phaser
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { x1 = {}; y1 = {}; fbk = {}; }
    void set (double hz, double depth, double feedback, double wet) { inc = hz / fs; dep = depth; fb = feedback * 0.9; m = wet; }
    D2 tick (D2 x)
    {
        if ((cnt++ & 7) == 0)
        {
            ph += inc * 8; if (ph >= 1.0) ph -= 1.0;
            auto co = [&] (double p) { const double f = 220.0 * std::pow (28.0, 0.5 + 0.5 * dep * std::sin (kTwoPi * p)); const double t = std::tan (kPi * std::min (f, fs * 0.45) / fs); return (t - 1) / (t + 1); };
            c = { co (ph), co (ph + 0.22) };
        }
        D2 v = x + fbk * D2 (fb);
        for (size_t i = 0; i < 6; ++i) { const D2 y = v * c + x1[i] - y1[i] * c; x1[i] = v; y1[i] = y; v = y; }
        fbk = { std::tanh (v.l), std::tanh (v.r) };
        return x * D2 (1.0 - 0.5 * m) + v * D2 (0.5 * m);
    }
private:
    double fs = 48000, inc = 0, dep = 0, fb = 0, m = 0, ph = 0; int cnt = 0; D2 c, fbk; std::array<D2, 6> x1 {}, y1 {};
};

class Echo
{
public:
    void prepare (double sampleRate) { fs = sampleRate; l.prepare ((int) (fs * 4.2)); r.prepare ((int) (fs * 4.2)); time.prepare (fs, 60.0); reset(); }
    void reset() { l.clear(); r.clear(); lp.reset(); hp.reset(); }
    void set (double seconds, double feedback, double tone, double cross, double wet)
    {
        time.set (clamp (seconds, 0.002, 4.0) * fs); if (time.value <= 0) time.snap (time.target);
        fb = feedback; x = cross; m = wet; lp.set (400.0 * std::pow (40.0, tone), 0.6, fs); hp.set (110.0, 0.7071, fs);
    }
    D2 tick (D2 in)
    {
        const double t = time.tick();
        D2 y { l.tapf (t), r.tapf (t) };
        lp.tick (y); hp.tick (lp.lp); y = { std::tanh (hp.hp.l), std::tanh (hp.hp.r) };
        const double mono = 0.5 * (in.l + in.r);
        // cross = 1: Eingang nur links, Rückweg gekreuzt -> Ping-Pong
        l.push (mix (in.l, mono * 1.3, x) + fb * mix (y.l, y.r, x)); r.push (mix (in.r, 0.0, x) + fb * mix (y.r, y.l, x));
        return in + y * D2 (m);
    }
private:
    double fs = 48000, fb = 0, x = 0, m = 0; DelayLine l, r; Smoother time; Svf<D2> lp, hp;
};

/** Hall: acht rückgekoppelte Leitungen (Householder), davor vier Diffusoren je Seite. */
class Reverb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; pre.prepare ((int) (fs * 0.26));
        for (size_t i = 0; i < 8; ++i) lines[i].prepare ((int) (fs * 0.24));
        for (auto& c : dif) for (auto& d : c) d.prepare ((int) (fs * 0.03));
        sizeS.prepare (fs, 250.0); sizeS.snap (1.0); reset();
    }
    void reset() { pre.clear(); for (auto& d : lines) d.clear(); for (auto& c : dif) for (auto& d : c) d.clear(); damp.fill (0); low.fill (0); inHp.reset(); }
    void set (double decaySec, double size, double predelayMs, double damping, double lowCutHz, double wet)
    {
        rt = std::max (0.1, decaySec); sizeS.set (0.35 + 1.35 * size); preD = std::max (1.0, predelayMs * 0.001 * fs); m = wet;
        dc = std::exp (-kTwoPi * (900.0 * std::pow (18.0, 1.0 - damping)) / fs); inHp.set (lowCutHz, 0.7071, fs);
    }
    D2 tick (D2 x)
    {
        pre.push (0.5 * (x.l + x.r)); side = 0.5 * (x.l - x.r);
        inHp.tick (pre.tapf (preD));
        double a = inHp.hp + side * 0.6, b = inHp.hp - side * 0.6;
        static constexpr double dl[2][4] = { { 0.00487, 0.00361, 0.01273, 0.00931 }, { 0.00511, 0.00337, 0.01327, 0.00887 } };
        for (size_t i = 0; i < 4; ++i) { a = ap (dif[0][i], a, dl[0][i]); b = ap (dif[1][i], b, dl[1][i]); }

        static constexpr double len[8] = { 0.0411, 0.0473, 0.0537, 0.0613, 0.0679, 0.0757, 0.0839, 0.0923 };
        const double sz = sizeS.tick();
        if ((cnt++ & 15) == 0)
        {
            ph += 16.0 * 0.31 / fs; if (ph >= 1) ph -= 1;
            for (size_t i = 0; i < 8; ++i) { mod[i] = 0.00022 * std::sin (kTwoPi * (ph * (1.0 + 0.13 * (double) i) + 0.125 * (double) i)); g[i] = std::pow (10.0, -3.0 * len[i] * sz / rt); }
        }
        std::array<double, 8> v; double sum = 0;
        for (size_t i = 0; i < 8; ++i)
        {
            const double y = lines[i].tapf ((len[i] * sz + mod[i]) * fs);
            damp[i] = y + (damp[i] - y) * dc; v[i] = damp[i] * g[i]; sum += v[i];
        }
        sum *= 0.25;
        for (size_t i = 0; i < 8; ++i) lines[i].push (v[i] - sum + ((i & 1) ? b : a) * 0.35);
        const D2 y { v[0] - v[2] + v[4] - v[6] + 0.35 * (v[1] + v[5]), v[1] - v[3] + v[5] - v[7] + 0.35 * (v[0] + v[4]) };
        return x * D2 (1.0 - m * 0.35) + y * D2 (m * 0.8);
    }
private:
    double ap (DelayLine& d, double x, double sec) { const double z = d.tapf (sec * fs), v = x - 0.62 * z; d.push (v); return z + 0.62 * v; }
    double fs = 48000, rt = 2, preD = 1, dc = 0, m = 0, side = 0, ph = 0; int cnt = 0;
    DelayLine pre; std::array<DelayLine, 8> lines; std::array<std::array<DelayLine, 4>, 2> dif;
    std::array<double, 8> damp {}, low {}, g {}, mod {}; Svf<double> inHp; Smoother sizeS;
};

/** Presse: drei Bänder, leise Anteile hoch, laute herunter. */
class Press
{
public:
    void prepare (double sampleRate) { fs = sampleRate; tb.set (140.0, 2600.0, fs); reset(); }
    void reset() { tb.reset(); env.fill (1.0e-4); }
    void set (double amount, double speed, double wet) { amt = amount; att = 1 - std::exp (-1000.0 / ((8.0 - 7.0 * speed) * fs)); rel = 1 - std::exp (-1000.0 / ((220.0 - 180.0 * speed) * fs)); m = wet; }
    D2 tick (D2 x)
    {
        std::array<D2, 3> b; tb.split (x, b[0], b[1], b[2]);
        const D2 dry = b[0] + b[1] + b[2]; D2 y;
        static constexpr double ref[] = { 0.20, 0.13, 0.085 };
        for (size_t i = 0; i < 3; ++i)
        {
            const double p = maxAbs (b[i]); env[i] += (p - env[i]) * (p > env[i] ? att : rel);
            if ((cnt & 7) == 0)
            {
                const double over = gainToDb (env[i] / ref[i], -90.0);
                const double gdb = over > 0 ? -over * 0.75 * amt : std::min (-over * 0.55, 18.0) * amt * clamp ((over + 75.0) / 25.0, 0.0, 1.0);
                gn[i] = dbToGain (gdb);
            }
            sm[i] += (gn[i] - sm[i]) * 0.02; y += b[i] * D2 (sm[i]);
        }
        ++cnt;
        return dry * D2 (1.0 - m) + y * D2 (m);
    }
private:
    double fs = 48000, amt = 0, att = 0, rel = 0, m = 0; int cnt = 0; ThreeBand<D2> tb; std::array<double, 3> env {}, gn { 1, 1, 1 }, sm { 1, 1, 1 };
};

class Width
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { a.reset(); b.reset(); }
    void set (double width, double monoBelow) { w = width; on = monoBelow > 21.0; a.set (monoBelow, 0.5412, fs); b.set (monoBelow, 1.3066, fs); }
    D2 tick (D2 x)
    {
        const double m = 0.5 * (x.l + x.r); double s = 0.5 * (x.l - x.r) * w;
        if (on) { a.tick (s); b.tick (a.hp); s = b.hp; }
        return { m + s, m - s };
    }
private:
    double fs = 48000, w = 1; bool on = false; Svf<double> a, b;
};
} // namespace mr
