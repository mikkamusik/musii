// SOG: Lautstärkekurven, Auslösung über Takt / Note / Kick, Band-Ducking, Phasenvergleich
#pragma once
#include "filters.h"

namespace mr
{
/** Stützpunkt einer Kurve. y = 1 offen, 0 zu. bend = -1..1 krümmt den Weg zum nächsten Punkt. */
struct CurveNode { float x = 0, y = 1, bend = 0; };

struct DuckShape { const char* name; std::vector<CurveNode> nodes; };

inline float bendCurve (float t, float bend)
{
    // bend > 0: startet flach, endet steil; bend < 0 umgekehrt
    if (std::abs (bend) < 1.0e-3f) return t;
    const float k = bend * 5.0f;
    return (std::exp (k * t) - 1.0f) / (std::exp (k) - 1.0f);
}

inline float evalNodes (const std::vector<CurveNode>& n, float x)
{
    if (n.empty()) return 1.0f;
    if (x <= n.front().x) return n.front().y;
    for (size_t i = 0; i + 1 < n.size(); ++i)
        if (x <= n[i + 1].x)
        {
            const float w = n[i + 1].x - n[i].x;
            const float t = w > 1.0e-6f ? (x - n[i].x) / w : 1.0f;
            return n[i].y + (n[i + 1].y - n[i].y) * bendCurve (t, n[i].bend);
        }
    return n.back().y;
}

/** 16 Werkskurven. x läuft über einen Zyklus. */
inline const std::vector<DuckShape>& factoryShapes()
{
    static const std::vector<DuckShape> s
    {
        { "Kolben",        { { 0, 0 }, { 0.03f, 0, -0.35f }, { 0.55f, 1 }, { 1, 1 } } },
        { "Schleuse",      { { 0, 0, 0.45f }, { 0.75f, 1 }, { 1, 1 } } },
        { "Rumpeln",       { { 0, 0 }, { 0.12f, 0, 0.25f }, { 0.60f, 0.85f }, { 1, 1 } } },
        { "Schwungrad",    { { 0, 0, 0.7f }, { 1, 1 } } },
        { "Rampe",         { { 0, 0 }, { 1, 1 } } },
        { "Fallbeil",      { { 0, 0 }, { 0.25f, 0 }, { 0.27f, 1 }, { 1, 1 } } },
        { "Halbtor",       { { 0, 0 }, { 0.5f, 0 }, { 0.52f, 1 }, { 1, 1 } } },
        { "Offbeat",       { { 0, 0 }, { 0.40f, 0, 0.2f }, { 0.52f, 1 }, { 0.85f, 1, 0.3f }, { 1, 0 } } },
        { "Vorsog",        { { 0, 0, -0.3f }, { 0.45f, 1 }, { 0.82f, 1, 0.5f }, { 1, 0 } } },
        { "Gegenatem",     { { 0, 1, -0.4f }, { 0.5f, 0, 0.4f }, { 1, 1 } } },
        { "Doppelhub",     { { 0, 0, -0.3f }, { 0.30f, 0.9f }, { 0.50f, 0.9f }, { 0.51f, 0.15f, -0.3f }, { 0.85f, 1 }, { 1, 1 } } },
        { "Stolperstein",  { { 0, 0, -0.2f }, { 0.36f, 1 }, { 0.375f, 0.1f, -0.2f }, { 0.74f, 1 }, { 0.75f, 0.35f }, { 1, 1 } } },
        { "Treppe",        { { 0, 0 }, { 0.25f, 0 }, { 0.26f, 0.35f }, { 0.50f, 0.35f }, { 0.51f, 0.7f }, { 0.75f, 0.7f }, { 0.76f, 1 }, { 1, 1 } } },
        { "Vierteiler",    { { 0, 0 }, { 0.24f, 1 }, { 0.25f, 0.2f }, { 0.49f, 1 }, { 0.50f, 0.4f }, { 0.74f, 1 }, { 0.75f, 0.6f }, { 1, 1 } } },
        { "Ausatmen",      { { 0, 1, 0.5f }, { 0.9f, 0, 0 }, { 1, 1 } } },
        { "Welle",         { { 0, 0, 0.35f }, { 0.25f, 0.5f, -0.35f }, { 0.5f, 1, 0.35f }, { 0.75f, 0.5f, -0.35f }, { 1, 0 } } },
    };
    return s;
}

struct DuckSettings
{
    double depth = 1.0;        // 0..1
    double attackMs = 1.0;     // Weg von offen nach zu
    double hold = 0.0;         // 0..0.5 des Zyklus
    double curve = 0.0;        // -1..1 zusätzliche Krümmung
    double length = 1.0;       // 0.1..1 Anteil des Zyklus
    double offset = 0.0;       // -0.5..0.5 des Zyklus
    double smoothMs = 1.5;     // gegen Knackser
};

/** Kurve als Tabelle. Wird außerhalb des Audio-Threads gebaut und dann getauscht. */
struct DuckTable
{
    static constexpr int size = 1024;
    std::array<float, (size_t) size + 1> v {};

