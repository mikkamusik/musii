// Synth-Engine: drei Oszillatoren mit sechs Bauarten, zwei Filter, Modulationsmatrix, Effektkette
#pragma once
#include <mutex>
#include "duck.h"
#include "synthparams.h"

namespace mr
{
struct AudioData
{
    std::vector<float> l, r;
    double rate = 48000.0, baseHz = 0.0;
    std::string name;
    float at (const std::vector<float>& c, double p) const
    {
        const int n = (int) c.size(), i = (int) p;
        if (i < 1 || i + 2 >= n) return i >= 0 && i < n ? c[(size_t) i] : 0.0f;
        const float f = (float) (p - i), a = c[(size_t) i - 1], b = c[(size_t) i], d = c[(size_t) i + 1], e = c[(size_t) i + 2];
        const float c1 = 0.5f * (d - a), c2 = a - 2.5f * b + 2.0f * d - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - d);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
};

/** Berechnete Klangflächen für die Körner-Bauart. */
namespace textures
{
    inline std::shared_ptr<const AudioData> get (int index)
    {
        static std::mutex lock; static std::array<std::shared_ptr<const AudioData>, 8> cache;
        index = clamp (index, 0, (int) sy::textureNames().size() - 1);
        const std::lock_guard<std::mutex> guard (lock);
        if (cache[(size_t) index]) return cache[(size_t) index];
        auto a = std::make_shared<AudioData>(); a->name = sy::textureNames()[(size_t) index]; a->baseHz = 110.0;
        const int n = 48000 * 4; std::vector<double> l ((size_t) n), r ((size_t) n); Rng rng (31 + (uint64_t) index);
        auto partial = [&] (double hz, double amp, double pan, double decay, int start, double wob)
        {
            double ph = rng.uni() * kTwoPi; const double gl = amp * std::sqrt (0.5 * (1 - pan)), gr = amp * std::sqrt (0.5 * (1 + pan)), wr = 0.2 + rng.uni() * 0.7, wp = rng.uni() * kTwoPi;
            double e = 1.0; const double de = decay > 0 ? std::exp (-1.0 / (decay * 48000)) : 1.0;
            for (int i = start; i < n && e > 1e-4; ++i)
            {
                ph += kTwoPi * hz * (1 + wob * std::sin (kTwoPi * wr * i / 48000 + wp)) / 48000;
                const double v = std::sin (ph) * e * (0.75 + 0.25 * std::sin (kTwoPi * wr * 0.6 * i / 48000 + wp)); l[(size_t) i] += v * gl; r[(size_t) i] += v * gr; e *= de;
            }
        };
        switch (index)
        {
            case 0:
                for (int v = 0; v < 4; ++v)
                    for (int h = 1; h <= 32; ++h)
                    {
                        const double hz = 110.0 * h * (1 + rng.bi() * 0.004), f = std::exp (-0.5 * std::pow (std::log2 (hz / 620) / 0.35, 2)) + 0.5 * std::exp (-0.5 * std::pow (std::log2 (hz / 1150) / 0.2, 2)) + 0.3 * std::exp (-0.5 * std::pow (std::log2 (hz / 2800) / 0.15, 2));
                        partial (hz, 0.5 * (f + 0.1) / std::sqrt (h), rng.bi(), 0, 0, 0.003);
                    }
                break;
            case 1:
                for (int e = 0; e < 60; ++e)
                {
                    const int at = rng.below (n - 9000); const double b = 110.0 * std::exp2 (rng.below (4)), pan = rng.bi();
                    for (double q : { 1.0, 2.756, 5.404, 8.933, 13.34 }) partial (b * q * (1 + rng.bi() * 0.01), 0.35 * rng.uni() / std::sqrt (q), pan, 0.05 + 0.4 * rng.uni() / std::sqrt (q), at, 0);
                }
                break;
            case 2:
            {
                Svf<double> f1, f2; double held = 0;
                for (int i = 0; i < n; ++i)
                {
                    if ((i & 31) == 0) { const double t = (double) i / n; f1.set (300 * std::pow (12.0, 0.5 + 0.5 * std::sin (kTwoPi * t * 3)), 6, 48000); f2.set (1800 + 1500 * std::sin (kTwoPi * t * 7), 9, 48000); if (rng.chance (0.02)) held = rng.uni(); }
                    f1.tick (rng.bi()); f2.tick (rng.bi() * (0.3 + held)); const double c = rng.chance (0.0006) ? rng.bi() * 3 : 0;
                    l[(size_t) i] = f1.bp * 0.7 + f2.bp * 0.4 + c; r[(size_t) i] = f1.bp * 0.4 + f2.bp * 0.7 - c * 0.5;
                }
                break;
            }
            default:
                for (int h = 1; h <= 40; ++h) partial (55.0 * h * (1 + rng.bi() * 0.002), 0.9 / std::pow (h, 1.1) * (h % 3 == 0 ? 1.6 : 0.8), rng.bi() * 0.6, 0, 0, 0.001);
                for (int e = 0; e < 10; ++e) { const int at = rng.below (n - 20000); for (double q : { 1.0, 1.51, 2.31, 3.17, 4.6, 6.8 }) partial (180 * q * (1 + rng.bi() * 0.03), 0.5 * rng.uni(), rng.bi(), 0.12 + rng.uni() * 0.3, at, 0); }
                break;
        }
        double e = 1e-12; for (int i = 0; i < n; ++i) e += 0.5 * (l[(size_t) i] * l[(size_t) i] + r[(size_t) i] * r[(size_t) i]);
        const double g = 0.27 / std::sqrt (e / n);          // gleiche Lautheit, einzelne Spitzen weich begrenzt
        a->l.resize ((size_t) n); a->r.resize ((size_t) n);
        for (int i = 0; i < n; ++i) { a->l[(size_t) i] = (float) std::tanh (l[(size_t) i] * g); a->r[(size_t) i] = (float) std::tanh (r[(size_t) i] * g); }
        cache[(size_t) index] = a; return a;
    }
} // namespace textures

struct Transport { double bpm = 130.0, ppq = 0.0; bool playing = false; };

class SynthEngine
{
public:
    static constexpr int blockSize = 16, maxVoices = 24, slowRate = 64;

