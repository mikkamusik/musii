// WALZE: Bassline-Generator. Sechs Vorschläge auf einmal, im Notenfeld nacharbeiten, als MIDI in Live ziehen.
#pragma once
#include "../ui/Geraet.h"
#include "../core/mr/pattern.h"
#include "../core/mr/pitch.h"
#include "../core/mr/presets.h"
#include "../core/mr/synth.h"

namespace walze
{
using namespace ui;
constexpr int kandidaten = 6;
inline const int taktZahlen[] = { 1, 2, 4, 8 };

inline bool gleich (const mr::PatternSettings& a, const mr::PatternSettings& b)
{
    return a.root == b.root && a.octave == b.octave && a.scale == b.scale && a.groove == b.groove && a.bars == b.bars && a.density == b.density && a.movement == b.movement && a.octaveJump == b.octaveJump && a.glide == b.glide && a.accent == b.accent && a.gate == b.gate && a.humanize == b.humanize && a.kickGap == b.kickGap;
}

/** Alles, was ein Muster ausmacht: Zufallskeim, gewählter Vorschlag und die Noten selbst. */
struct Stand { juce::int64 keim = 1; int wahl = 0; bool eigen = false; mr::PatternSettings fuer; std::vector<mr::Note> noten; };

/** Kick zum Mithören: Sinus auf dem Grundton, +27 Halbtöne in 70 ms, Ausklang genau eine Achtel. */
struct Kick
{
    double t = 1e9, ph = 0, f = 50, laenge = 0.23; mr::Rng z { 3 };
    void los (double hz, double achtel) { t = 0; ph = 0; f = hz; laenge = achtel; }
    float tick (double fs)
    {
        if (t >= laenge) return 0; const double hz = f * std::exp2 (27.0 / 12.0 * std::exp (-t / 0.0152)), x = t / laenge; ph += hz / fs; const double klick = t < 0.015 ? z.bi() * 0.16 * std::exp (-t / 0.0035) : 0;
        const double v = std::sin (mr::kTwoPi * ph) * std::exp (-2.2 * x) * (1 - x * x * x) + klick; t += 1.0 / fs; return (float) (v * 0.8);
    }
};

class Prozessor : public Maschine, private juce::Timer
{
public:
    static juce::StringArray tonNamen() { juce::StringArray a; for (int i = 0; i < 12; ++i) a.add (T (mr::noteName (i))); return a; }
    static Bauplan plan()
    {
        Bauplan b; juce::StringArray sk, gr, kl; for (auto& s : mr::scales()) sk.add (T (s.name)); for (auto& g : mr::grooves()) gr.add (T (g.name)); for (auto& k : mr::bank::walze()) kl.add (T (k.name));
        b.wahl ("grund", "Grundton", tonNamen(), 5); b.ganz ("oktave", "Oktave", 0, 3, 1); b.wahl ("skala", "Tonleiter", sk, 1); b.wahl ("rhythmus", "Rhythmus", gr, 0); b.wahl ("takte", "Länge", texte ({ "1 Takt", "2 Takte", "4 Takte", "8 Takte" }), 1);
        b.zahl ("dichte", "Dichte", 0, 1, 0.5f, "%"); b.zahl ("bewegung", "Bewegung", 0, 1, 0.35f, "%"); b.zahl ("sprung", "Oktavsprung", 0, 1, 0.15f, "%"); b.zahl ("luecke", "Kick-Lücke", 0, 1, 0.7f, "%"); b.zahl ("laenge", "Notenlänge", 0, 1, 0.5f, "%"); b.zahl ("akzent", "Akzent", 0, 1, 0.5f, "%"); b.zahl ("glide", "Glide", 0, 1, 0.1f, "%"); b.zahl ("mensch", "Mensch", 0, 1, 0.2f, "%"); b.zahl ("swing", "Swing", 0.5f, 0.75f, 0.5f, "%");
        b.wahl ("klang", "Klang", kl, 0); b.zahl ("filter", "Filter", -1, 1, 0, ""); b.zahl ("ausklang", "Ausklang", 0, 1, 0, "%"); b.zahl ("schmutz", "Schmutz", 0, 1, 0, "%"); b.zahl ("pegel", "Pegel", -36, 6, 0, "dB");
        b.wahl ("ausgabe", "Ausgabe", texte ({ "Klang", "MIDI", "Beides" }), 2); b.an ("mitlaufen", "Mit Live laufen", true); b.an ("kick", "Kick dazu", false);
        return b;
    }
    Prozessor() : Maschine (BusesProperties().withOutput ("Ausgang", juce::AudioChannelSet::stereo(), true), "WALZE", plan())
    {
        for (auto* id : ids) p.push_back (zeiger (id)); klingend.reserve (64); stand.fuer = einstellung(); erzeuge (stand); setze (stand); ladeKlang(); startTimerHz (25);
    }
    ~Prozessor() override { stopTimer(); }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 1.0; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void prepareToPlay (double sr, int) override { fs = sr; { const juce::SpinLock::ScopedLockType l (schloss); if (klangNeu) { werte = neueWerte; klangNeu = false; } } for (int i = 0; i < mr::sy::total; ++i) engine.setParam (i, werte[(size_t) i]); engine.prepare (sr); engine.reset(); pegel.prepare (sr, 15); pegel.snap (mr::dbToGain (W (kPegel))); lief = false; klingend.clear(); kick = {}; }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals nd; const int n = b.getNumSamples(); b.clear(); if (n == 0 || b.getNumChannels() < 2) return; takt.lies (getPlayHead()); bpm.store (takt.bpm); uebernimm();
        const int ausgabe = (int) W (kAusgabe); const double bps = takt.bpm / (60.0 * fs), swing = W (kSwing) * 100.0; const bool host = takt.laeuft && W (kMit) > 0.5f, frei = hoeren.load() && ! host, spielt = host || frei; zahl = 0;
        for (const auto m : midi) { const auto x = m.getMessage(); if (x.isNoteOnOrOff()) ereignis (m.samplePosition, x.isNoteOn(), x.getNoteNumber(), x.getFloatVelocity()); else if (x.isPitchWheel()) engine.pitchBend ((float) (x.getPitchWheelValue() - 8192) / 8192.0f); else if (x.isAllNotesOff() || x.isAllSoundOff()) engine.allNotesOff(); }

