// WALZE: Bassline-Generator. Erst Rhythmus nach Gewichten, dann Tonhöhen, dann Varianten über die Takte
#pragma once
#include "basics.h"

namespace mr
{
struct Scale { const char* name; std::vector<int> steps; };

inline const std::vector<Scale>& scales()
{
    static const std::vector<Scale> s
    {
        { "Moll",              { 0, 2, 3, 5, 7, 8, 10 } }, { "Phrygisch",        { 0, 1, 3, 5, 7, 8, 10 } },
        { "Dorisch",           { 0, 2, 3, 5, 7, 9, 10 } }, { "Harmonisch Moll",  { 0, 2, 3, 5, 7, 8, 11 } },
        { "Phrygisch Dominant",{ 0, 1, 4, 5, 7, 8, 10 } }, { "Lokrisch",         { 0, 1, 3, 5, 6, 8, 10 } },
        { "Moll-Pentatonik",   { 0, 3, 5, 7, 10 } },       { "Dur",              { 0, 2, 4, 5, 7, 9, 11 } },
        { "Mixolydisch",       { 0, 2, 4, 5, 7, 9, 10 } }, { "Chromatisch",      { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    };
    return s;
}

struct Groove
{
    const char* name;
    std::array<float, 16> weight;       // Rangfolge der Schritte, hoch = kommt zuerst
    std::array<float, 16> accent;       // Zuschlag auf die Anschlagstärke
    int minHits, maxHits;               // Trefferzahl pro Takt bei Dichte 0 und 1
    float sustain;                      // 0 kurz .. 1 bis zum nächsten Ton
};

inline const std::vector<Groove>& grooves()
{
    static const std::vector<Groove> g
    {
        { "Rollend",    { .05f,.80f,.95f,.85f, .05f,.78f,.96f,.84f, .05f,.79f,.94f,.86f, .05f,.77f,.97f,.88f }, { 0,-.2f,.5f,.1f, 0,-.2f,.5f,.1f, 0,-.2f,.5f,.1f, 0,-.2f,.5f,.2f }, 4, 14, 0.10f },
        { "Offbeat",    { .10f,.20f,1.0f,.35f, .08f,.22f,.99f,.40f, .12f,.21f,.98f,.38f, .08f,.24f,.97f,.55f }, { 0,-.3f,.6f,-.2f, 0,-.3f,.6f,-.2f, 0,-.3f,.6f,-.2f, 0,-.3f,.6f,.0f }, 4, 10, 0.25f },
        { "Dreierkette",{ .95f,.10f,.25f,.97f, .12f,.30f,.96f,.15f, .45f,.94f,.20f,.28f, .92f,.14f,.90f,.35f }, { .4f,0,0,.3f, 0,0,.4f,0, 0,.3f,0,0, .4f,0,.2f,0 }, 4, 11, 0.20f },
        { "Gebrochen",  { .90f,.12f,.30f,.92f, .10f,.25f,.35f,.96f, .20f,.15f,.94f,.28f, .32f,.50f,.88f,.18f }, { .3f,0,0,.4f, 0,0,0,.5f, 0,0,.3f,0, 0,.1f,.2f,0 }, 3, 11, 0.22f },
        { "Stoisch",    { .90f,.10f,.92f,.12f, .88f,.11f,.93f,.13f, .89f,.10f,.91f,.14f, .87f,.12f,.94f,.30f }, { .1f,0,.3f,0, .1f,0,.3f,0, .1f,0,.3f,0, .1f,0,.3f,0 }, 6, 16, 0.12f },
        { "Ätzend",     { .85f,.70f,.80f,.75f, .60f,.82f,.72f,.78f, .84f,.68f,.81f,.74f, .62f,.83f,.79f,.76f }, { .5f,0,0,.4f, 0,0,.5f,0, .2f,0,0,.5f, 0,.3f,0,0 }, 7, 16, 0.30f },
        { "Tiefgang",   { .97f,.05f,.10f,.20f, .06f,.08f,.80f,.30f, .15f,.10f,.90f,.12f, .08f,.45f,.60f,.10f }, { .3f,0,0,0, 0,0,.1f,0, 0,0,.2f,0, 0,0,0,0 }, 2, 7, 0.75f },
        { "Stolpernd",  { .60f,.88f,.15f,.40f, .90f,.18f,.70f,.95f, .22f,.55f,.91f,.12f, .65f,.93f,.25f,.75f }, { 0,.3f,0,0, .3f,0,0,.5f, 0,0,.4f,0, 0,.4f,0,.1f }, 4, 12, 0.18f },
    };
    return g;
}

struct Note { double start = 0, length = 0.25; int pitch = 36; int velocity = 100; bool glide = false; };   // Zeiten in Vierteln

struct PatternSettings
{
    int root = 5;                 // Tonklasse, 0 = C
    int octave = 1;               // Ableton-Zählung: C3 = 60, also C1 = 36
    int scale = 1, groove = 0, bars = 2;
    double density = 0.5, movement = 0.35, octaveJump = 0.15, glide = 0.1, accent = 0.5, gate = 0.5, humanize = 0.2, kickGap = 0.7;
    uint64_t seed = 1;
};

/** Rohmuster ohne Swing – der wird erst beim Abspielen und beim Export aufgeschlagen. */
inline std::vector<Note> generatePattern (const PatternSettings& s)
{
    const auto& g  = grooves()[(size_t) clamp (s.groove, 0, (int) grooves().size() - 1)];
    const auto& sc = scales()[(size_t) clamp (s.scale, 0, (int) scales().size() - 1)].steps;
    Rng rng (s.seed * 7919 + (uint64_t) s.groove * 104729 + 17);
    const int base = 12 * (s.octave + 2) + s.root;
    const int bars = clamp (s.bars, 1, 8);

    struct Step { bool on = false; int degree = 0; bool up = false; };
    using Bar = std::array<Step, 16>;

    // 1) Rhythmus: Schritte nach Gewicht + etwas Zufall sortieren, die besten N spielen
    std::array<double, 16> rank;
    for (int i = 0; i < 16; ++i)
    {
        rank[(size_t) i] = g.weight[(size_t) i] + rng.bi() * 0.16;
        if (i % 4 == 0) rank[(size_t) i] -= s.kickGap * 1.2;            // Platz für die Kick
    }
    const int allowed = s.kickGap > 0.85 ? 12 : 16;
    const int hits = clamp ((int) std::lround (g.minHits + s.density * (g.maxHits - g.minHits)), 1, std::min (allowed, g.maxHits));
    std::array<int, 16> idx; for (int i = 0; i < 16; ++i) idx[(size_t) i] = i;
    std::stable_sort (idx.begin(), idx.end(), [&] (int a, int b) { return rank[(size_t) a] > rank[(size_t) b]; });

    Bar motif {};
    for (int i = 0; i < hits; ++i) motif[(size_t) idx[(size_t) i]].on = true;

    // 2) Tonhöhen: der Grundton trägt, Bewegung bringt Leitertöne ins Spiel
    const int nDeg = (int) sc.size();
    auto pickDegree = [&] (int previous, int step)
    {
        const double late = step >= 12 ? 0.18 : 0.0;                   // zum Taktende hin unruhiger
        if (! rng.chance (clamp (s.movement * 0.95 + (s.movement > 0.05 ? late : 0.0), 0.0, 1.0))) return 0;
        if (previous != 0 && rng.chance (0.45)) return clamp (previous + (rng.chance (0.5) ? 1 : -1), -2, nDeg);
        // Gewichte: Quinte, Septime unter dem Grundton, Terz, Sekunde, Quarte
        const int five = nDeg >= 7 ? 4 : 3;
        const int table[] = { five, five, -1, -1, 2, 2, 1, 1, 3, nDeg >= 7 ? 5 : 1 };
        return table[rng.below (10)];
    };
    int prev = 0; bool firstHit = true;
    for (int i = 0; i < 16; ++i)
    {
        auto& st = motif[(size_t) i];
        if (! st.on) continue;
        st.degree = firstHit ? 0 : pickDegree (prev, i);
        st.up = ! firstHit && i % 4 != 0 && rng.chance (s.octaveJump);
        prev = st.degree; firstHit = false;
    }

    // 3) Form: A A' A B – das Motiv bleibt erkennbar, der letzte Takt antwortet
    std::vector<Bar> form;
    for (int b = 0; b < bars; ++b)
    {
        Bar v = motif;
        const bool answer = bars > 1 && b == bars - 1;
        const int changes = answer ? 2 + rng.below (2) : (b % 2 == 1 ? 1 : 0);
        for (int c = 0; c < changes; ++c)
        {
            const int st = answer ? 8 + rng.below (8) : 4 + rng.below (12);
            auto& x = v[(size_t) st];
            if (x.on && rng.chance (0.35)) { x.on = false; continue; }
            if (! x.on && (st % 4 != 0 || s.kickGap < 0.5)) x.on = rng.chance (0.5 + 0.5 * s.density);
            if (x.on) { x.degree = pickDegree (prev, st); x.up = rng.chance (s.octaveJump * 1.4); prev = x.degree; }
        }
        bool any = false; for (auto& x : v) any |= x.on;
        form.push_back (any ? v : motif);
    }

    // 4) Töne mit Längen, Anschlag und Glide
    std::vector<Note> out;
    for (int b = 0; b < bars; ++b)
        for (int i = 0; i < 16; ++i)
        {
            const auto& st = form[(size_t) b][(size_t) i];
            if (! st.on) continue;
            const int oct = (int) std::floor ((double) st.degree / nDeg);
            Note n;
            n.pitch = clamp (base + 12 * oct + sc[(size_t) (st.degree - oct * nDeg)] + (st.up ? 12 : 0), 0, 127);
            n.start = b * 4.0 + i * 0.25;
            const double acc = g.accent[(size_t) i] * s.accent;
            n.velocity = clamp ((int) std::lround (88 + acc * 60 + rng.bi() * s.humanize * 14), 1, 127);
            out.push_back (n);
        }
    const double total = bars * 4.0;
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double next = i + 1 < out.size() ? out[i + 1].start : total + out[0].start;
        const double gap = next - out[i].start;
        const double shortLen = 0.25 * (0.25 + 0.75 * s.gate);
        const double longLen = gap * (0.6 + 0.38 * s.gate);
        out[i].length = clamp (mix (shortLen, longLen, (double) g.sustain), 0.05, gap * 0.98);
        const int nextPitch = i + 1 < out.size() ? out[i + 1].pitch : out[0].pitch;
        if (gap <= 0.5 && nextPitch != out[i].pitch && rng.chance (s.glide)) { out[i].glide = true; out[i].length = gap * 1.08; }
        out[i].length = std::min (out[i].length, total - out[i].start + (out[i].glide ? 0.02 : 0.0));
    }
    return out;
}

/** Swing 50..75 %: jede zweite Sechzehntel wandert nach hinten. */
inline double swungPosition (double beats, double swingPercent)
{
    const double pair = std::floor (beats / 0.5 + 1.0e-9), inside = beats - pair * 0.5, r = clamp (swingPercent, 50.0, 75.0) / 100.0 * 0.5;
    return pair * 0.5 + (inside < 0.25 ? inside * r / 0.25 : r + (inside - 0.25) * (0.5 - r) / 0.25);
}

/** Schreibt eine Standard-MIDI-Datei (Format 0, 480 Ticks pro Viertel). */
inline std::vector<uint8_t> writeMidi (const std::vector<Note>& notes, double bpm, double swing, double beatsTotal, const std::string& name)
{
    struct Ev { int64_t t; int order; uint8_t a, b, c; };
    std::vector<Ev> ev;
    for (const auto& n : notes)
    {
        const double s = swungPosition (n.start, swing), e = swungPosition (n.start + n.length, swing);
        const int64_t on = (int64_t) std::llround (s * 480.0), off = std::max (on + 1, (int64_t) std::llround (e * 480.0));
        ev.push_back ({ on, 1, 0x90, (uint8_t) n.pitch, (uint8_t) n.velocity });
        ev.push_back ({ off, 0, 0x80, (uint8_t) n.pitch, 0 });
    }
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& x, const Ev& y) { return x.t != y.t ? x.t < y.t : x.order < y.order; });

