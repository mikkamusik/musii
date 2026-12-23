// SOG: Lautstärke im Takt der Kick. Auslösung über Raster, Note oder Kick, frei formbare Kurve, drei Bänder, Phasenvergleich.
#pragma once
#include "../ui/Geraet.h"
#include "../core/mr/duck.h"

namespace sog
{
using namespace ui;

struct Zyklus { const char* name; double schlaege; };
inline const std::vector<Zyklus>& zyklen()
{
    static const std::vector<Zyklus> z { { "1/32", 0.125 }, { "1/16 T", 1.0 / 6 }, { "1/16", 0.25 }, { "1/16 .", 0.375 }, { "1/8 T", 1.0 / 3 }, { "1/8", 0.5 }, { "1/8 .", 0.75 }, { "1/4 T", 2.0 / 3 }, { "1/4", 1 }, { "1/4 .", 1.5 }, { "1/2", 2 }, { "1 Takt", 4 }, { "2 Takte", 8 } };
    return z;
}

/** Ein Messpunkt für die Anzeigen, rund 6000 je Sekunde. */
struct Punkt { float ein = 0, aus = 0, kickTief = 0, bassTief = 0, gain = 1, phase = 0; };

class Prozessor : public Maschine
{
public:
    static Bauplan plan()
    {
        Bauplan b; juce::StringArray z; for (auto& x : zyklen()) z.add (T (x.name));
        b.wahl ("ausloeser", "Auslöser", { "Takt", "Note", "Kick" }, 0); b.wahl ("zyklus", "Zyklus", z, 8);
        b.zahl ("tiefe", "Tiefe", 0, 1, 1, "%"); b.zahl ("attack", "Attack", 0.05f, 40, 1, "ms", Lauf::log); b.zahl ("halten", "Halten", 0, 0.6f, 0, "%"); b.zahl ("laenge", "Länge", 0.1f, 1, 1, "%"); b.zahl ("biegung", "Biegung", -1, 1, 0, "");
        b.zahl ("versatz", "Versatz", -0.5f, 0.5f, 0, "%"); b.zahl ("glatt", "Glätten", 0.1f, 25, 1.0f, "ms", Lauf::log);
        b.an ("baender", "Bänder", false); b.zahl ("f1", "Trennung tief", 40, 500, 120, "Hz", Lauf::log); b.zahl ("f2", "Trennung hoch", 600, 10000, 2500, "Hz", Lauf::log);
        b.zahl ("t1", "Tiefe Bass", 0, 1, 1, "%"); b.zahl ("t2", "Tiefe Mitten", 0, 1, 0.7f, "%"); b.zahl ("t3", "Tiefe Höhen", 0, 1, 0.35f, "%");
        b.ganz ("note", "Note", -1, 127, -1, [] (int v) { return v < 0 ? T ("Alle") : juce::MidiMessage::getMidiNoteName (v, true, true, 3); });
        b.wahl ("quelle", "Kick-Quelle", { "Sidechain", "Eingang" }, 0); b.zahl ("schwelle", "Schwelle", -60, 0, -24, "dB"); b.zahl ("sperre", "Sperrzeit", 20, 600, 120, "ms", Lauf::log); b.an ("horch", "Kick hören", false);
        b.zahl ("verzug", "Bass später", 0, 20, 0, "ms"); b.an ("polung", "Polung drehen", false); b.zahl ("ausgang", "Ausgang", -24, 12, 0, "dB");
        return b;
    }

    Prozessor() : Maschine (BusesProperties().withInput ("Eingang", juce::AudioChannelSet::stereo(), true).withInput ("Kick", juce::AudioChannelSet::stereo(), true).withOutput ("Ausgang", juce::AudioChannelSet::stereo(), true), "SOG", plan())
    {
        kurve = mr::factoryShapes()[0].nodes; hoerKurve.reserve (64); hoerKurve = kurve; for (auto* id : ids) p.push_back (zeiger (id));
    }