        double a = host ? takt.ppq : freiPos; const double ende = a + n * bps; kickBei = -1;
        if (spielt)
        {
            if (lief && std::abs (a - naechste) < 0.02) a = naechste; else allesAus();
            for (size_t i = klingend.size(); i-- > 0;) if (klingend[i].ende < ende) { ereignis (stelle (klingend[i].ende - a, bps, n), false, klingend[i].ton, 0); klingend.erase (klingend.begin() + (long) i); }
            const double L = folge.laenge;
            for (int i = 0; i < folge.n; ++i)
            {
                const auto& q = folge.note[(size_t) i]; const double s = mr::swungPosition (q.start, swing), len = juce::jmax (0.02, mr::swungPosition (q.start + q.length, swing) - s); double t = s + std::floor ((a - s) / L) * L; while (t < a - 1e-9) t += L;
                for (; t < ende - 1e-9; t += L)
                {
                    const int wo = stelle (t - a, bps, n); for (size_t k = klingend.size(); k-- > 0;) if (klingend[k].ton == q.pitch) { ereignis (wo, false, q.pitch, 0); klingend.erase (klingend.begin() + (long) k); }
                    ereignis (wo, true, q.pitch, (float) q.velocity / 127.0f); if (t + len < ende) ereignis (juce::jmax (wo + 1, stelle (t + len - a, bps, n)), false, q.pitch, 0); else if (klingend.size() < klingend.capacity()) klingend.push_back ({ q.pitch, t + len });
                }
            }
            if (const double schlag = std::ceil (a - 1e-9); schlag < ende - 1e-9) kickBei = stelle (schlag - a, bps, n);
            naechste = ende; if (frei) freiPos = ende; double w = std::fmod (a, L); if (w < 0) w += L; zeigerPos.store (w);
        }
        else if (lief) { allesAus(); freiPos = 0; zeigerPos.store (-1); }
        if (! frei) freiPos = 0; lief = spielt;

        std::stable_sort (liste.begin(), liste.begin() + zahl, [] (const Ereignis& x, const Ereignis& y) { return x.wo != y.wo ? x.wo < y.wo : (! x.an && y.an); }); midi.clear();
        float *l = b.getWritePointer (0), *r = b.getWritePointer (1); int pos = 0; mr::Transport tr { takt.bpm, a, spielt };
        for (int i = 0; i < zahl; ++i)
        {
            const auto& e = liste[(size_t) i]; if (e.wo > pos) { engine.render (l + pos, r + pos, e.wo - pos, tr); tr.ppq += (e.wo - pos) * bps; pos = e.wo; }
            if (ausgabe != 1) { if (e.an) engine.noteOn (e.ton, e.v); else engine.noteOff (e.ton); } if (ausgabe != 0) midi.addEvent (e.an ? juce::MidiMessage::noteOn (1, e.ton, e.v) : juce::MidiMessage::noteOff (1, e.ton), e.wo); if (e.an) ++gespielt;
        }
        if (pos < n) engine.render (l + pos, r + pos, n - pos, tr);
        pegel.set (mr::dbToGain (W (kPegel))); const bool mitKick = W (kKick) > 0.5f; double hz = mr::noteToHz (36 + (int) W (kGrund)); if (hz < 41) hz *= 2;
        for (int i = 0; i < n; ++i) { const float g = (float) pegel.tick(); if (i == kickBei && mitKick) kick.los (hz, 30.0 / takt.bpm); const float k = kick.tick (fs); l[i] = l[i] * g + k; r[i] = r[i] * g + k; }
    }

    //---- Muster (Nachrichten-Thread) ----
    mr::PatternSettings einstellung() const { mr::PatternSettings s; s.root = (int) W (kGrund); s.octave = (int) W (kOktave); s.scale = (int) W (kSkala); s.groove = (int) W (kRhythmus); s.bars = taktZahlen[juce::jlimit (0, 3, (int) W (kTakte))]; s.density = W (kDichte); s.movement = W (kBewegung); s.octaveJump = W (kSprung); s.glide = W (kGlide); s.accent = W (kAkzent); s.gate = W (kLaenge); s.humanize = W (kMensch); s.kickGap = W (kLuecke); s.seed = 0; return s; }
    static std::vector<mr::Note> vorschlag (const Stand& s, int i) { auto e = s.fuer; e.seed = (uint64_t) (s.keim * kandidaten + i); return mr::generatePattern (e); }
    static void erzeuge (Stand& s) { s.noten = vorschlag (s, s.wahl); s.eigen = false; }
    Stand holeStand() const { const juce::ScopedLock l (standSchloss); return stand; }
    void setze (const Stand& s)
    {
        { const juce::ScopedLock l (standSchloss); stand = s; }
        { const juce::SpinLock::ScopedLockType l (schloss); neueFolge.n = juce::jmin ((int) neueFolge.note.size(), (int) s.noten.size()); for (int i = 0; i < neueFolge.n; ++i) neueFolge.note[(size_t) i] = s.noten[(size_t) i]; neueFolge.laenge = s.fuer.bars * 4.0; folgeNeu = true; } ++version;
    }
    struct Wechsel : juce::UndoableAction { Wechsel (Prozessor& q, Stand a, Stand b) : pr (q), alt (std::move (a)), neu (std::move (b)) {} bool perform() override { pr.setze (neu); return true; } bool undo() override { pr.setze (alt); return true; } int getSizeInUnits() override { return 8; } Prozessor& pr; Stand alt, neu; };
    /** Änderung mit Rückgängig. */
    void aendere (const Stand& neu, bool eigenerSchritt = true) { if (eigenerSchritt) undo.beginNewTransaction(); undo.perform (new Wechsel (*this, holeStand(), neu)); }
    void wuerfle() { auto s = holeStand(); s.keim = 1 + juce::Random::getSystemRandom().nextInt (1000000); s.wahl = 0; erzeuge (s); aendere (s); }
    void waehle (int i) { auto s = holeStand(); s.wahl = i; erzeuge (s); aendere (s); }
    void pruefeEinstellung()
    {
        const auto e = einstellung(); auto s = holeStand(); if (! gleich (e, s.fuer)) { const auto alt = s; s.fuer = e; erzeuge (s); if (alt.eigen) undo.perform (new Wechsel (*this, alt, s)); else setze (s); }
        if ((int) W (kKlang) != klangGeladen) ladeKlang();
    }