    SynthEngine() { for (auto& v : voices) v = std::make_unique<Voice>(); const auto& d = sy::defs(); for (int i = 0; i < sy::total; ++i) { real[(size_t) i] = d[(size_t) i].def; norm[(size_t) i] = d[(size_t) i].toNorm (d[(size_t) i].def); } for (int i = 0; i < sy::numFx; ++i) fxOrder[(size_t) i] = defaultOrder()[(size_t) i]; held.reserve (256); sustained.reserve (256); routes.reserve (sy::numSlots); rebuildMatrix(); }

    static const std::array<int, sy::numFx>& defaultOrder() { static const std::array<int, sy::numFx> o { 0, 1, 2, 7, 4, 3, 5, 6, 8, 9 }; return o; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& v : voices) { v->prepare (fs); v->active = false; }
        drive.prepare (fs); grit.prepare (fs); tone.prepare (fs); chorus.prepare (fs); phaser.prepare (fs); echo.prepare (fs); hall.prepare (fs); press.prepare (fs); width.prepare (fs);
        limGain = 1.0; loadSources();
    }

    void reset() { for (auto& v : voices) v->active = false; drive.reset(); grit.reset(); tone.reset(); chorus.reset(); phaser.reset(); echo.reset(); hall.reset(); press.reset(); width.reset(); held.clear(); sustained.clear(); newest = nullptr; limGain = 1.0; }

    //---- Parameter (Audio-Thread) ----
    void setParam (int index, float value)
    {
        if (real[(size_t) index] == value) return;
        real[(size_t) index] = value; norm[(size_t) index] = sy::defs()[(size_t) index].toNorm (value);
        if (index >= sy::slotBase && index < sy::globBase) matrixDirty = true;
    }
    float param (int index) const { return real[(size_t) index]; }
    void setFxOrder (const std::array<int, sy::numFx>& o) { fxOrder = o; }

    //---- Quellen (Nachrichten-Thread) ----
    /** Lädt Tabelle oder Teiltonsatz für einen Oszillator. Nicht im Audio-Thread aufrufen. */
    bool loadSource (int i, int e, int s)
    {
        auto& l = loaded[(size_t) i];
        if (l.engine == e && l.source == s && l.userVersion == user[(size_t) i].version) return false;
        Source n;
        if (e == sy::eTable) n.table = tables::get (s);
        if (e == sy::ePartials) n.model = s >= (int) spectra::names().size() && user[(size_t) i].model ? user[(size_t) i].model : spectra::get (s);
        if (e == sy::eGrains) n.audio = s >= (int) sy::textureNames().size() && user[(size_t) i].audio ? user[(size_t) i].audio : textures::get (s);
        if (e == sy::eSample) n.audio = user[(size_t) i].audio ? user[(size_t) i].audio : textures::get (0);
        l = { e, s, user[(size_t) i].version };
        publish (i, std::move (n));
        return true;
    }
    /** Dasselbe für alle drei nach den zuletzt gesetzten Parametern (Tests, prepare). */
    bool loadSources()
    {
        bool any = false;
        for (int i = 0; i < sy::numOsc; ++i) any |= loadSource (i, (int) real[(size_t) sy::osc (i, sy::oEngine)], (int) real[(size_t) sy::osc (i, sy::oSource)]);
        return any;
    }

    /** Eigene Audiodatei: wird für Datei und Körner direkt genutzt und für die Obertöne zerlegt. */
    void setUserAudio (int oscIndex, std::shared_ptr<const AudioData> a)
    {
        auto& u = user[(size_t) oscIndex]; u.audio = a; u.model.reset(); ++u.version;
        if (a)
        {
            std::vector<float> mono (a->l.size()); for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (a->l[i] + (i < a->r.size() ? a->r[i] : a->l[i]));
            auto m = resynthesize (mono, a->rate); m->name = a->name;
            auto withBase = std::make_shared<AudioData> (*a); if (withBase->baseHz <= 0) withBase->baseHz = m->baseHz;
            u.audio = withBase; u.model = m;
        }
        if (const auto l = loaded[(size_t) oscIndex]; l.engine >= 0) loadSource (oscIndex, l.engine, l.source);
    }
    std::shared_ptr<const AudioData> userAudio (int i) const { return user[(size_t) i].audio; }
    std::shared_ptr<const PartialModel> userModel (int i) const { return user[(size_t) i].model; }

    void setDrawnLfo (int i, const std::vector<CurveNode>& nodes)
    {
        DuckTable t; t.build (nodes, {});
        const std::lock_guard<std::mutex> g (lfoLock); drawn[(size_t) i] = t; drawnDirty = true;
    }