    void build (const std::vector<CurveNode>& nodes, const DuckSettings& s)
    {
        for (int i = 0; i <= size; ++i)
        {
            double x = (double) i / size;
            x = x / std::max (0.05, s.length);
            // Halten schiebt den Anstieg nach hinten und staucht den Rest
            if (s.hold > 0.0) x = x < s.hold ? 0.0 : (x - s.hold) / std::max (0.05, 1.0 - s.hold);
            float y = x >= 1.0 ? (s.length < 0.999 ? 1.0f : nodes.back().y) : evalNodes (nodes, (float) x);
            if (s.curve != 0.0) y = std::pow (clamp (y, 0.0f, 1.0f), (float) std::exp2 (-s.curve * 2.0));
            v[(size_t) i] = clamp (y, 0.0f, 1.0f);
        }
    }

    double at (double phase) const
    {
        const double p = clamp (phase, 0.0, 1.0) * size;
        const int i = std::min ((int) p, size - 1);
        return mix ((double) v[(size_t) i], (double) v[(size_t) i + 1], p - i);
    }
};

/** Laufzeit-Teil: Phase -> Verstärkung mit Attack-Weg und Glättung. */
class DuckEnvelope
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { gain = 1.0; lp = 1.0; oneShot = 2.0; }
    void set (const DuckSettings& s)
    {
        attack = std::max (0.02, s.attackMs); smooth = 1.0 - std::exp (-1000.0 / (std::max (0.02, s.smoothMs) * fs));
        slew = 1000.0 / (attack * fs); depth = s.depth; offset = s.offset;
    }

    void trigger() { oneShot = 0.0; }
    bool running() const { return oneShot < 1.0; }
    double oneShotPhase() const { return oneShot; }

    /** Taktgebunden: phase = Position im Zyklus. */
    double tickSync (const DuckTable& t, double phase)
    {
        double p = phase - offset; p -= std::floor (p);
        lastPhase = p;
        return shape (t.at (p));
    }

    /** Einmaliger Ablauf nach trigger(). cycleSamples = Länge des Zyklus. */
    double tickOneShot (const DuckTable& t, double cycleSamples)
    {
        if (oneShot >= 1.0) { lastPhase = 1.0; return shape (1.0); }
        const double p = oneShot - std::max (0.0, offset);
        lastPhase = clamp (p, 0.0, 1.0);
        const double y = p < 0.0 ? 1.0 : t.at (p);
        oneShot += 1.0 / std::max (1.0, cycleSamples);
        return shape (y);
    }

    double phase() const { return lastPhase; }

private:
    double shape (double y)
    {
        const double target = 1.0 - depth * (1.0 - y);
        // nach unten begrenzt der Attack die Geschwindigkeit, nach oben folgt die Kurve frei
        gain = target < gain ? std::max (target, gain - slew) : target;
        lp += (gain - lp) * smooth;
        return lp;
    }