    void zusatzSchreiben (juce::ValueTree& t) override
    {
        const auto s = holeStand(); t.setProperty ("keim", String (s.keim), nullptr); t.setProperty ("wahl", s.wahl, nullptr); if (! s.eigen) return; String n; for (auto& q : s.noten) n << String (q.start, 4) << "," << String (q.length, 4) << "," << q.pitch << "," << q.velocity << "," << (q.glide ? 1 : 0) << ";"; t.setProperty ("noten", n, nullptr);
    }
    void zusatzLesen (const juce::ValueTree& t) override
    {
        Stand s; s.fuer = einstellung(); s.keim = juce::jmax<juce::int64> (1, t.getProperty ("keim", "1").toString().getLargeIntValue()); s.wahl = juce::jlimit (0, kandidaten - 1, (int) t.getProperty ("wahl", 0)); erzeuge (s);
        if (t.hasProperty ("noten")) { s.noten.clear(); s.eigen = true; for (auto& z : juce::StringArray::fromTokens (t.getProperty ("noten").toString(), ";", "")) { const auto v = juce::StringArray::fromTokens (z, ",", ""); if (v.size() == 5 && s.noten.size() < 256) { mr::Note q; q.start = juce::jlimit (0.0, 31.99, v[0].getDoubleValue()); q.length = juce::jlimit (0.02, 32.0, v[1].getDoubleValue()); q.pitch = juce::jlimit (0, 127, v[2].getIntValue()); q.velocity = juce::jlimit (1, 127, v[3].getIntValue()); q.glide = v[4].getIntValue() != 0; s.noten.push_back (q); } } }
        setze (s); if ((int) W (kKlang) != klangGeladen) ladeKlang();
    }

    //---- MIDI-Datei ----
    String dateiName() const { const auto s = holeStand(); const int t = s.fuer.bars; return T ("WALZE ") + tonNamen()[s.fuer.root] + " " + T (mr::scales()[(size_t) s.fuer.scale].name) + " " + T (mr::grooves()[(size_t) s.fuer.groove].name) + " " + String (juce::roundToInt (bpm.load())) + " BPM " + String (t) + (t == 1 ? " Takt" : " Takte") + ".mid"; }
    bool schreibeMidi (const juce::File& f) const { const auto s = holeStand(); const auto d = mr::writeMidi (s.noten, bpm.load(), W (kSwing) * 100.0, s.fuer.bars * 4.0, "WALZE"); f.getParentDirectory().createDirectory(); return f.replaceWithData (d.data(), d.size()); }

    const std::vector<Werkspreset>& werk() const override
    {
        static const std::vector<Werkspreset> w {
            { "Förderstrecke", "Rollend", "rhythmus=0 skala=1 dichte=0.62 bewegung=0.12 luecke=0.9 laenge=0.45 klang=0 keim=11" }, { "Nachtschicht", "Rollend", "rhythmus=0 skala=0 dichte=0.8 bewegung=0.25 luecke=0.95 sprung=0.08 klang=1 keim=5" }, { "Dauerlast", "Rollend", "rhythmus=4 skala=1 dichte=0.75 bewegung=0.1 luecke=0.5 klang=3 keim=23" }, { "Walzstraße", "Rollend", "rhythmus=0 skala=3 dichte=1 bewegung=0.3 luecke=0.95 laenge=0.3 klang=6 keim=8 takte=2" },
            { "Stempeluhr", "Offbeat", "rhythmus=1 skala=1 dichte=0 bewegung=0.1 luecke=1 laenge=0.6 klang=1 keim=3 takte=1" }, { "Überdruck", "Offbeat", "rhythmus=1 skala=6 dichte=0.35 bewegung=0.35 luecke=0.9 sprung=0.25 klang=4 keim=17" }, { "Rangierbahnhof", "Offbeat", "rhythmus=1 skala=2 dichte=0.6 bewegung=0.45 luecke=0.85 klang=0 keim=31 takte=2" },
            { "Dreischicht", "Gebrochen", "rhythmus=2 skala=1 dichte=0.4 bewegung=0.2 luecke=0.2 klang=1 keim=9" }, { "Schräglage", "Gebrochen", "rhythmus=3 skala=0 dichte=0.45 bewegung=0.4 luecke=0.35 klang=3 keim=14 takte=2" }, { "Loses Blech", "Gebrochen", "rhythmus=7 skala=5 dichte=0.5 bewegung=0.5 luecke=0.4 sprung=0.2 klang=5 keim=27 takte=2" }, { "Kippschalter", "Gebrochen", "rhythmus=7 skala=4 dichte=0.35 bewegung=0.55 luecke=0.6 klang=0 keim=6 swing=0.56" },
            { "Säurebad", "Säure", "rhythmus=5 skala=1 dichte=0.6 bewegung=0.7 sprung=0.35 glide=0.4 akzent=0.8 luecke=0.2 klang=2 keim=12" }, { "Kettensäge", "Säure", "rhythmus=5 skala=6 dichte=0.8 bewegung=0.55 sprung=0.45 glide=0.3 akzent=0.9 luecke=0.1 klang=2 keim=44 takte=1" }, { "Ätzung", "Säure", "rhythmus=5 skala=4 dichte=0.45 bewegung=0.6 sprung=0.3 glide=0.55 akzent=0.7 luecke=0.4 klang=2 keim=19 swing=0.54" },
            { "Fundament", "Tief", "rhythmus=6 skala=0 dichte=0.2 bewegung=0.25 sprung=0 laenge=0.9 luecke=0.3 klang=1 keim=2 takte=4" }, { "Grundwasser", "Tief", "rhythmus=6 skala=1 dichte=0.5 bewegung=0.35 sprung=0 glide=0.3 laenge=0.8 luecke=0.6 klang=5 keim=33 takte=4 swing=0.55" }, { "Schwerlast", "Tief", "rhythmus=6 skala=3 dichte=0.35 bewegung=0.2 sprung=0.05 laenge=0.7 luecke=0.8 klang=6 keim=15 takte=2" } };
        return w;
    }
    void werkLaden (int i) override
    {
        grundstellung(); juce::StringArray rest; juce::ValueTree z ("ZUSATZ"); for (auto& t : juce::StringArray::fromTokens (T (werk()[(size_t) i].daten), " ", "")) if (t.startsWith ("keim=")) z.setProperty ("keim", t.substring (5), nullptr); else rest.add (t); werteSetzen (rest.joinIntoString (" ")); zusatzLesen (z);
    }
    juce::AudioProcessorEditor* createEditor() override;