    bool acceptsMidi() const override { return true; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto a = l.getMainOutputChannelSet(), s = l.getChannelSet (true, 1);
        return (a == juce::AudioChannelSet::mono() || a == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == a && (s.isDisabled() || s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay (double sr, int) override
    {
        fs = sr; huelle.prepare (sr); kick.prepare (sr); weiche.reset(); bandMix.prepare (sr, 8); pol.prepare (sr, 4); aus.prepare (sr, 15); horch.prepare (sr, 8); for (auto& t : bandTiefe) t.prepare (sr, 15);
        linie.assign ((size_t) std::ceil (sr * 0.021) + 8, {}); schreib = 0; verzugAlt = verzugNeu = 0; blende = 1; tiefKick.set (140, 0.7071, sr); tiefBass.set (140, 0.7071, sr); tiefKick.reset(); tiefBass.reset(); teiler = juce::jmax (1, juce::roundToInt (sr / 6000.0)); rate = sr / teiler; zaehler = 0; sammel = {}; tabelleNeu = true; f1Alt = f2Alt = -1; erster = true;
    }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals nd; const int n = b.getNumSamples(); if (n == 0) return; takt.lies (getPlayHead()); bpm.store ((float) takt.bpm);
        const Spur ein (*this, b, true, 0), sc (*this, b, true, 1); if (! ein.da) return;
        const int art = (int) W (kAusloeser); const double zyk = zyklen()[(size_t) W (kZyklus)].schlaege, proProbe = takt.bpm / (60.0 * fs), zykProben = zyk / proProbe; const bool scGenutzt = sc.da && W (kQuelle) < 0.5f;
        einstellen();
        auto ev = midi.begin(); const int notenfilter = (int) W (kNote); const D2 nichts;
        for (int i = 0; i < n; ++i)
        {
            const D2 x (ein.l[i], ein.r[i]), k = sc.da ? D2 (sc.l[i], sc.r[i]) : nichts, trig = scGenutzt ? k : x; const double km = 0.5 * (trig.l + trig.r); double g = 1.0;
            for (; ev != midi.end() && (*ev).samplePosition <= i; ++ev) { const auto m = (*ev).getMessage(); if (art == 1 && m.isNoteOn() && (notenfilter < 0 || m.getNoteNumber() == notenfilter)) { huelle.trigger(); ++ausgeloest; } }
            const bool hit = kick.tick (km); if (hit && art == 2) { huelle.trigger(); ++ausgeloest; }
            if (art == 0) { if (takt.laeuft) { const double q = (takt.ppq + i * proProbe) / zyk; g = huelle.tickSync (tabelle, q - std::floor (q)); } else g = huelle.tickOneShot (tabelle, zykProben); }
            else g = huelle.tickOneShot (tabelle, zykProben);

            // Laufzeit und Polung des Basses
            linie[(size_t) schreib] = x; auto lies = [&] (int d) { int q = schreib - d; if (q < 0) q += (int) linie.size(); return linie[(size_t) q]; };
            if (blende >= 1.0 && verzugNeu != verzugSoll) { verzugAlt = verzugNeu; verzugNeu = verzugSoll; blende = 0; }
            D2 y = lies (verzugNeu); if (blende < 1.0) { y = lies (verzugAlt) * D2 (1 - blende) + y * D2 (blende); blende += 100.0 / fs; } if (++schreib >= (int) linie.size()) schreib = 0;
            y *= D2 (pol.tick());

            const double bm = bandMix.tick(), t1 = bandTiefe[0].tick(), t2 = bandTiefe[1].tick(), t3 = bandTiefe[2].tick(); D2 z = y * D2 (g);
            if (bm > 0.0001) { D2 a, m, h; weiche.split (y, a, m, h); const double w = 1 - g; const D2 s = a * D2 (1 - w * t1) + m * D2 (1 - w * t2) + h * D2 (1 - w * t3); z = z * D2 (1 - bm) + s * D2 (bm); }
            z *= D2 (aus.tick()); const double hm = horch.tick(); if (hm > 0.0001) z = z * D2 (1 - hm) + trig * D2 (hm);

            tiefKick.tick (0.5 * (k.l + k.r)); tiefBass.tick (0.5 * (z.l + z.r));
            sammel.ein = juce::jmax (sammel.ein, (float) mr::maxAbs (x)); sammel.aus = juce::jmax (sammel.aus, (float) mr::maxAbs (z));
            if (++zaehler >= teiler) { zaehler = 0; sammel.kickTief = (float) tiefKick.lp; sammel.bassTief = (float) tiefBass.lp; sammel.gain = (float) g; sammel.phase = (float) huelle.phase(); ring.push (sammel); sammel = {}; }
            ein.l[i] = (float) z.l; ein.r[i] = (float) z.r; if (ein.l == ein.r) ein.l[i] = (float) (0.5 * (z.l + z.r));
        }
        kickPegel.store ((float) kick.level()); kickDa.store (sc.da); midi.clear();
    }

    //---- Kurve (Oberfläche schreibt, Audio liest) ----
    std::vector<mr::CurveNode> holeKurve() const { const juce::SpinLock::ScopedLockType l (schloss); return kurve; }
    void setzeKurve (std::vector<mr::CurveNode> k) { if (k.size() < 2 || k.size() > 48) return; { const juce::SpinLock::ScopedLockType l (schloss); kurve = std::move (k); } ++kurvenStand; }
    mr::DuckSettings einstellung() const { return { W (kTiefe), W (kAttack), W (kHalten), W (kBiegung), W (kLaenge), W (kVersatz), W (kGlatt) }; }
    double zyklusSekunden() const { return zyklen()[(size_t) W (kZyklus)].schlaege * 60.0 / juce::jmax (20.0f, bpm.load()); }

    void zusatzSchreiben (juce::ValueTree& t) override { String s; for (auto& k : holeKurve()) s << String (k.x, 5) << "," << String (k.y, 5) << "," << String (k.bend, 4) << ";"; t.setProperty ("kurve", s, nullptr); }
    void zusatzLesen (const juce::ValueTree& t) override
    {
        std::vector<mr::CurveNode> k; for (auto& s : juce::StringArray::fromTokens (t.getProperty ("kurve").toString(), ";", "")) { const auto v = juce::StringArray::fromTokens (s, ",", ""); if (v.size() == 3) k.push_back ({ juce::jlimit (0.0f, 1.0f, v[0].getFloatValue()), juce::jlimit (0.0f, 1.0f, v[1].getFloatValue()), juce::jlimit (-1.0f, 1.0f, v[2].getFloatValue()) }); }
        setzeKurve (k.size() >= 2 ? k : mr::factoryShapes()[0].nodes);
    }

    const std::vector<Werkspreset>& werk() const override
    {
        static const std::vector<Werkspreset> w {
            { "Viertel, klassisch", "Bass und Kick", "kurve=0" }, { "Offbeat-Bass", "Bass und Kick", "kurve=7 attack=2" }, { "Rollender Bass", "Bass und Kick", "kurve=2 tiefe=0.92" },
            { "Kurz weg, sofort da", "Bass und Kick", "kurve=0 laenge=0.45 attack=0.5" }, { "Nur der Sub weicht", "Bass und Kick", "kurve=0 baender=1 t1=1 t2=0.25 t3=0 f1=110" }, { "Kick im Sidechain", "Bass und Kick", "kurve=0 ausloeser=2 schwelle=-24 attack=0.5" }, { "Kick per MIDI-Note", "Bass und Kick", "kurve=0 ausloeser=1 attack=0.5" },
            { "Rumpel atmet", "Rumpel", "kurve=2 halten=0.08 biegung=-0.2" }, { "Rumpel hinter der Kick", "Rumpel", "kurve=1 halten=0.15" }, { "Rumpel als Galopp", "Rumpel", "kurve=11 tiefe=0.85" }, { "Hallfahne im Loch", "Rumpel", "kurve=3 baender=1 t1=1 t2=0.9 t3=0.7" },
            { "Fläche pumpt", "Flächen", "kurve=3 tiefe=0.8 glatt=6" }, { "Fläche, ein Takt", "Flächen", "kurve=8 zyklus=11 glatt=12 tiefe=0.9" }, { "Gegenatem", "Flächen", "kurve=9 zyklus=10 glatt=10" }, { "Nur ein Hauch", "Flächen", "kurve=0 tiefe=0.3 attack=4 glatt=5" },
            { "Tor Sechzehntel", "Tore", "kurve=6 zyklus=2 glatt=0.8" }, { "Tor Achtel", "Tore", "kurve=5 zyklus=5 glatt=0.8" }, { "Treppe", "Tore", "kurve=12 zyklus=10" }, { "Vierteiler", "Tore", "kurve=13 zyklus=10" }, { "Stolpern", "Tore", "kurve=11 zyklus=10" }, { "Triolenfahrt", "Tore", "kurve=1 zyklus=4" },
            { "Sog zur Eins", "Übergänge", "kurve=8 zyklus=11" }, { "Zwei Takte ausatmen", "Übergänge", "kurve=14 zyklus=12 glatt=8" }, { "Welle", "Übergänge", "kurve=15 zyklus=11 glatt=8" } };
        return w;
    }
    void werkLaden (int i) override
    {
        grundstellung(); const String d = T (werk()[(size_t) i].daten); juce::StringArray rest; int k = 0;
        for (auto& t : juce::StringArray::fromTokens (d, " ", "")) if (t.startsWith ("kurve=")) k = t.fromFirstOccurrenceOf ("=", false, false).getIntValue(); else rest.add (t);
        werteSetzen (rest.joinIntoString (" ")); setzeKurve (mr::factoryShapes()[(size_t) juce::jlimit (0, 15, k)].nodes);
    }

    juce::AudioProcessorEditor* createEditor() override;

    enum { kAusloeser, kZyklus, kTiefe, kAttack, kHalten, kLaenge, kBiegung, kVersatz, kGlatt, kBaender, kF1, kF2, kT1, kT2, kT3, kNote, kQuelle, kSchwelle, kSperre, kHorch, kVerzug, kPolung, kAusgang };
    float W (int i) const { return p[(size_t) i]->load (std::memory_order_relaxed); }

    mr::ScopeRing<Punkt, 14> ring; std::atomic<float> bpm { 130.0f }, kickPegel { 0.0f }; std::atomic<bool> kickDa { false }; std::atomic<int> ausgeloest { 0 }, kurvenStand { 0 }; double rate = 6000;

private:
    using D2 = mr::D2;
    static constexpr const char* ids[] = { "ausloeser", "zyklus", "tiefe", "attack", "halten", "laenge", "biegung", "versatz", "glatt", "baender", "f1", "f2", "t1", "t2", "t3", "note", "quelle", "schwelle", "sperre", "horch", "verzug", "polung", "ausgang" };

    void einstellen()
    {
        const auto s = einstellung(); if (kurvenStand.load() != gelesen) { const juce::SpinLock::ScopedTryLockType l (schloss); if (l.isLocked()) { hoerKurve.assign (kurve.begin(), kurve.end()); gelesen = kurvenStand.load(); tabelleNeu = true; } }
        if (tabelleNeu || s.hold != alt.hold || s.curve != alt.curve || s.length != alt.length) { tabelle.build (hoerKurve, s); alt = s; tabelleNeu = false; }
        huelle.set (s); kick.set (W (kSchwelle), W (kSperre)); if (W (kF1) != f1Alt || W (kF2) != f2Alt) { f1Alt = W (kF1); f2Alt = W (kF2); weiche.set (f1Alt, f2Alt, fs); }
        bandMix.set (W (kBaender) > 0.5f ? 1 : 0); for (int i = 0; i < 3; ++i) bandTiefe[(size_t) i].set (W (kT1 + i)); pol.set (W (kPolung) > 0.5f ? -1 : 1); aus.set (mr::dbToGain (W (kAusgang))); horch.set (W (kHorch) > 0.5f ? 1 : 0); verzugSoll = juce::roundToInt (W (kVerzug) * 0.001 * fs);
        if (erster) { erster = false; for (auto* q : { &bandMix, &pol, &aus, &horch }) q->snap (q->target); for (auto& t : bandTiefe) t.snap (t.target); verzugAlt = verzugNeu = verzugSoll; }
    }

    std::vector<std::atomic<float>*> p; double fs = 48000; Takt takt; mr::DuckEnvelope huelle; mr::DuckTable tabelle; mr::KickTrigger kick; mr::ThreeBand<D2> weiche; mr::Smoother bandMix, pol, aus, horch; std::array<mr::Smoother, 3> bandTiefe;
    std::vector<D2> linie; int schreib = 0, verzugAlt = 0, verzugNeu = 0, verzugSoll = 0, teiler = 8, zaehler = 0, gelesen = -1; double blende = 1; mr::Svf<double> tiefKick, tiefBass; Punkt sammel; mr::DuckSettings alt; bool tabelleNeu = true, erster = true; float f1Alt = -1, f2Alt = -1;
    mutable juce::SpinLock schloss; std::vector<mr::CurveNode> kurve, hoerKurve;
};

//==============================================================================
/** Großes Messglas: Kurve bearbeiten, darunter läuft der echte Pegel des Zyklus mit. */
class KurvenGlas : public Anzeige, public juce::SettableTooltipClient
{
public:
    explicit KurvenGlas (Prozessor& q, Colour a) : pr (q), hell (leucht (a)) { punkte.resize (8192); setTooltip (T ("Punkte ziehen, Doppelklick setzt oder löscht einen Punkt, zwischen zwei Punkten ziehen biegt die Linie. Umschalt rastet am Sechzehntel ein.")); }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); const auto f = feld(); g.saveState(); g.reduceClipRegion (f.toNearestInt().expanded (1));
        for (int i = 0; i <= 16; ++i) { g.setColour (i % 4 == 0 ? farbe::rasterHell : farbe::raster); g.fillRect (f.getX() + f.getWidth() * (float) i / 16, f.getY(), 1.0f, f.getHeight()); }
        for (int i = 0; i <= 4; ++i) { g.setColour (i % 4 == 0 ? farbe::rasterHell : farbe::raster); g.fillRect (f.getX(), f.getY() + f.getHeight() * (float) i / 4, f.getWidth(), 1.0f); }

        // Pegel des letzten Zyklus: grau der Eingang, farbig was übrig bleibt
        const int w = juce::jmax (1, (int) f.getWidth()); pegelE.assign ((size_t) w, 0); pegelA.assign ((size_t) w, 0); const int n = juce::jlimit (64, 8192, juce::roundToInt (pr.zyklusSekunden() * pr.rate)); pr.ring.latest (punkte.data(), n); float letzteP = -1, letzterG = 1;
        for (int i = 0; i < n; ++i) { const auto& k = punkte[(size_t) i]; const int x = juce::jlimit (0, w - 1, (int) (k.phase * (float) w)); pegelE[(size_t) x] = juce::jmax (pegelE[(size_t) x], k.ein); pegelA[(size_t) x] = juce::jmax (pegelA[(size_t) x], k.aus); letzteP = k.phase; letzterG = k.gain; }
        auto hoch = [&] (float v) { return f.getHeight() * juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (v, -48.0f) + 48.0f) / 48.0f); };
        auto fuellen = [&] (std::vector<float>& v, Colour c) { juce::Path p; p.startNewSubPath (f.getX(), f.getBottom()); float halt = 0; for (int x = 0; x < w; ++x) { halt = juce::jmax (v[(size_t) x], halt * 0.80f); p.lineTo (f.getX() + (float) x, f.getBottom() - hoch (halt)); } p.lineTo (f.getRight(), f.getBottom()); p.closeSubPath(); g.setColour (c); g.fillPath (p); };
        fuellen (pegelE, farbe::licht.withAlpha (0.10f)); fuellen (pegelA, hell.withAlpha (0.20f));