    double fs = 48000.0, attack = 1.0, smooth = 1.0, slew = 1.0, depth = 1.0, offset = 0.0;
    double gain = 1.0, lp = 1.0, oneShot = 2.0, lastPhase = 0.0;
};

/** Erkennt Kick-Einsätze im Sidechain: Tiefpass, schnelle gegen langsame Hüllkurve, Sperrzeit. */
class KickTrigger
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; filt.set (180.0, 0.7071, fs);
        fastC = 1.0 - std::exp (-1000.0 / (0.4 * fs)); fastR = 1.0 - std::exp (-1000.0 / (12.0 * fs));
        slowC = 1.0 - std::exp (-1000.0 / (35.0 * fs)); reset();
    }
    void reset() { filt.reset(); fast = slow = 0.0; lock = 0; armed = true; }
    void set (double thresholdDb, double lockMs) { thr = dbToGain (thresholdDb); lockLen = (int) (lockMs * 0.001 * fs); }

    bool tick (double x)
    {
        filt.tick (x);
        const double a = std::abs (filt.lp);
        fast += (a - fast) * (a > fast ? fastC : fastR);
        slow += (fast - slow) * slowC;
        if (lock > 0) --lock;
        if (! armed && fast < std::max (thr * 0.5, slow * 0.9)) armed = true;
        if (armed && lock == 0 && fast > thr && fast > slow * 1.6)
        {
            armed = false; lock = lockLen;
            return true;
        }
        return false;
    }
    double level() const { return fast; }

private:
    double fs = 48000.0, thr = 0.1, fast = 0.0, slow = 0.0, fastC = 1.0, fastR = 1.0, slowC = 1.0;
    int lock = 0, lockLen = 2400;
    bool armed = true;
    Svf<double> filt;
};

//==============================================================================
/** Vergleicht Kick und Bass im Tiefband: Korrelation und beste Verschiebung. */
struct PhaseReport
{
    double correlation = 0.0;       // -1..1 über den Abschnitt, in dem beide klingen
    double bestShiftMs = 0.0;       // positiv: Bass später
    double bestCorrelation = 0.0;
    double sumDb = 0.0;             // Pegel der Summe gegen zwei unkorrelierte Signale
    bool valid = false;
};

inline PhaseReport comparePhase (const std::vector<float>& kick, const std::vector<float>& bass, double fs, double maxShiftMs = 12.0)
{
    PhaseReport r;
    const int n = (int) std::min (kick.size(), bass.size());
    const int M = std::min (n / 4, (int) (maxShiftMs * 0.001 * fs));
    double ek = 0, eb = 0;
    for (int i = 0; i < n; ++i) { ek += (double) kick[(size_t) i] * kick[(size_t) i]; eb += (double) bass[(size_t) i] * bass[(size_t) i]; }
    if (ek < n * 1.0e-8 || eb < n * 1.0e-8) return r;

    auto corr = [&] (int shift)
    {
        double s = 0, a = 0, b = 0;
        for (int i = std::max (0, shift); i < std::min (n, n + shift); ++i)
        {
            const double k = kick[(size_t) i], v = bass[(size_t) (i - shift)];
            s += k * v; a += k * k; b += v * v;
        }
        return a > 0 && b > 0 ? s / std::sqrt (a * b) : 0.0;
    };
    r.correlation = corr (0);
    r.bestCorrelation = r.correlation;
    for (int s = -M; s <= M; ++s)
        if (const double c = corr (s); c > r.bestCorrelation + 1.0e-6) { r.bestCorrelation = c; r.bestShiftMs = 1000.0 * s / fs; }
    const double c0 = 2.0 * r.correlation * std::sqrt (ek * eb);
    r.sumDb = 10.0 * std::log10 (std::max (1.0e-6, (ek + eb + c0) / (ek + eb)));
    r.valid = true;
    return r;
}
} // namespace mr