    enum { kGrund, kOktave, kSkala, kRhythmus, kTakte, kDichte, kBewegung, kSprung, kLuecke, kLaenge, kAkzent, kGlide, kMensch, kSwing, kKlang, kFilter, kAusklang, kSchmutz, kPegel, kAusgabe, kMit, kKick };
    float W (int i) const { return p[(size_t) i]->load (std::memory_order_relaxed); }
    std::atomic<bool> hoeren { false }; std::atomic<double> zeigerPos { -1 }, bpm { 130 }; std::atomic<int> version { 0 }, gespielt { 0 };
    int offen() const { return (int) klingend.size(); }

private:
    static constexpr const char* ids[] = { "grund", "oktave", "skala", "rhythmus", "takte", "dichte", "bewegung", "sprung", "luecke", "laenge", "akzent", "glide", "mensch", "swing", "klang", "filter", "ausklang", "schmutz", "pegel", "ausgabe", "mitlaufen", "kick" };
    struct Folge { int n = 0; double laenge = 8; std::array<mr::Note, 256> note; };
    struct Ereignis { int wo; bool an; int ton; float v; }; struct Klingend { int ton; double ende; };

    void timerCallback() override { pruefeEinstellung(); }
    static int stelle (double schlaege, double bps, int n) { return juce::jlimit (0, n - 1, (int) (schlaege / bps + 0.5)); }
    void ereignis (int wo, bool an, int ton, float v) { if (zahl < (int) liste.size()) liste[(size_t) zahl++] = { wo, an, ton, v }; }
    void allesAus() { for (auto& k : klingend) ereignis (0, false, k.ton, 0); klingend.clear(); }
    void ladeKlang()
    {
        const int i = juce::jlimit (0, (int) mr::bank::walze().size() - 1, (int) W (kKlang)); const auto v = mr::bank::load ('w', i); for (int o = 0; o < mr::sy::numOsc; ++o) engine.loadSource (o, (int) v.v[(size_t) mr::sy::osc (o, mr::sy::oEngine)], (int) v.v[(size_t) mr::sy::osc (o, mr::sy::oSource)]);
        const juce::SpinLock::ScopedLockType l (schloss); neueWerte = v.v; klangNeu = true; klangGeladen = i;
    }
    void uebernimm()
    {
        if (folgeNeu.load() || klangNeu.load()) { const juce::SpinLock::ScopedTryLockType l (schloss); if (l.isLocked()) { if (folgeNeu) { folge = neueFolge; folgeNeu = false; } if (klangNeu) { werte = neueWerte; klangNeu = false; for (int i = 0; i < mr::sy::total; ++i) engine.setParam (i, werte[(size_t) i]); } } }
        const int f = mr::sy::flt (0, mr::sy::fCut); engine.setParam (f, juce::jlimit (20.0f, 20000.0f, werte[(size_t) f] * std::exp2 (3.0f * W (kFilter)))); engine.setParam (mr::sy::macro (1), W (kAusklang)); engine.setParam (mr::sy::macro (2), W (kSchmutz));
    }

    std::vector<std::atomic<float>*> p; double fs = 48000; Takt takt; mr::SynthEngine engine; mr::Smoother pegel; Kick kick; int kickBei = -1;
    juce::CriticalSection standSchloss; Stand stand; juce::SpinLock schloss; Folge folge, neueFolge; std::atomic<bool> folgeNeu { false }, klangNeu { false }; std::array<float, mr::sy::total> werte {}, neueWerte {}; int klangGeladen = -1;
    std::array<Ereignis, 1024> liste; int zahl = 0; std::vector<Klingend> klingend; bool lief = false; double naechste = 0, freiPos = 0;
};