        const auto s = pr.einstellung(); const auto knoten = pr.holeKurve(); tab.build (knoten, s);
        juce::Path roh, wirk; for (int x = 0; x <= w; ++x) { const float t = (float) x / (float) w; const auto a = juce::Point<float> (f.getX() + (float) x, f.getBottom() - mr::evalNodes (knoten, t) * f.getHeight()); double q = t - s.offset; q -= std::floor (q); const auto b = juce::Point<float> (a.x, f.getBottom() - (float) (1.0 - s.depth * (1.0 - tab.at (q))) * f.getHeight()); if (x == 0) { roh.startNewSubPath (a); wirk.startNewSubPath (b); } else { roh.lineTo (a); wirk.lineTo (b); } }
        g.setColour (farbe::licht.withAlpha (0.30f)); g.strokePath (roh, juce::PathStrokeType (1.0f)); zeichneStrahl (g, wirk, hell, 2.2f); g.restoreState();
        if (letzteP >= 0 && pr.ring.written() > 0) { const float x = f.getX() + letzteP * f.getWidth(); g.setColour (farbe::licht.withAlpha (0.5f)); g.fillRect (x, f.getY(), 1.0f, f.getHeight()); const float y = f.getBottom() - letzterG * f.getHeight(); g.setColour (hell); g.fillEllipse (x - 5, y - 5, 10, 10); g.setColour (farbe::glas); g.fillEllipse (x - 2, y - 2, 4, 4); }
        for (size_t i = 0; i < knoten.size(); ++i) { const auto q = ort (knoten[i]); const float d = (int) i == griff || (int) i == ueber ? 6.0f : 4.5f; g.setColour (farbe::glas); g.fillEllipse (q.x - d, q.y - d, 2 * d, 2 * d); g.setColour (farbe::licht); g.drawEllipse (q.x - d + 1, q.y - d + 1, 2 * d - 2, 2 * d - 2, 1.8f); }