    //---- Noten ----
    void noteOn (int note, float velocity)
    {
        if (velocity <= 0.0f) { noteOff (note); return; }
        const bool mono = real[(size_t) sy::glob (sy::gVoices)] > 0.5f, legatoMode = real[(size_t) sy::glob (sy::gVoices)] > 1.5f;
        const auto& offsets = sy::chordOffsets ((int) real[(size_t) sy::glob (sy::gChord)]);
        if (held.size() < held.capacity()) held.push_back (note);
        if (mono)
        {
            bool any = false, legato = false;
            for (auto& v : voices) if (v->active) { any = true; legato |= v->held && held.size() > 1; }
            if (any)
            {
                for (auto& v : voices)
                {
                    if (! v->active) continue;
                    v->root = note; v->target = note + v->interval; v->held = true;
                    if (legatoMode && ! legato) v->glide = v->target;               // Legato gleitet nur zwischen gebundenen Tönen
                    if (! legato || ! legatoMode) { v->vel = velocity; v->retrigger (*this, legato); }
                }
                lastNote = note;
                return;
            }
        }
        const int from = lastNote;
        for (int o : offsets) startVoice (note, o, from, velocity);
        lastNote = note;
    }

    void noteOff (int note)
    {
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        const bool mono = real[(size_t) sy::glob (sy::gVoices)] > 0.5f;
        if (mono && ! held.empty())
        {   // zurück auf die zuletzt gehaltene Taste
            for (auto& v : voices) if (v->active && v->held) { v->root = held.back(); v->target = held.back() + v->interval; }
            lastNote = held.back();
            return;
        }
        if (sustain) { if (sustained.size() < sustained.capacity()) sustained.push_back (note); return; }
        for (auto& v : voices) if (v->active && v->held && (v->root == note || mono)) v->release();
    }

    void allNotesOff() { held.clear(); sustained.clear(); for (auto& v : voices) if (v->active) v->release(); }
    void pitchBend (float x) { bend = x; }
    void modWheel (float x)  { wheel = x; }
    void pressure (float x)  { press01 = x; }
    void sustainPedal (bool down)
    {
        sustain = down;
        if (down) return;
        for (auto& v : voices) if (v->active && v->held && std::find (held.begin(), held.end(), v->root) == held.end()) v->release();
        sustained.clear();
    }

    int activeVoices() const { int n = 0; for (auto& v : voices) n += v->active; return n; }
    /** Für die Anzeige: Werte der Modulationsquellen der jüngsten Stimme. */
    float displaySource (int s) const { return shown[(size_t) s].load (std::memory_order_relaxed); }

    //---- Audio ----
    void render (float* L, float* R, int n, Transport t)
    {
        takeSources();
        if (matrixDirty) rebuildMatrix();
        while (n > 0)
        {
            const int k = std::min (n, blockSize);
            renderBlock (L, R, k, t);
            L += k; R += k; n -= k;
            if (t.playing) t.ppq += k * t.bpm / (60.0 * fs);
        }
    }

private:
    //==========================================================================
    struct Source { std::shared_ptr<const WaveTable> table; std::shared_ptr<const PartialModel> model; std::shared_ptr<const AudioData> audio; };
    struct Loaded { int engine = -1, source = -1, userVersion = -1; };
    struct User { std::shared_ptr<const AudioData> audio; std::shared_ptr<const PartialModel> model; int version = 0; };

    struct Envelope
    {
        enum Stage { idle, attack, hold, decay, sustain, release } stage = idle;
        double t = 0, value = 0, from = 0;
        void start (bool keep) { from = keep ? value : 0.0; if (! keep) value = 0; stage = attack; t = 0; }
        void off() { if (stage != idle && stage != release) { from = value; stage = release; t = 0; } }
        static double bent (double x, double k) { return k < 0.01 ? x : (1.0 - std::exp (-k * x)) / (1.0 - std::exp (-k)); }
        void tick (double ms, double a, double h, double d, double s, double r, double curve)
        {
            const double k = curve * 8.0;
            // mehrere Phasen pro Block möglich, damit kurze Zeiten exakt bleiben
            for (int guard = 0; guard < 5 && ms > 0; ++guard)
            {
                auto advance = [&] (double len, Stage next) { const double left = len - t; if (ms < left) { t += ms; ms = 0; return false; } ms -= std::max (0.0, left); t = 0; stage = next; return true; };
                switch (stage)
                {
                    case idle: value = 0; return;
                    case attack:  if (! advance (a, hold)) value = from + (1.0 - from) * (t / a); else value = 1.0; break;
                    case hold:    value = 1.0; advance (h, decay); break;
                    case decay:   if (! advance (d, Envelope::sustain)) value = 1.0 + (s - 1.0) * bent (t / d, k); else value = s; break;
                    case sustain: value += (s - value) * 0.2; if (s <= 1.0e-5 && value < 1.0e-4) { value = 0; stage = idle; } return;
                    case release: if (! advance (r, idle)) value = from * (1.0 - bent (t / r, k)); else value = 0; break;
                }
            }
        }
    };

    struct LfoState { double phase = 0, held = 0, next = 0, last = 0; bool done = false; };

    struct Grain { bool on = false; double pos = 0, inc = 0, ph = 0, phInc = 0; float gl = 0, gr = 0; };

    struct OscState
    {
        std::array<double, 8> phase {};
        PartialBank bank;
        std::array<float, PartialBank::maxPartials> decay {}, level {};
        std::array<Grain, 24> grains;
        double scan = 0, nextGrain = 0, samplePos = 0, frame = 0, noisePh = 1;
        int slow = 0, partials = 0; bool fresh = true;
        float gl = 0, gr = 0, nl = 0, nr = 0, lpL = 0, lpR = 0, gLow = 0, gLowR = 0, knock = 0; Svf<double> knockBp;
        float lastW = -1, lastStretch = -1, lastTilt = -99; std::array<float, PartialBank::maxPartials> tilt {};
    };