//==============================================================================
/** Notenfeld: Doppelklick setzt und löscht, Ziehen verschiebt, rechter Rand ändert die Länge, unten der Anschlag. */
class Rolle : public Anzeige, public juce::SettableTooltipClient
{
public:
    Rolle (Prozessor& q, Colour a) : pr (q), akz (a), hell (leucht (a)) { setWantsKeyboardFocus (true); setTooltip (T ("Doppelklick setzt oder löscht eine Note, Ziehen verschiebt sie, am rechten Rand änderst du die Länge. Unten stellst du den Anschlag ein. Rechtsklick öffnet mehr.")); neu(); }
    void neu() { stand = pr.holeStand(); gesehen = pr.version; int lo = 127, hi = 0; for (auto& n : stand.noten) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); } if (lo > hi) lo = hi = 12 * (stand.fuer.octave + 2) + stand.fuer.root; const int fehlt = juce::jmax (0, 19 - (hi - lo)); unten = lo - 2 - fehlt / 3; oben = hi + 2 + fehlt - fehlt / 3; repaint(); }
    void auffrischen() override { if (gesehen != pr.version && ! zieht) neu(); const double z = pr.zeigerPos.load(); if (z != zeiger) { zeiger = z; repaint(); } }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); const auto f = feld(), v = anschlag(); const double L = laenge(); const float zh = f.getHeight() / (float) (oben - unten + 1); const auto& leiter = mr::scales()[(size_t) stand.fuer.scale].steps;
        for (int t = unten; t <= oben; ++t)
        {
            const int k = ((t - stand.fuer.root) % 12 + 12) % 12; const bool drin = std::find (leiter.begin(), leiter.end(), k) != leiter.end(); const auto z = Rectangle<float> (f.getX(), Y (t), f.getWidth(), zh); if (drin) { g.setColour (k == 0 ? akz.withAlpha (0.20f) : farbe::raster.withAlpha (0.75f)); g.fillRect (z.reduced (0, 0.5f)); }
            const bool schwarz = juce::MidiMessage::isMidiNoteBlack (t); const auto ta = Rectangle<float> (f.getX() - 34, Y (t), 32, zh).reduced (0, 0.5f); g.setColour (k == 0 ? akz : schwarz ? farbe::anthrazit : Colour (0xffb9c1bd)); g.fillRect (ta); if (zh > 8.5f && (drin || k == 0)) { g.setColour (k == 0 ? farbe::auf (akz) : schwarz ? farbe::licht : farbe::schwarz); g.setFont (schrift (juce::jmin (11.0f, zh), halbfett)); g.drawText (T (mr::noteName (t % 12)) + (k == 0 ? String (t / 12 - 2) : String()), ta.reduced (3, 0), juce::Justification::centredLeft); }
        }
        const int schritte = (int) (L * 4); for (int s = 0; s <= schritte; ++s) { const float x = X (s * 0.25); const bool takt = s % 16 == 0, viertel = s % 4 == 0; if (! viertel && f.getWidth() / (float) schritte < 5) continue; g.setColour (takt ? farbe::lichtLeise.withAlpha (0.75f) : viertel ? farbe::rasterHell.brighter (0.25f) : farbe::raster.brighter (0.15f)); g.fillRect (x, f.getY(), takt ? 1.5f : 1.0f, v.getBottom() - f.getY()); }
        for (int s = 0; s < (int) L; ++s) { const float x = X (s); juce::Path p; p.addTriangle (x - 4, f.getY() - 7, x + 4, f.getY() - 7, x, f.getY() - 1); g.setColour (farbe::lichtLeise.withAlpha (0.8f)); g.fillPath (p); }
        for (int i = 0; i < (int) stand.noten.size(); ++i)
        {
            const auto& n = stand.noten[(size_t) i]; const auto k = kasten (n); const float st = (float) n.velocity / 127; const bool sp = zeiger >= n.start && zeiger < n.start + n.length;
            if (n.glide) if (const auto* q = danach (n)) { g.setColour (hell.withAlpha (0.6f)); g.drawLine (k.getRight() - 2, k.getCentreY(), X (q->start) + 2, Y (q->pitch) + zh / 2, 2.0f); }
            g.setColour (sp ? farbe::licht : hell.withMultipliedBrightness (0.45f + 0.55f * st)); g.fillRoundedRectangle (k, 2); if (i == wahl) { g.setColour (farbe::licht); g.drawRoundedRectangle (k.expanded (1), 2.5f, 1.5f); }
            const float h = v.getHeight() * st, x = X (n.start); g.setColour (i == wahl ? farbe::licht : hell.withAlpha (0.75f)); g.fillRect (x + 1, v.getBottom() - h, 3.0f, h); g.fillEllipse (x - 0.5f, v.getBottom() - h - 3, 6, 6);
        }
        g.setColour (farbe::lichtLeise); g.setFont (schrift (11, mittel)); g.drawText ("Anschlag", Rectangle<float> (r.getX() + 6, v.getY(), 38, v.getHeight()), juce::Justification::centredLeft); if (stand.eigen) { g.setColour (hell); g.drawText (T ("nachgearbeitet"), f.withHeight (16).reduced (6, 2), juce::Justification::topRight); }
        if (zeiger >= 0) { g.setColour (farbe::licht.withAlpha (0.85f)); g.fillRect (X (zeiger), f.getY(), 1.5f, v.getBottom() - f.getY()); }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int i = treffer (e.position); setMouseCursor (i < 0 ? juce::MouseCursor::NormalCursor : amRand (i, e.position) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus(); neu(); zieht = false; art = nichts; wahl = treffer (e.position); if (e.mods.isPopupMenu()) { if (wahl >= 0) menue(); repaint(); return; } vorher = stand; const auto v = anschlag();
        if (e.position.y >= v.getY() - 4) { wahl = naechsteBei (e.position.x); if (wahl >= 0) { art = staerke; zieht = true; ziehe (e); } } else if (wahl >= 0) { art = amRand (wahl, e.position) ? dehnen : schieben; anfang = stand.noten[(size_t) wahl]; zieht = true; } repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (zieht) ziehe (e); }
    void mouseUp (const juce::MouseEvent&) override { if (zieht) { zieht = false; if (geaendert) { fertig(); } geaendert = false; } }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        zieht = false; geaendert = false; if (e.position.y >= anschlag().getY() - 4 || ! feld().contains (e.position)) return; vorher = pr.holeStand(); stand = vorher; if (const int i = treffer (e.position); i >= 0) { stand.noten.erase (stand.noten.begin() + i); wahl = -1; }
        else { if (stand.noten.size() >= 256) return; mr::Note n; n.start = juce::jlimit (0.0, laenge() - 0.25, std::floor (B (e.position.x) * 4) / 4); n.pitch = tonBei (e.position.y); n.length = 0.25 * (0.25 + 0.75 * stand.fuer.gate) + 0.05; n.velocity = 100; stand.noten.push_back (n); wahl = (int) stand.noten.size() - 1; } fertig();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (! juce::isPositiveAndBelow (wahl, (int) stand.noten.size())) return false; vorher = pr.holeStand(); auto& n = stand.noten[(size_t) wahl]; if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { stand.noten.erase (stand.noten.begin() + wahl); wahl = -1; }
        else if (k.getKeyCode() == juce::KeyPress::upKey) n.pitch = juce::jmin (127, n.pitch + (k.getModifiers().isShiftDown() ? 12 : 1)); else if (k.getKeyCode() == juce::KeyPress::downKey) n.pitch = juce::jmax (0, n.pitch - (k.getModifiers().isShiftDown() ? 12 : 1)); else return false; fertig(); return true;
    }