        g.setFont (schrift (10.5f, ziffer)); g.setColour (farbe::lichtLeise); for (int i = 0; i < 4; ++i) g.drawText (String (i * 25) + " %", juce::roundToInt (f.getX() + f.getWidth() * (float) i / 4) + 4, (int) f.getBottom() + 1, 40, 13, juce::Justification::centredLeft);
        g.drawText (zahlText ((float) (pr.zyklusSekunden() * 1000.0), "ms") + "  bei  " + String (pr.bpm.load(), 1) + " BPM", (int) f.getX() + 6, (int) f.getY() + 5, 260, 14, juce::Justification::centredLeft);
        const auto red = juce::Decibels::gainToDecibels (letzterG, -60.0f); g.setColour (hell); g.setFont (schrift (13, zifferFett)); g.drawText (red < -59 ? T ("zu") : red > -0.05f ? T ("offen") : String (red, 1) + " dB", (int) f.getRight() - 90, (int) f.getY() + 5, 84, 16, juce::Justification::centredRight);
    }

    void mouseMove (const juce::MouseEvent& e) override { const int u = naechster (e.position); if (u != ueber) { ueber = u; repaint(); } setMouseCursor (u >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        griff = naechster (e.position); strecke = -1; const auto k = pr.holeKurve(); if (griff < 0) { const float x = wert (e.position).x; for (size_t i = 0; i + 1 < k.size(); ++i) if (x >= k[i].x && x <= k[i + 1].x) strecke = (int) i; if (strecke >= 0) startBiegung = k[(size_t) strecke].bend; }
        if (griff > 0 && griff + 1 < (int) k.size() && e.mods.isPopupMenu()) { auto c = k; c.erase (c.begin() + griff); pr.setzeKurve (c); griff = -1; }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto k = pr.holeKurve();
        if (griff >= 0 && griff < (int) k.size())
        {
            auto v = wert (e.position); if (e.mods.isShiftDown()) { v.x = std::round (v.x * 16) / 16; v.y = std::round (v.y * 8) / 8; } const auto i = (size_t) griff;
            k[i].y = v.y; if (griff == 0) k[i].x = 0; else if (i + 1 == k.size()) k[i].x = 1; else k[i].x = juce::jlimit (k[i - 1].x + 0.002f, juce::jmax (k[i - 1].x + 0.002f, k[i + 1].x - 0.002f), v.x);
            pr.setzeKurve (k); repaint();
        }
        else if (strecke >= 0 && strecke + 1 < (int) k.size()) { const bool auf = k[(size_t) strecke + 1].y >= k[(size_t) strecke].y; k[(size_t) strecke].bend = juce::jlimit (-1.0f, 1.0f, startBiegung + (float) e.getDistanceFromDragStartY() / 110.0f * (auf ? 1.0f : -1.0f)); pr.setzeKurve (k); repaint(); }
    }
    void mouseUp (const juce::MouseEvent&) override { griff = strecke = -1; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        auto k = pr.holeKurve(); const int i = naechster (e.position); if (i > 0 && i + 1 < (int) k.size()) k.erase (k.begin() + i); else if (i < 0 && k.size() < 48) { const auto v = wert (e.position); auto it = std::find_if (k.begin(), k.end(), [&] (auto& q) { return q.x > v.x; }); if (it != k.begin() && it != k.end()) k.insert (it, { v.x, v.y, 0 }); } pr.setzeKurve (k); repaint();
    }
private:
    Rectangle<float> feld() const { return getLocalBounds().toFloat().reduced (12, 10).withTrimmedBottom (12); }
    juce::Point<float> ort (const mr::CurveNode& k) const { const auto f = feld(); return { f.getX() + k.x * f.getWidth(), f.getBottom() - k.y * f.getHeight() }; }
    juce::Point<float> wert (juce::Point<float> p) const { const auto f = feld(); return { juce::jlimit (0.0f, 1.0f, (p.x - f.getX()) / f.getWidth()), juce::jlimit (0.0f, 1.0f, (f.getBottom() - p.y) / f.getHeight()) }; }
    int naechster (juce::Point<float> p) const { const auto k = pr.holeKurve(); int b = -1; float d = 11; for (size_t i = 0; i < k.size(); ++i) if (const float q = ort (k[i]).getDistanceFrom (p); q < d) { d = q; b = (int) i; } return b; }
    Prozessor& pr; Colour hell; std::vector<Punkt> punkte; std::vector<float> pegelE, pegelA; mr::DuckTable tab; int griff = -1, ueber = -1, strecke = -1; float startBiegung = 0;
};