    struct Voice
    {
        bool active = false, held = false, join = false; int root = 0, interval = 0; double target = 60, glide = 60; D2 last, offset; float vel = 1, rnd = 0; uint64_t age = 0;
        std::array<Envelope, sy::numEnv> env; std::array<LfoState, sy::numLfo> lfo; std::array<OscState, sy::numOsc> osc; std::array<VoiceFilter, sy::numFlt> flt;
        std::array<float, sy::numSources> src {}; std::array<float, sy::numSlots> acc {};
        double amp = 0, drift = 0, driftTarget = 0; int driftCount = 0; Rng rng { 1 };

        void prepare (double fs) { for (auto& f : flt) f.prepare (fs); }
        void release() { held = false; for (auto& e : env) e.off(); }
        void retrigger (SynthEngine& e, bool keepPhase)
        {
            for (auto& x : env) x.start (true);
            for (int i = 0; i < sy::numLfo; ++i) if ((int) e.real[(size_t) sy::lfo (i, sy::lMode)] != 0) lfo[(size_t) i] = {};
            if (! keepPhase) { for (auto& o : osc) o.fresh = true; join = true; }
        }
    };

    void startVoice (int root, int interval, int from, float velocity)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (! x->active) { v = x.get(); break; }
        if (v == nullptr)
        {   // die älteste losgelassene, sonst die älteste Stimme übernehmen
            for (auto& x : voices) if (! x->held && (v == nullptr || x->age < v->age)) v = x.get();
            if (v == nullptr) for (auto& x : voices) if (v == nullptr || x->age < v->age) v = x.get();
            v->join = true;                              // Sprung zwischen altem und neuem Klang wird ausgeblendet
        }
        else { v->join = false; v->last = v->offset = {}; }
        v->active = v->held = true; v->root = root; v->interval = interval; v->target = root + interval; v->vel = velocity; v->age = ++clock;
        v->rng.reseed (clock * 31 + (uint64_t) root * 7 + (uint64_t) interval); v->rnd = (float) v->rng.bi(); v->drift = v->driftTarget = v->rng.bi(); v->driftCount = 0;
        v->glide = real[(size_t) sy::glob (sy::gGlide)] > 0.5f && real[(size_t) sy::glob (sy::gVoices)] < 1.5f && from >= 0 ? from + interval : root + interval;
        for (auto& e : v->env) { e = {}; e.start (false); }
        for (auto& l : v->lfo) { l = {}; l.held = v->rng.bi(); l.next = v->rng.bi(); }
        for (auto& o : v->osc) { o.fresh = true; o.gl = o.gr = 0; }
        for (auto& f : v->flt) f.reset();
        v->amp = 0; newest = v;
    }

    //---- Matrix ----
    void rebuildMatrix()
    {
        matrixDirty = false; dstIndex.fill (-1); routes.clear(); int16_t unique = 0;
        for (int i = 0; i < sy::numSlots; ++i)
        {
            const int s = (int) real[(size_t) sy::slot (i, sy::mSrc)], d = (int) real[(size_t) sy::slot (i, sy::mDst)];
            if (s <= 0 || s >= sy::numSources || d < 0 || d >= sy::total || ! sy::defs()[(size_t) d].modulatable()) continue;
            if (dstIndex[(size_t) d] < 0) dstIndex[(size_t) d] = unique++;
            routes.push_back ({ s, dstIndex[(size_t) d], sy::slot (i, sy::mAmt) });
        }
    }

    float valueFor (const std::array<float, sy::numSlots>& acc, int index) const
    {
        const int d = dstIndex[(size_t) index];
        return d < 0 ? real[(size_t) index] : sy::defs()[(size_t) index].toReal (norm[(size_t) index] + acc[(size_t) d]);
    }

    //---- Quellenwechsel ohne Warten ----
    void publish (int i, Source n)
    {
        for (;;) { if (! srcFlag.test_and_set (std::memory_order_acquire)) break; }
        incoming[(size_t) i] = std::move (n); hasIncoming[(size_t) i] = true;
        srcFlag.clear (std::memory_order_release);
        std::array<Source, sy::numOsc> trash;
        for (;;) { if (! srcFlag.test_and_set (std::memory_order_acquire)) break; }
        for (size_t k = 0; k < trash.size(); ++k) if (! hasIncoming[k]) std::swap (trash[k], incoming[k]);        // vom Audio-Thread abgelegte Reste hier freigeben
        srcFlag.clear (std::memory_order_release);
    }
    void takeSources()
    {
        if (srcFlag.test_and_set (std::memory_order_acquire)) return;
        for (size_t i = 0; i < incoming.size(); ++i)
            if (hasIncoming[i]) { std::swap (sources[i], incoming[i]); hasIncoming[i] = false; for (auto& v : voices) { v->osc[i].fresh = true; v->join = true; } }
        srcFlag.clear (std::memory_order_release);
        if (drawnDirty) if (std::unique_lock<std::mutex> g (lfoLock, std::try_to_lock); g.owns_lock()) { drawnActive = drawn; drawnDirty = false; }
    }

    //---- LFO ----
    double lfoShape (int i, int shape, double p, LfoState& s, Rng& r, bool wrapped)
    {
        if (wrapped) { s.held = s.next; s.next = r.bi(); }
        switch (shape)
        {
            case 0: return std::sin (kTwoPi * p);
            case 1: return p < 0.25 ? p * 4 : p < 0.75 ? 2 - p * 4 : p * 4 - 4;
            case 2: return 1 - 2 * p;
            case 3: return 2 * p - 1;
            case 4: return p < 0.5 ? 1 : -1;
            case 5: return s.held;
            case 6: { const double t = p * p * (3 - 2 * p); return s.held + (s.next - s.held) * t; }
            default: return drawnActive[(size_t) i].at (p) * 2 - 1;
        }
    }

    template <class Get> float runLfo (int i, LfoState& s, Rng& r, int n, const Transport& t, Get&& get)
    {
        const int shape = (int) real[(size_t) sy::lfo (i, sy::lShape)], mode = (int) real[(size_t) sy::lfo (i, sy::lMode)]; const bool sync = real[(size_t) sy::lfo (i, sy::lSync)] > 0.5f;
        const double beats = sy::divisionBeats ((int) real[(size_t) sy::lfo (i, sy::lDiv)]), hz = sync ? t.bpm / 60.0 / beats : (double) get (sy::lfo (i, sy::lHz)), off = real[(size_t) sy::lfo (i, sy::lPhase)];
        double p;
        if (mode == 0 && sync && t.playing) p = t.ppq / beats;
        else if (mode == 0) p = freePhase[(size_t) i];
        else { p = s.phase; s.phase += hz * n / fs; if (mode == 2 && s.phase >= 1.0) { s.phase = 1.0; s.done = true; } }
        if (mode == 2 && s.done) return (float) lfoShape (i, shape, 0.999999, s, r, false);
        p += off; const double cyc = std::floor (p); const bool wrapped = cyc != s.last; s.last = cyc;
        return (float) lfoShape (i, shape, p - cyc, s, r, wrapped);
    }

    //---- ein Block ----
    void renderBlock (float* outL, float* outR, int n, const Transport& t)
    {
        std::array<D2, (size_t) blockSize> mixBuf {};
        const double ms = 1000.0 * n / fs;
        for (int i = 0; i < sy::numLfo; ++i)
        {
            const bool sync = real[(size_t) sy::lfo (i, sy::lSync)] > 0.5f;
            const double hz = sync ? t.bpm / 60.0 / sy::divisionBeats ((int) real[(size_t) sy::lfo (i, sy::lDiv)]) : (double) real[(size_t) sy::lfo (i, sy::lHz)];
            freePhase[(size_t) i] += hz * n / fs;
        }
        for (auto& vp : voices) if (vp->active) renderVoice (*vp, mixBuf, n, ms, t);

        // Effekte hören auf Makros, LFOs und die jüngste Stimme
        std::array<float, sy::numSources> src {};
        if (newest != nullptr) src = newest->src;
        for (int i = 0; i < sy::numLfo; ++i) if (newest == nullptr || ! newest->active) src[(size_t) (sy::sLfo1 + i)] = runLfo (i, fxLfo[(size_t) i], fxRng, n, t, [&] (int k) { return real[(size_t) k]; });
        for (int i = 0; i < sy::numMacro; ++i) src[(size_t) (sy::sMacro1 + i)] = real[(size_t) sy::macro (i)];
        src[sy::sWheel] = wheel; src[sy::sPressure] = press01;
        if (newest != nullptr && ! newest->active) for (int i = 0; i < sy::numEnv; ++i) src[(size_t) (sy::sEnv1 + i)] = 0;
        std::array<float, sy::numSlots> acc {};
        for (auto& r : routes) acc[(size_t) r.dst] += src[(size_t) r.src] * real[(size_t) r.amt];
        for (int i = 0; i < sy::numSources; ++i) shown[(size_t) i].store (src[(size_t) i], std::memory_order_relaxed);
        auto P = [&] (int p) { return (double) valueFor (acc, sy::fx (p)); };
        auto on = [&] (int p) { return real[(size_t) sy::fx (p)] > 0.5f; };

        const double vol = dbToGain (valueFor (acc, sy::glob (sy::gVolume)));
        for (int i = 0; i < n; ++i) mixBuf[(size_t) i] *= D2 (vol);

        for (int f : fxOrder)
        {
            if (f == 9) continue;                               // der Begrenzer sitzt immer ganz am Ende
            if (! on (sy::fxOnParam[f])) { if (fxWasOn[(size_t) f]) { fxWasOn[(size_t) f] = false; resetFx (f); } continue; }
            fxWasOn[(size_t) f] = true;
            auto run = [&] (auto& fx) { for (int i = 0; i < n; ++i) mixBuf[(size_t) i] = fx.tick (mixBuf[(size_t) i]); };
            switch (f)
            {
                case 0: drive.set ((int) P (sy::xDriveType), P (sy::xDriveAmt), P (sy::xDriveTone), P (sy::xDriveMix)); run (drive); break;
                case 1: grit.set (P (sy::xGritRate), P (sy::xGritBits), P (sy::xGritMix)); run (grit); break;
                case 2: tone.set (P (sy::xToneLow), P (sy::xToneFreq), P (sy::xToneMid), P (sy::xToneHigh)); run (tone); break;
                case 3: chorus.set (P (sy::xChoRate), P (sy::xChoDepth), P (sy::xChoMix)); run (chorus); break;
                case 4: phaser.set (P (sy::xPhaRate), P (sy::xPhaDepth), P (sy::xPhaFb), P (sy::xPhaMix)); run (phaser); break;
                case 5: echo.set (sy::divisionBeats ((int) P (sy::xEchoDiv)) * 60.0 / t.bpm, P (sy::xEchoFb), P (sy::xEchoTone), P (sy::xEchoCross), P (sy::xEchoMix)); run (echo); break;
                case 6: hall.set (P (sy::xHallDecay), P (sy::xHallSize), P (sy::xHallPre), P (sy::xHallDamp), P (sy::xHallLow), P (sy::xHallMix)); run (hall); break;
                case 7: press.set (P (sy::xPressAmt), P (sy::xPressSpeed), P (sy::xPressMix)); run (press); break;
                case 8: width.set (P (sy::xWidthAmt), P (sy::xWidthMono)); run (width); break;
                default: break;
            }
        }
        const double out = dbToGain (valueFor (acc, sy::glob (sy::gOutput))), step = (out - outGain) / n;
        for (int i = 0; i < n; ++i) { outGain += step; mixBuf[(size_t) i] *= D2 (outGain); }
        if (on (sy::xLimOn))
        {
            const double g = dbToGain (P (sy::xLimGain)), c = dbToGain (P (sy::xLimCeil)), rel = 1.0 - std::exp (-1.0 / (0.09 * fs));
            for (int i = 0; i < n; ++i)
            {
                const D2 x = mixBuf[(size_t) i] * D2 (g); const double pk = maxAbs (x), want = pk > c * 1.4 ? c * 1.4 / pk : 1.0;
                limGain = want < limGain ? want : limGain + (want - limGain) * rel;
                mixBuf[(size_t) i] = clipStereo (ClipShape::knie, x * D2 (limGain), 0.45, c);
            }
        }
        for (int i = 0; i < n; ++i) { outL[i] += (float) mixBuf[(size_t) i].l; outR[i] += (float) mixBuf[(size_t) i].r; }
    }

    void resetFx (int f)
    {
        switch (f) { case 0: drive.reset(); break; case 1: grit.reset(); break; case 2: tone.reset(); break; case 3: chorus.reset(); break; case 4: phaser.reset(); break; case 5: echo.reset(); break; case 6: hall.reset(); break; case 7: press.reset(); break; case 8: width.reset(); break; default: break; }
    }

    void renderVoice (Voice& v, std::array<D2, (size_t) blockSize>& out, int n, double ms, const Transport& t)
    {
        auto V = [&] (int i) { return valueFor (v.acc, i); };            // Werte mit Modulation aus dem letzten Block (0.3 ms)

        for (int i = 0; i < sy::numEnv; ++i)
            v.env[(size_t) i].tick (ms, V (sy::env (i, sy::eAtt)), V (sy::env (i, sy::eHold)), V (sy::env (i, sy::eDec)), V (sy::env (i, sy::eSus)), V (sy::env (i, sy::eRel)), V (sy::env (i, sy::eCurve)));

        auto& s = v.src;
        for (int i = 0; i < sy::numEnv; ++i) s[(size_t) (sy::sEnv1 + i)] = (float) v.env[(size_t) i].value;
        for (int i = 0; i < sy::numLfo; ++i) s[(size_t) (sy::sLfo1 + i)] = runLfo (i, v.lfo[(size_t) i], v.rng, n, t, V);
        for (int i = 0; i < sy::numMacro; ++i) s[(size_t) (sy::sMacro1 + i)] = real[(size_t) sy::macro (i)];
        s[sy::sVel] = v.vel; s[sy::sKey] = (float) ((v.target - 60) / 60.0); s[sy::sRandom] = v.rnd; s[sy::sWheel] = wheel; s[sy::sPressure] = press01;
        v.acc.fill (0.0f);
        for (auto& r : routes) v.acc[(size_t) r.dst] += s[(size_t) r.src] * real[(size_t) r.amt];

        // Tonhöhe: Glide linear in Halbtönen, langsame Bauteildrift
        const double gl = V (sy::glob (sy::gGlide));
        if (gl > 0.5 && v.glide != v.target)
        {
            const double k = 1.0 - std::exp (-ms * 4.0 / gl); v.glide += (v.target - v.glide) * k;
            if (std::abs (v.target - v.glide) < 0.002) v.glide = v.target;
        }
        else v.glide = v.target;
        if (--v.driftCount <= 0) { v.driftTarget = v.rng.bi(); v.driftCount = 200 + v.rng.below (400); }
        v.drift += (v.driftTarget - v.drift) * 0.004;
        const double tol = V (sy::glob (sy::gDrift));
        const double note = v.glide + V (sy::glob (sy::gTranspose)) + V (sy::glob (sy::gTune)) * 0.01 + bend * real[(size_t) sy::glob (sy::gBend)] + v.drift * tol * 0.12 + V (sy::glob (sy::gSweep)) * v.env[2].value;

        std::array<D2, (size_t) blockSize> in1 {}, in2 {}, direct {}; std::array<float, (size_t) blockSize> fm {};
        for (int i = 0; i < sy::numOsc; ++i)
        {
            const int e = (int) real[(size_t) sy::osc (i, sy::oEngine)];
            std::array<float, (size_t) blockSize> l {}, r {};
            if (e != sy::eOff) renderOsc (v, i, e, note, l.data(), r.data(), n, fm.data(), V);
            auto& o = v.osc[(size_t) i];
            const double lev = e == sy::eOff ? 0.0 : V (sy::osc (i, sy::oLevel)), pan = V (sy::osc (i, sy::oPan)), g = lev * lev * 0.62;
            const float tl = (float) (g * std::sqrt (1.0 - std::max (0.0, pan))), tr = (float) (g * std::sqrt (1.0 + std::min (0.0, pan)));
            const float dl = (tl - o.gl) / (float) n, dr = (tr - o.gr) / (float) n;
            const int way = (int) real[(size_t) sy::osc (i, sy::oRoute)];
            for (int k = 0; k < n; ++k)
            {
                fm[(size_t) k] = 0.5f * (l[(size_t) k] + r[(size_t) k]);
                o.gl += dl; o.gr += dr;
                const D2 x (l[(size_t) k] * o.gl, r[(size_t) k] * o.gr);
                if (way == 0 || way == 2) in1[(size_t) k] += x;
                if (way == 1 || way == 2) in2[(size_t) k] += x;
                if (way == 3) direct[(size_t) k] += x;
            }
        }

        const bool serial = real[(size_t) sy::glob (sy::gRouting)] < 0.5f;
        for (int f = 0; f < sy::numFlt; ++f)
        {
            auto& buf = f == 0 ? in1 : in2;
            if (f == 1 && serial) for (int k = 0; k < n; ++k) in2[(size_t) k] += in1[(size_t) k];
            const double m = V (sy::flt (f, sy::fMix));
            if (m > 0.001)
            {
                const double oct = 8.0 * V (sy::flt (f, sy::fEnv)) * v.env[1].value + V (sy::flt (f, sy::fKey)) * (v.glide - 60) / 12.0 + v.rnd * tol * 0.12;
                auto& flt = v.flt[(size_t) f];
                flt.set ((int) real[(size_t) sy::flt (f, sy::fType)], V (sy::flt (f, sy::fCut)) * std::exp2 (oct), V (sy::flt (f, sy::fRes)), V (sy::flt (f, sy::fDrive)));
                for (int k = 0; k < n; ++k) buf[(size_t) k] = buf[(size_t) k] * D2 (1.0 - m) + flt.tick (buf[(size_t) k]) * D2 (m);
            }
        }

        const double sens = real[(size_t) sy::glob (sy::gVel)], want = v.env[0].value * (1.0 - sens + sens * v.vel * v.vel), da = (want - v.amp) / n;
        const double fade = std::exp (-1.0 / (0.0016 * fs));
        for (int k = 0; k < n; ++k)
        {
            v.amp += da;
            D2 y = (in2[(size_t) k] + (serial ? D2() : in1[(size_t) k]) + direct[(size_t) k]) * D2 (v.amp);
            if (v.join) { v.offset = v.last - y; v.join = false; }          // Anschluss ohne Knackser
            v.offset *= D2 (fade); y += v.offset; v.last = y;
            out[(size_t) k] += y;
        }
        if (v.env[0].stage == Envelope::idle && v.amp < 1.0e-5 && maxAbs (v.offset) < 1.0e-5) v.active = false;
    }

    template <class Get>
    void renderOsc (Voice& v, int index, int engine, double note, float* L, float* R, int n, const float* fm, Get&& V)
    {
        auto& o = v.osc[(size_t) index]; auto& src = sources[(size_t) index];
        const double hz = 440.0 * std::exp2 ((note + 12.0 * V (sy::osc (index, sy::oOct)) + V (sy::osc (index, sy::oSemi)) + 0.01 * V (sy::osc (index, sy::oFine)) - 69.0) / 12.0);
        const double pos = V (sy::osc (index, sy::oPos)), form = V (sy::osc (index, sy::oForm)), extra = V (sy::osc (index, sy::oExtra)), spread = V (sy::osc (index, sy::oSpread));
        const double detune = V (sy::osc (index, sy::oDetune)); const int uni = (int) V (sy::osc (index, sy::oUnison));
        auto detuneOf = [&] (int u) { return uni < 2 ? 0.0 : (2.0 * u / (uni - 1) - 1.0) * detune * detune * 0.7; };      // Halbtöne, +-70 ct am Anschlag

        switch (engine)
        {
            case sy::eTable:
            {
                if (src.table == nullptr) return;
                if (o.fresh) { for (auto& p : o.phase) p = uni > 1 ? v.rng.uni() : 0.0; o.fresh = false; }
                const auto view = src.table->view ((float) pos, WaveTable::levelFor (hz * std::exp2 (detune * detune * 0.7 / 12.0) * (1.0 + form), fs));
                const double w = 0.5 + 0.46 * form, a = 0.5 / w, b = 0.5 / (1.0 - w), depth = index > 0 ? extra * extra * 3.0 : 0.0; const float g = (float) (1.0 / std::sqrt ((double) uni));
                for (int u = 0; u < uni; ++u)
                {
                    const double inc = std::min (0.49, hz * std::exp2 (detuneOf (u) / 12.0) / fs); double p = o.phase[(size_t) u];
                    const double pn = uni > 1 ? spread * (2.0 * u / (uni - 1) - 1.0) * ((u & 1) ? 1 : -1) : 0.0;
                    const float gl = g * (float) std::sqrt (1.0 - pn), gr = g * (float) std::sqrt (1.0 + pn);
                    for (int k = 0; k < n; ++k)
                    {
                        double q = p; if (depth > 0) { q += fm[k] * depth; q -= std::floor (q); }
                        if (form > 0.001) q = q < w ? q * a : 0.5 + (q - w) * b;
                        const float x = WaveTable::read (view, q >= 1.0 ? 0.0 : q);
                        L[k] += x * gl; R[k] += x * gr;
                        p += inc; if (p >= 1.0) p -= 1.0;
                    }
                    o.phase[(size_t) u] = p;
                }
                return;
            }
            case sy::ePartials: renderPartials (v, o, src, hz, pos, form, extra, spread, V (sy::osc (index, sy::oMove)), std::min (uni, 4), detune, L, R, n); return;
            case sy::eString:   renderString (v, o, (int) V (sy::osc (index, sy::oSource)), hz, pos, form, extra, spread, detune, L, R, n); return;
            case sy::eGrains:
            {
                if (src.audio == nullptr || src.audio->l.size() < 64) return;
                const auto& a = *src.audio; const double len = (double) a.l.size();
                if (o.fresh) { for (auto& g : o.grains) g.on = false; o.scan = 0; o.nextGrain = 0; o.samplePos = 0; o.fresh = false; }
                const double size = 0.012 * std::pow (35.0, form), overlap = 1.5 + 8.0 * extra, speed = hz / (a.baseHz > 0 ? a.baseHz : 110.0) * a.rate / fs;
                const double base = a.baseHz > 0 ? a.baseHz : 110.0, period = a.rate / base;
                o.scan += V (sy::osc (index, sy::oMove)) * n / fs * a.rate / len;
                o.samplePos += hz * n / fs; o.samplePos -= std::floor (o.samplePos);
                o.nextGrain -= n;
                while (o.nextGrain <= 0)
                {
                    o.nextGrain += std::max (24.0, size * fs / overlap * (0.8 + 0.4 * v.rng.uni()));
                    for (auto& g : o.grains) if (! g.on)
                    {
                        double st = pos + o.scan + v.rng.bi() * spread * 0.06; st -= std::floor (st);
                        // Startpunkt auf die laufende Phase legen: Körner überlagern sich dann, statt sich auszulöschen
                        st = st * (len - 4 - period) + 1; const double have = st / period; st += (o.samplePos - (have - std::floor (have))) * period; if (st < 1) st += period;
                        const double pn = v.rng.bi() * spread;
                        g = { true, st, speed * std::exp2 (v.rng.bi() * detune * detune * 0.7 / 12.0), 0, 1.0 / (size * fs), (float) std::sqrt (1 - pn), (float) std::sqrt (1 + pn) }; break;
                    }
                }
                const float norm = (float) (1.5 / std::sqrt (overlap));
                for (auto& g : o.grains) if (g.on)
                    for (int k = 0; k < n; ++k)
                    {
                        const float w = (float) (0.5 - 0.5 * std::cos (kTwoPi * g.ph)) * norm;
                        L[k] += a.at (a.l, g.pos) * w * g.gl; R[k] += a.at (a.r.empty() ? a.l : a.r, g.pos) * w * g.gr;
                        g.pos += g.inc; if (g.pos >= len - 3) g.pos -= len - 4; g.ph += g.phInc; if (g.ph >= 1.0) { g.on = false; break; }
                    }
                return;
            }
            case sy::eSample:
            {
                if (src.audio == nullptr || src.audio->l.size() < 64) return;
                const auto& a = *src.audio; const double len = (double) a.l.size(), inc = hz / (a.baseHz > 0 ? a.baseHz : 261.6256) * a.rate / fs, start = pos * (len - 8);
                if (o.fresh) { o.samplePos = start; o.fresh = false; }
                const double end = start + (len - 4 - start) * (1.0 - 0.98 * form), fadeLen = 0.004 * a.rate;
                for (int k = 0; k < n; ++k)
                {
                    if (o.samplePos >= end) { if (extra > 0.5) o.samplePos = start; else return; }
                    const float w = (float) std::min (1.0, (end - o.samplePos) / fadeLen);
                    L[k] += a.at (a.l, o.samplePos) * w; R[k] += a.at (a.r.empty() ? a.l : a.r, o.samplePos) * w; o.samplePos += inc;
                }
                return;
            }
            case sy::eNoise:
            {
                // Stellung: dunkel - weiß - dünn; Form: Haltefrequenz; Zusatz: Mono -> Stereo
                const double step = std::pow (0.004, form), c = pos < 0.5 ? std::pow (0.01, 1.0 - 2 * pos) : 1.0, h = pos > 0.5 ? 0.02 * std::pow (45.0, 2 * pos - 1) : 0.0;
                for (int k = 0; k < n; ++k)
                {
                    o.noisePh += step;
                    if (o.noisePh >= 1.0) { o.noisePh -= 1.0; const float m = (float) v.rng.bi(), d = (float) v.rng.bi(); o.nl = m; o.nr = mix (m, d, (float) extra); }
                    o.lpL += (o.nl - o.lpL) * (float) c; o.lpR += (o.nr - o.lpR) * (float) c;
                    float l = o.lpL, r = o.lpR;
                    if (h > 0) { o.gLow += (l - o.gLow) * (float) h; o.gLowR += (r - o.gLowR) * (float) h; l -= o.gLow; r -= o.gLowR; }
                    const float g = 0.55f * (pos < 0.5 ? (float) std::pow (6.0, 1.0 - 2 * pos) : 1.0f);
                    L[k] += l * g; R[k] += r * g;
                }
                return;
            }
            default: return;
        }
    }