private:
    enum Art { nichts, schieben, dehnen, staerke };
    double laenge() const { return stand.fuer.bars * 4.0; }
    Rectangle<float> feld() const { return getLocalBounds().toFloat().reduced (10).withTrimmedLeft (36).withTrimmedTop (6).withTrimmedBottom (50); }
    Rectangle<float> anschlag() const { const auto f = feld(); return { f.getX(), f.getBottom() + 10, f.getWidth(), 38 }; }
    float X (double b) const { const auto f = feld(); return f.getX() + (float) (b / laenge()) * f.getWidth(); } double B (float x) const { const auto f = feld(); return (x - f.getX()) / f.getWidth() * laenge(); }
    float Y (int t) const { const auto f = feld(); return f.getY() + (float) (oben - t) * f.getHeight() / (float) (oben - unten + 1); } int tonBei (float y) const { const auto f = feld(); return juce::jlimit (0, 127, oben - (int) std::floor ((y - f.getY()) / (f.getHeight() / (float) (oben - unten + 1)))); }
    Rectangle<float> kasten (const mr::Note& n) const { const float h = feld().getHeight() / (float) (oben - unten + 1); return Rectangle<float> (X (n.start), Y (n.pitch), juce::jmax (4.0f, X (n.start + n.length) - X (n.start)), h).reduced (0.5f, 1); }
    int treffer (juce::Point<float> p) const { for (int i = (int) stand.noten.size(); --i >= 0;) if (kasten (stand.noten[(size_t) i]).expanded (2, 1).contains (p)) return i; return -1; }
    bool amRand (int i, juce::Point<float> p) const { const auto k = kasten (stand.noten[(size_t) i]); return p.x > k.getRight() - juce::jmin (6.0f, k.getWidth() * 0.35f); }
    int naechsteBei (float x) const { int b = -1; float d = 14; for (int i = 0; i < (int) stand.noten.size(); ++i) if (const float q = std::abs (X (stand.noten[(size_t) i].start) + 2 - x); q < d) { d = q; b = i; } return b; }
    const mr::Note* danach (const mr::Note& n) const { const mr::Note* b = nullptr; for (auto& q : stand.noten) if (q.start > n.start && (b == nullptr || q.start < b->start)) b = &q; return b; }
    void ziehe (const juce::MouseEvent& e)
    {
        if (! juce::isPositiveAndBelow (wahl, (int) stand.noten.size())) return; auto& n = stand.noten[(size_t) wahl]; const bool frei = e.mods.isAltDown() || e.mods.isCommandDown(); auto rast = [&] (double b, double r) { return frei ? b : std::round (b / r) * r; };
        if (art == staerke) { const auto v = anschlag(); n.velocity = juce::jlimit (1, 127, juce::roundToInt ((v.getBottom() - e.position.y) / v.getHeight() * 127)); }
        if (art == schieben) { n.start = juce::jlimit (0.0, laenge() - 0.0625, rast (anfang.start + B (e.position.x) - B (e.mouseDownPosition.x), 0.25)); n.pitch = juce::jlimit (juce::jmax (0, unten - 12), juce::jmin (127, oben + 12), anfang.pitch + tonBei (e.position.y) - tonBei (e.mouseDownPosition.y)); }
        if (art == dehnen) n.length = juce::jlimit (0.05, laenge() - n.start, juce::jmax (0.06, rast (anfang.length + B (e.position.x) - B (e.mouseDownPosition.x), 0.125))); geaendert = true; repaint();
    }
    void fertig()
    {
        const auto w = juce::isPositiveAndBelow (wahl, (int) stand.noten.size()) ? stand.noten[(size_t) wahl] : mr::Note(); std::stable_sort (stand.noten.begin(), stand.noten.end(), [] (const mr::Note& a, const mr::Note& b) { return a.start < b.start; }); if (wahl >= 0) for (int i = 0; i < (int) stand.noten.size(); ++i) if (stand.noten[(size_t) i].start == w.start && stand.noten[(size_t) i].pitch == w.pitch) wahl = i;
        stand.eigen = true; auto neuer = stand; pr.undo.beginNewTransaction(); pr.undo.perform (new Prozessor::Wechsel (pr, vorher, neuer)); neu();
    }
    void menue()
    {
        juce::PopupMenu m; const auto n = stand.noten[(size_t) wahl]; m.addItem (1, T ("Glide zur nächsten Note"), true, n.glide); m.addItem (2, T ("Oktave hoch")); m.addItem (3, T ("Oktave tiefer")); m.addSeparator(); m.addItem (4, T ("Löschen")); m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<Rolle> (this)] (int r) { if (safe == nullptr || r == 0) return; auto& s = *safe; if (! juce::isPositiveAndBelow (s.wahl, (int) s.stand.noten.size())) return; s.vorher = s.pr.holeStand(); auto& q = s.stand.noten[(size_t) s.wahl]; if (r == 1) { q.glide = ! q.glide; if (const auto* d = s.danach (q)) q.length = q.glide ? (d->start - q.start) * 1.08 : juce::jmin (q.length, (d->start - q.start) * 0.9); } if (r == 2) q.pitch = juce::jmin (127, q.pitch + 12); if (r == 3) q.pitch = juce::jmax (0, q.pitch - 12); if (r == 4) { s.stand.noten.erase (s.stand.noten.begin() + s.wahl); s.wahl = -1; } s.fertig(); });
    }
    Prozessor& pr; Colour akz, hell; Stand stand, vorher; mr::Note anfang; int gesehen = -1, unten = 24, oben = 48, wahl = -1; Art art = nichts; bool zieht = false, geaendert = false; double zeiger = -1;
};