/** 16 Kurven als kleine Tasten. */
class KurvenTasten : public juce::Component, public juce::TooltipClient
{
public:
    KurvenTasten (Prozessor& q, Colour a) : pr (q), akz (a) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (Graphics& g) override
    {
        g.setColour (farbe::schwarz); g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.5f); const auto jetzt = pr.holeKurve(); stand = pr.kurvenStand.load();
        for (int i = 0; i < 16; ++i)
        {
            const auto r = taste (i).reduced (1.5f); const auto& n = mr::factoryShapes()[(size_t) i].nodes; bool an = n.size() == jetzt.size(); for (size_t k = 0; an && k < n.size(); ++k) an = std::abs (n[k].x - jetzt[k].x) < 1e-3f && std::abs (n[k].y - jetzt[k].y) < 1e-3f && std::abs (n[k].bend - jetzt[k].bend) < 1e-3f;
            if (an) g.setColour (akz); else g.setGradientFill (juce::ColourGradient (Colour (i == ueber ? 0xff4c5458 : 0xff3f464a), 0, r.getY(), Colour (0xff30363a), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 2.5f);
            const auto f = r.reduced (7, 7); juce::Path p; for (int x = 0; x <= 30; ++x) { const float t = (float) x / 30; const juce::Point<float> q (f.getX() + t * f.getWidth(), f.getBottom() - mr::evalNodes (n, t) * f.getHeight()); if (x == 0) p.startNewSubPath (q); else p.lineTo (q); } g.setColour (an ? farbe::auf (akz) : farbe::licht); g.strokePath (p, juce::PathStrokeType (1.7f));
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { const int i = index (e.position); pr.setzeKurve (mr::factoryShapes()[(size_t) i].nodes); repaint(); }
    void mouseMove (const juce::MouseEvent& e) override { const int i = index (e.position); if (i != ueber) { ueber = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { ueber = -1; repaint(); }
    String getTooltip() override { return ueber >= 0 ? T (mr::factoryShapes()[(size_t) ueber].name) : String(); }
    void pruefe() { if (stand != pr.kurvenStand.load()) repaint(); }
private:
    Rectangle<float> taste (int i) const { const float w = (float) getWidth() / 16; return { w * (float) i, 0, w, (float) getHeight() }; }
    int index (juce::Point<float> p) const { return juce::jlimit (0, 15, (int) (p.x * 16 / (float) getWidth())); }
    Prozessor& pr; Colour akz; int ueber = -1, stand = -1;
};

/** Kick gegen Bass unter 140 Hz: Wellenform, Korrelation, Vorschlag für Laufzeit und Polung. */
class PhasenGlas : public Anzeige
{
public:
    PhasenGlas (Prozessor& q, Colour a) : Anzeige (20), pr (q), hell (leucht (a)) { punkte.resize (8192); }
    struct Vorschlag { bool gut = false; float ms = 0; bool drehen = false; float korrelation = 0; } vorschlag;
    std::function<void()> beiNeu;

    void auffrischen() override
    {
        if (++bild % 4 == 0)
        {
            const int n = juce::jlimit (512, 6000, juce::roundToInt (pr.rate * juce::jlimit (0.35, 1.0, pr.zyklusSekunden()))); pr.ring.latest (punkte.data(), n); kick.resize ((size_t) n); bass.resize ((size_t) n); gegen.resize ((size_t) n);
            for (int i = 0; i < n; ++i) { kick[(size_t) i] = punkte[(size_t) i].kickTief; bass[(size_t) i] = punkte[(size_t) i].bassTief; gegen[(size_t) i] = -bass[(size_t) i]; }
            stand = mr::comparePhase (kick, bass, pr.rate); vorschlag = {};
            if (stand.valid)
            {
                const auto b = mr::comparePhase (kick, gegen, pr.rate); const float jetzt = pr.W (Prozessor::kVerzug); double beste = stand.correlation + 0.05;
                auto pruefe = [&] (const mr::PhaseReport& q, bool dreh) { const float ziel = jetzt + (float) q.bestShiftMs; if (ziel >= -0.01f && ziel <= 20.0f && q.bestCorrelation > beste) { beste = q.bestCorrelation; vorschlag = { true, juce::jmax (0.0f, ziel), dreh, (float) q.bestCorrelation }; } }; pruefe (stand, false); pruefe (b, true);
            }
            if (beiNeu) beiNeu();
        }
        repaint();
    }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); auto f = r.reduced (9, 8); const auto fuss = f.removeFromBottom (14), kopfzeile = f.removeFromTop (14); f.removeFromBottom (4); g.setColour (farbe::rasterHell); g.fillRect (f.getX(), f.getCentreY(), f.getWidth(), 1.0f);
        if (! stand.valid) { g.setColour (farbe::lichtLeise); g.setFont (schrift (13, text)); g.drawFittedText (pr.kickDa.load() ? T ("Kick in den Sidechain-Eingang legen,\ndann erscheinen hier Kick und Bass.") : T ("Der Host liefert keinen Sidechain."), getLocalBounds().reduced (14), juce::Justification::centred, 3); return; }
        float mk = 1e-4f, mb = 1e-4f; for (auto v : kick) mk = juce::jmax (mk, std::abs (v)); for (auto v : bass) mb = juce::jmax (mb, std::abs (v)); const int n = (int) kick.size(); int start = 0; for (int i = 1; i < n; ++i) if (punkte[(size_t) i].phase < punkte[(size_t) i - 1].phase - 0.3f) start = i;
        const float m = juce::jmax (mk, mb); auto linie = [&] (const std::vector<float>& v, Colour c, float d) { juce::Path p; const int w = (int) f.getWidth(); for (int x = 0; x <= w; ++x) { const int i = (start + x * n / (w + 1)) % n; const juce::Point<float> q (f.getX() + (float) x, f.getCentreY() - v[(size_t) i] / m * f.getHeight() * 0.48f); if (x == 0) p.startNewSubPath (q); else p.lineTo (q); } g.setColour (c); g.strokePath (p, juce::PathStrokeType (d)); };
        linie (kick, farbe::licht.withAlpha (0.75f), 1.3f); linie (bass, hell, 1.6f);
        const float c = (float) stand.correlation, mx = fuss.getCentreX(); g.setColour (farbe::raster); g.fillRect (fuss.withSizeKeepingCentre (fuss.getWidth(), 7)); g.setColour (c < -0.1f ? farbe::warnung : hell); g.fillRect (Rectangle<float>::leftTopRightBottom (juce::jmin (mx, mx + c * fuss.getWidth() / 2), fuss.getCentreY() - 3.5f, juce::jmax (mx, mx + c * fuss.getWidth() / 2), fuss.getCentreY() + 3.5f)); g.setColour (farbe::licht); g.fillRect (mx - 0.5f, fuss.getY() + 3, 1.0f, fuss.getHeight() - 6);
        g.setFont (schrift (11, ziffer)); g.drawText ((c >= 0 ? "+" : "") + String (c, 2), kopfzeile, juce::Justification::centredRight); g.setColour (farbe::lichtLeise); g.drawText (T ("unter 140 Hz"), kopfzeile, juce::Justification::centredLeft);
    }
private:
    Prozessor& pr; Colour hell; std::vector<Punkt> punkte; std::vector<float> kick, bass, gegen; mr::PhaseReport stand; int bild = 0;
};

/** Schmale Pegelanzeige mit Schwellenmarke. */
class KickPegel : public Anzeige
{
public:
    KickPegel (Prozessor& q, Colour a) : pr (q), hell (leucht (a)) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r, 3); const auto f = r.reduced (4, 4); auto x = [&] (float db) { return f.getX() + f.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60) / 60); }; const float db = juce::Decibels::gainToDecibels (pr.kickPegel.load(), -60.0f); halt = juce::jmax (db, halt - 1.2f);
        g.setColour (halt >= pr.W (Prozessor::kSchwelle) ? hell : farbe::lichtLeise); g.fillRect (Rectangle<float>::leftTopRightBottom (f.getX(), f.getY(), x (halt), f.getBottom())); g.setColour (farbe::licht); g.fillRect (x (pr.W (Prozessor::kSchwelle)) - 1, f.getY() - 2, 2.0f, f.getHeight() + 4);
        if (const int n = pr.ausgeloest.load(); n != zuletzt) { zuletzt = n; blitz = 1; } if (blitz > 0.05f) { g.setColour (hell.withAlpha (blitz)); g.fillEllipse (f.getRight() - 9, f.getCentreY() - 4, 8, 8); blitz *= 0.8f; }
    }