    std::vector<uint8_t> trk;
    auto varLen = [&] (uint32_t v)
    {
        uint8_t tmp[5]; int n = 0;
        do { tmp[n++] = v & 0x7F; v >>= 7; } while (v);
        while (n--) trk.push_back ((uint8_t) (tmp[n] | (n ? 0x80 : 0)));
    };
    auto meta = [&] (uint8_t type, std::initializer_list<uint8_t> d) { trk.push_back (0); trk.push_back (0xFF); trk.push_back (type); trk.push_back ((uint8_t) d.size()); trk.insert (trk.end(), d); };
    trk.push_back (0); trk.push_back (0xFF); trk.push_back (0x03); varLen ((uint32_t) name.size()); trk.insert (trk.end(), name.begin(), name.end());
    const uint32_t us = (uint32_t) std::lround (60.0e6 / std::max (20.0, bpm));
    meta (0x51, { (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
    meta (0x58, { 4, 2, 24, 8 });
    int64_t last = 0;
    for (const auto& e : ev) { varLen ((uint32_t) (e.t - last)); last = e.t; trk.push_back (e.a); trk.push_back (e.b); trk.push_back (e.c); }
    varLen ((uint32_t) std::max<int64_t> (0, (int64_t) std::llround (beatsTotal * 480.0) - last));
    trk.push_back (0xFF); trk.push_back (0x2F); trk.push_back (0);

    std::vector<uint8_t> f { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0x01,0xE0, 'M','T','r','k' };
    const uint32_t len = (uint32_t) trk.size();
    for (int sh : { 24, 16, 8, 0 }) f.push_back ((uint8_t) (len >> sh));
    f.insert (f.end(), trk.begin(), trk.end());
    return f;
}
} // namespace mr