/** Sechs Vorschläge als kleine Notenbilder. */
class Auswahl : public Anzeige, public juce::SettableTooltipClient
{
public:
    Auswahl (Prozessor& q, Colour a) : Anzeige (12), pr (q), akz (a), hell (leucht (a)) { setTooltip (T ("Sechs Vorschläge aus denselben Einstellungen. Klick übernimmt einen, Würfeln bringt sechs neue.")); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void auffrischen() override { if (gesehen != pr.version) { gesehen = pr.version; const auto s = pr.holeStand(); wahl = s.eigen ? -1 : s.wahl; takte = s.fuer.bars; for (int i = 0; i < kandidaten; ++i) bild[(size_t) i] = Prozessor::vorschlag (s, i); repaint(); } }
    void paint (Graphics& g) override
    {
        const float w = (float) getWidth() / kandidaten; for (int i = 0; i < kandidaten; ++i)
        {
            const auto r = Rectangle<float> (w * (float) i, 0, w, (float) getHeight()).reduced (i == 0 ? 0.0f : 2.0f, 0).withTrimmedRight (i == 0 ? 2.0f : 0.0f); zeichneGlas (g, r, 4); if (i == wahl) { g.setColour (hell); g.drawRoundedRectangle (r.reduced (1.5f), 3.5f, 2); } const auto f = r.reduced (8, 7).withTrimmedLeft (13); int lo = 127, hi = 0; for (auto& n : bild[(size_t) i]) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); } hi = juce::jmax (hi, lo + 8);
            g.setColour (farbe::raster); for (int t = 0; t < takte * 4; ++t) g.fillRect (f.getX() + f.getWidth() * (float) t / (float) (takte * 4), f.getY(), 1.0f, f.getHeight());
            g.setColour (i == wahl ? hell : farbe::licht.withAlpha (0.75f)); for (auto& n : bild[(size_t) i]) g.fillRect (f.getX() + f.getWidth() * (float) (n.start / (takte * 4.0)), f.getBottom() - 3 - (f.getHeight() - 3) * (float) (n.pitch - lo) / (float) (hi - lo), juce::jmax (2.0f, f.getWidth() * (float) (juce::jmin (n.length, 0.3) / (takte * 4.0))), 3.0f);
            g.setFont (schrift (15, fett)); g.setColour (i == wahl ? hell : farbe::lichtLeise); g.drawText (String::charToString ((juce::juce_wchar) ('A' + i)), r.reduced (6, 0).withWidth (12), juce::Justification::centredLeft);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { pr.waehle (juce::jlimit (0, kandidaten - 1, e.x * kandidaten / juce::jmax (1, getWidth()))); }
private:
    Prozessor& pr; Colour akz, hell; std::array<std::vector<mr::Note>, kandidaten> bild; int gesehen = -1, wahl = 0, takte = 2;
};

/** Griff, an dem die MIDI-Datei in Live gezogen wird. */
class Ziehgriff : public juce::Component, public juce::SettableTooltipClient
{
public:
    Ziehgriff (Prozessor& q, Colour a) : pr (q), akz (a) { setTooltip (T ("Zieh diese Fläche auf eine MIDI-Spur in Live. Du bekommst einen fertigen Clip mit Swing und Anschlag.")); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f); juce::Path p; p.addRoundedRectangle (r, 5); g.saveState(); g.reduceClipRegion (p); g.fillAll (farbe::schwarz); g.setColour (akz.withMultipliedBrightness (isMouseOver() ? 1.15f : 1.0f)); for (float x = -r.getHeight(); x < r.getWidth() + r.getHeight(); x += 22) { juce::Path s; s.addQuadrilateral (x, r.getBottom(), x + 11, r.getBottom(), x + 11 + r.getHeight(), 0, x + r.getHeight(), 0); g.fillPath (s); }
        const auto k = r.reduced (9); g.setColour (farbe::schwarz); g.fillRoundedRectangle (k, 3); g.restoreState(); g.setColour (farbe::licht); g.setFont (schrift (18, fett)); g.drawText (T ("In Live ziehen"), k.withTrimmedLeft (28), juce::Justification::centred); for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j) g.fillEllipse (k.getX() + 12 + (float) i * 6, k.getCentreY() - 11 + (float) j * 6.5f, 2.6f, 2.6f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { unterwegs = false; }
    void mouseDrag (const juce::MouseEvent& e) override { if (unterwegs || e.getDistanceFromDragStart() < 6) return; unterwegs = true; const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MUSII").getChildFile (juce::File::createLegalFileName (pr.dateiName())); if (pr.schreibeMidi (f)) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this); }
private:
    Prozessor& pr; Colour akz; bool unterwegs = false;
};

class Fenster : public Gehaeuse, private juce::Timer
{
public:
    static constexpr juce::uint32 signal = 0xffde5307;
    explicit Fenster (Prozessor& q) : Gehaeuse (q, "Basslines auf Zuruf", Colour (signal), 1000, 620), pr (q), rolle (q, akzent), auswahl (q, akzent), griff (q, akzent), wuerfeln (T ("Würfeln"), T ("Sechs neue Vorschläge mit denselben Einstellungen")), hoeren (T ("Vorhören"), T ("Spielt das Muster auch bei stehendem Transport")), sichern (T ("MIDI sichern"), T ("Speichert das Muster als MIDI-Datei")), rhythmus (q.zustand, "rhythmus", akzent, T ("Welche Sechzehntel zuerst kommen"), {}, 4), ausgabe (q.zustand, "ausgabe", akzent, T ("MIDI kannst du in Live auf eine andere Spur legen: dort unter MIDI From diese Spur und WALZE wählen"))
    {
        for (auto* c : std::initializer_list<juce::Component*> { &rolle, &auswahl, &griff, &wuerfeln, &hoeren, &sichern, &rhythmus, &ausgabe }) blatt.addAndMakeVisible (c); auto& z = q.zustand;
        rolle.setBounds (22, 62, 700, 340); auswahl.setBounds (22, 410, 590, 52); wuerfeln.setBounds (618, 410, 104, 52); wuerfeln.setzeAktiv (true, akzent);
        liste ("grund", "Grundton", { 750, 72, 66, 38 }); liste ("oktave", "Oktave", { 822, 72, 56, 38 }, [] { return juce::StringArray { "0", "1", "2", "3" }; }); liste ("takte", "Länge", { 884, 72, 82, 38 }); liste ("skala", "Tonleiter", { 750, 112, 216, 38 }); rhythmus.setBounds (750, 180, 216, 104);
        hoeren.setBounds (750, 316, 104, 28); taster ("kick", "Kick dazu", { 862, 316, 104, 28 }, "Gerade Kick auf dem Grundton, nur zum Mithören"); taster ("mitlaufen", "Mit Live laufen", { 750, 350, 104, 24 }, "Startet und stoppt mit dem Transport"); ausgabe.setBounds (862, 350, 104, 24); griff.setBounds (738, 410, 162, 52); sichern.setBounds (906, 410, 72, 52);
        const char* k[][3] = { { "dichte", "Dichte", "Wie viele Töne pro Takt" }, { "luecke", "Kick-Lücke", "Hält die Schläge der Kick frei" }, { "bewegung", "Bewegung", "Wie oft die Linie den Grundton verlässt" }, { "sprung", "Oktavsprung", "Wie oft ein Ton eine Oktave höher springt" }, { "laenge", "Notenlänge", "Kurz und trocken bis gebunden" }, { "akzent", "Akzent", "Unterschied zwischen leisen und lauten Tönen" }, { "glide", "Glide", "Wie oft Töne ineinander gleiten" }, { "swing", "Swing", "50 % ist gerade" }, { "mensch", "Mensch", "Kleine Unterschiede im Anschlag" } };
        for (int i = 0; i < 9; ++i) regler (k[i][0], k[i][1], k[i][2], { 32 + i * 76, 494, 72, 94 });
        liste ("klang", "", { 752, 488, 214, 24 }); regler ("filter", "Filter", "Öffnet oder schließt das Filter um bis zu drei Oktaven", { 748, 516, 54, 80 }); regler ("ausklang", "Ausklang", "Längerer Decay", { 804, 516, 54, 80 }); regler ("schmutz", "Schmutz", "Verzerrung dazu", { 860, 516, 54, 80 }); regler ("pegel", "Pegel", "Lautstärke des eingebauten Klangs", { 916, 516, 54, 80 });
        wuerfeln.klick = [this] { pr.wuerfle(); }; hoeren.klick = [this] { pr.hoeren = ! pr.hoeren.load(); }; sichern.klick = [this] { waehler = std::make_unique<juce::FileChooser> (T ("MIDI sichern"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (juce::File::createLegalFileName (pr.dateiName())), "*.mid"); waehler->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (const auto f = c.getResult(); f != juce::File()) pr.schreibeMidi (f.withFileExtension ("mid")); }); };
        juce::ignoreUnused (z); startTimerHz (12); fertig();
    }
    ~Fenster() override { pr.hoeren = false; }
    void zeichne (Graphics& g) override { zeichneFeld (g, { 738, 62, 240, 98 }, "TON"); zeichneFeld (g, { 738, 170, 240, 124 }, "RHYTHMUS"); zeichneFeld (g, { 738, 304, 240, 80 }, "ABSPIELEN"); zeichneFeld (g, { 22, 478, 700, 124 }, "MUSTER"); zeichneFeld (g, { 738, 478, 240, 124 }, "KLANG"); }
    Rolle& notenfeld() { return rolle; }
private:
    void regler (const char* id, const char* n, const char* h, Rectangle<int> r) { teile.push_back (std::make_unique<Regler> (pr.zustand, id, T (n), T (h))); teile.back()->setBounds (r); blatt.addAndMakeVisible (*teile.back()); }
    void liste (const char* id, const char* n, Rectangle<int> r, std::function<juce::StringArray()> texte = {}) { teile.push_back (std::make_unique<Liste> (pr.zustand, id, T (n), String(), std::move (texte))); teile.back()->setBounds (r); blatt.addAndMakeVisible (*teile.back()); }
    void taster (const char* id, const char* n, Rectangle<int> r, const char* h) { teile.push_back (std::make_unique<Taster> (pr.zustand, id, T (n), akzent, T (h))); teile.back()->setBounds (r); blatt.addAndMakeVisible (*teile.back()); }
    void timerCallback() override { hoeren.setzeAktiv (pr.hoeren.load(), akzent); hoeren.setzeText (pr.hoeren.load() ? T ("Anhalten") : T ("Vorhören")); }
    Prozessor& pr; Rolle rolle; Auswahl auswahl; Ziehgriff griff; Knopf wuerfeln, hoeren, sichern; Leiste rhythmus, ausgabe; std::vector<std::unique_ptr<juce::Component>> teile; std::unique_ptr<juce::FileChooser> waehler;
};
inline juce::AudioProcessorEditor* Prozessor::createEditor() { return new Fenster (*this); }
} // namespace walze