private:
    Prozessor& pr; Colour hell; float halt = -60, blitz = 0; int zuletzt = 0;
};

//==============================================================================
class Fenster : public Gehaeuse, private juce::Timer
{
public:
    static constexpr juce::uint32 signal = 0xfff0ca00;
    explicit Fenster (Prozessor& q) : Gehaeuse (q, "Lautstärke im Takt der Kick", Colour (signal), 940, 590), pr (q), glas (q, akzent), tasten (q, akzent), phase (q, akzent), pegel (q, akzent),
        art (q.zustand, "ausloeser", akzent, T ("Takt: läuft mit dem Projektraster. Note: jede MIDI-Note löst aus. Kick: hört auf den Sidechain-Eingang.")), quelle (q.zustand, "quelle", akzent, T ("Woher die Kick-Erkennung hört")), zyklus (q.zustand, "zyklus", T ("Zyklus"), T ("Länge eines Durchlaufs")), note (q.zustand, "note", T ("Note"), T ("Welche MIDI-Note auslöst")),
        horch (q.zustand, "horch", T ("Kick hören"), akzent, T ("Schaltet das Auslösesignal auf den Ausgang, um die Schwelle einzustellen")), baender (q.zustand, "baender", T ("getrennt"), akzent, T ("Bass, Mitten und Höhen verschieden tief absenken")), polung (q.zustand, "polung", T ("Polung"), akzent, T ("Dreht den Bass um 180 Grad")), uebernehmen (T ("Vorschlag übernehmen"))
    {
        for (auto* c : std::initializer_list<juce::Component*> { &glas, &tasten, &phase, &pegel, &art, &quelle, &zyklus, &note, &horch, &baender, &polung, &uebernehmen }) blatt.addAndMakeVisible (c);
        glas.setBounds (22, 62, 636, 292); tasten.setBounds (22, 360, 636, 40); art.setBounds (688, 78, 220, 26); zyklus.setBounds (688, 110, 106, 40); note.setBounds (802, 110, 106, 40);
        quelle.setBounds (688, 160, 134, 22); horch.setBounds (828, 160, 80, 22); pegel.setBounds (688, 189, 220, 14); regler ("schwelle", "Schwelle", 690, 210, "Ab diesem Pegel zählt ein Schlag als Kick"); regler ("sperre", "Sperrzeit", 768, 210, "So lange wird nach einer Auslösung kein weiterer Schlag gewertet"); regler ("ausgang", "Ausgang", 846, 210, "Pegel nach der Bearbeitung");
        const int y = 432; regler ("tiefe", "Tiefe", 34, y, "Wie weit die Lautstärke zurückgeht"); regler ("attack", "Attack", 102, y, "Weg nach unten. Unter 0,5 ms wird der Einsatz hart, ab 5 ms bleibt vom Bass ein Anschlag stehen."); regler ("halten", "Halten", 170, y, "Bleibt so lange unten, bevor die Kurve öffnet"); regler ("laenge", "Länge", 238, y, "Staucht die Kurve auf einen Teil des Zyklus"); regler ("biegung", "Biegung", 34, y + 74, "Öffnet früher oder später"); regler ("versatz", "Versatz", 102, y + 74, "Verschiebt die Kurve gegen das Raster"); regler ("glatt", "Glätten", 170, y + 74, "Rundet Ecken ab und verhindert Knackser");
        baender.setBounds (424, 434, 76, 22); regler ("f1", "Grenze 1", 340, y, "Grenze zwischen Bass und Mitten"); regler ("f2", "Grenze 2", 340, y + 74, "Grenze zwischen Mitten und Höhen"); regler ("t1", "Bass", 424, y + 38, "Anteil der Absenkung im Bass", 74); regler ("t2", "Mitten", 502, y + 38, "Anteil der Absenkung in den Mitten", 74); regler ("t3", "Höhen", 580, y + 38, "Anteil der Absenkung in den Höhen", 74);
        phase.setBounds (688, 320, 220, 118); regler ("verzug", "Bass später", 690, 446, "Verzögert den Bass, bis seine Welle zur Kick passt"); polung.setBounds (772, 462, 136, 22); uebernehmen.setBounds (772, 490, 136, 24); uebernehmen.setTooltip (T ("Stellt Laufzeit und Polung so ein, dass Kick und Bass sich unter 140 Hz am besten addieren"));
        uebernehmen.klick = [this] { const auto v = phase.vorschlag; if (! v.gut) return; auto setze = [this] (const char* id, float w) { auto* q = pr.zustand.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (w)); q->endChangeGesture(); }; setze ("verzug", v.ms); if (v.drehen) setze ("polung", pr.W (Prozessor::kPolung) > 0.5f ? 0.0f : 1.0f); };
        phase.beiNeu = [this] { const auto v = phase.vorschlag; uebernehmen.setEnabled (v.gut); const String t = v.gut ? String (v.ms, 1) + " ms" + (v.drehen ? T (" und Polung drehen") : String()) + T (" bringt ") + "+" + String (v.korrelation, 2) : T ("Kein besserer Sitz gefunden"); if (t != hinweis) { hinweis = t; blatt.repaint (680, 518, 236, 22); } };
        uebernehmen.setEnabled (false); art.beiWechsel = [this] (int) { sichtbar(); }; baender.beiWechsel = [this] (bool) { sichtbar(); }; sichtbar(); startTimerHz (8); fertig();
    }
    void zeichne (Graphics& g) override
    {
        zeichneFeld (g, { 676, 66, 244, 226 }, T ("AUSLÖSUNG")); zeichneFeld (g, { 676, 306, 244, 264 }, T ("PHASE KICK / BASS")); zeichneFeld (g, { 22, 418, 288, 152 }, T ("KURVE")); zeichneFeld (g, { 326, 418, 332, 152 }, T ("BÄNDER"));
        g.setColour (farbe::tinteLeise); g.setFont (schrift (13, text)); g.drawFittedText (hinweis, 688, 520, 220, 18, juce::Justification::centredLeft, 1, 0.8f); g.drawFittedText (T ("Weiß die Kick aus dem Sidechain, farbig der Bass"), 688, 540, 220, 16, juce::Justification::centredLeft, 1, 0.8f);
    }