#include "synth_partials.inl"

    //==========================================================================
    struct Route { int src, dst, amt; };
    double fs = 48000.0, limGain = 1.0, outGain = 1.0; uint64_t clock = 0; int lastNote = -1; float bend = 0, wheel = 0, press01 = 0; bool sustain = false; std::array<double, sy::numLfo> freePhase {};
    std::array<float, sy::total> real {}, norm {}; std::array<int16_t, sy::total> dstIndex {}; std::vector<Route> routes; bool matrixDirty = true;
    std::array<std::unique_ptr<Voice>, maxVoices> voices; Voice* newest = nullptr; std::vector<int> held, sustained;
    std::array<Source, sy::numOsc> sources, incoming; std::array<bool, sy::numOsc> hasIncoming {}; std::array<Loaded, sy::numOsc> loaded; std::array<User, sy::numOsc> user; std::atomic_flag srcFlag = ATOMIC_FLAG_INIT;
    std::array<DuckTable, sy::numLfo> drawn {}, drawnActive {}; std::mutex lfoLock; std::atomic<bool> drawnDirty { false };
    std::array<LfoState, sy::numLfo> fxLfo {}; Rng fxRng { 77 }; std::array<int, sy::numFx> fxOrder {}; std::array<bool, sy::numFx> fxWasOn {};
    std::array<std::atomic<float>, sy::numSources> shown {};
    Distortion drive; Grit grit; ToneStage tone; Chorus chorus; Phaser phaser; Echo echo; Reverb hall; Press press; Width width;
};
} // namespace mr