private:
    void regler (const char* id, const char* name, int x, int y, const char* hilfe, int w = 66) { alle.push_back (std::make_unique<Regler> (pr.zustand, id, T (name), T (hilfe))); alle.back()->setBounds (x, y, w, w == 66 ? 72 : 88); blatt.addAndMakeVisible (*alle.back()); }
    void sichtbar() { const int a = art.gewaehlt(); note.setEnabled (a == 1); for (auto& r : alle) { if (r->id == "schwelle" || r->id == "sperre") r->setEnabled (a == 2); if (r->id.startsWith ("t") && r->id.length() == 2) r->setEnabled (baender.istAn()); if (r->id == "f1" || r->id == "f2") r->setEnabled (baender.istAn()); } quelle.setEnabled (a == 2); note.repaint(); quelle.repaint(); }
    void timerCallback() override { tasten.pruefe(); }
    Prozessor& pr; KurvenGlas glas; KurvenTasten tasten; PhasenGlas phase; KickPegel pegel; Leiste art, quelle; Liste zyklus, note; Taster horch, baender, polung; Knopf uebernehmen; std::vector<std::unique_ptr<Regler>> alle; String hinweis;
};

inline juce::AudioProcessorEditor* Prozessor::createEditor() { return new Fenster (*this); }
} // namespace sog
