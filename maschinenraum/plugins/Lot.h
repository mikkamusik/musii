// LOT: EQ mit acht Bändern, Kanalwahl je Band, Echtzeitspektrum, Grundton in Cent und Akkorden
#pragma once
#include "../ui/Geraet.h"
#include "../core/mr/chords.h"
#include "../core/mr/fft.h"
#include "../core/mr/filters.h"
#include "../core/mr/pitch.h"

namespace lot
{
using namespace ui;
using D2 = mr::D2;
constexpr int baender = 8;
enum Typ { glocke, tiefRegal, hochRegal, tiefSchnitt, hochSchnitt, kerbe, bandpass };
enum Kanal { stereo, links, rechts, mitte, seite };
inline const int stufen[] = { 6, 12, 18, 24, 36, 48, 72, 96 };
inline bool istSchnitt (int t) { return t == tiefSchnitt || t == hochSchnitt; }
inline bool hatGain (int t) { return t == glocke || t == tiefRegal || t == hochRegal; }

/** Koeffizienten eines Bandes, von Klang und Anzeige gemeinsam benutzt. */
struct Form
{
    std::array<mr::BiquadCoefs, mr::CutCascade::maxSections> c {}; int n = 0;
    void setze (int typ, double hz, double gain, double q, int stufe, double fs)
    {
        if (istSchnitt (typ)) { mr::CutCascade k; k.set (typ == tiefSchnitt, hz, stufen[juce::jlimit (0, 7, stufe)], q, fs); n = k.count; for (int i = 0; i < n; ++i) c[(size_t) i] = k.sections[(size_t) i]; return; }
        n = 1; switch (typ) { case tiefRegal: c[0] = mr::design::shelf (true, hz, juce::jlimit (0.2, 2.5, q), gain, fs); break; case hochRegal: c[0] = mr::design::shelf (false, hz, juce::jlimit (0.2, 2.5, q), gain, fs); break; case kerbe: c[0] = mr::design::notch (hz, q, fs); break; case bandpass: c[0] = mr::design::bandpass (hz, q, fs); break; default: c[0] = mr::design::bell (hz, q, gain, fs); }
    }
    double betrag (double w) const { double m = 1; for (int i = 0; i < n; ++i) m *= c[(size_t) i].magnitude (w); return m; }
};

struct Paar { float l = 0, r = 0; };

class Prozessor : public Maschine
{
public:
    static Bauplan plan()
    {
        Bauplan b; const float f[] = { 30, 80, 200, 500, 1200, 3000, 7000, 16000 }; const int t[] = { tiefSchnitt, tiefRegal, glocke, glocke, glocke, glocke, hochRegal, hochSchnitt };
        for (int i = 0; i < baender; ++i)
        {
            const String s (i + 1), n = "Band " + s + " "; auto id = [&] (const char* k) { return String (k) + s; }; auto nm = [&] (const char* k) { return n + T (k); };
            b.an (id ("an").toRawUTF8(), nm ("An").toRawUTF8(), false); b.wahl (id ("typ").toRawUTF8(), nm ("Bauart").toRawUTF8(), texte ({ "Glocke", "Tiefenregal", "Höhenregal", "Tiefschnitt", "Höhenschnitt", "Kerbe", "Bandpass" }), t[i]);
            b.zahl (id ("fr").toRawUTF8(), nm ("Frequenz").toRawUTF8(), 10, 22000, f[i], "Hz", Lauf::log); b.zahl (id ("gn").toRawUTF8(), nm ("Gain").toRawUTF8(), -24, 24, 0, "dB"); b.zahl (id ("gu").toRawUTF8(), nm ("Güte").toRawUTF8(), 0.1f, 40, i == 0 || i == 7 || i == 1 || i == 6 ? 0.707f : 1.0f, "", Lauf::log);
            b.wahl (id ("st").toRawUTF8(), nm ("Steilheit").toRawUTF8(), texte ({ "6 dB/Okt", "12 dB/Okt", "18 dB/Okt", "24 dB/Okt", "36 dB/Okt", "48 dB/Okt", "72 dB/Okt", "96 dB/Okt" }), 3); b.wahl (id ("ka").toRawUTF8(), nm ("Kanal").toRawUTF8(), texte ({ "Stereo", "Links", "Rechts", "Mitte", "Seite" }), 0);
        }
        b.zahl ("ausgang", "Ausgang", -24, 24, 0, "dB"); b.an ("umgehen", "Umgehen", false);
        b.wahl ("spektrum", "Spektrum", texte ({ "Aus", "Eingang", "Ausgang", "Beide" }), 3); b.wahl ("neigung", "Neigung", texte ({ "0 dB/Okt", "3 dB/Okt", "4,5 dB/Okt" }), 2); b.wahl ("umfang", "Umfang", texte ({ "6 dB", "12 dB", "24 dB" }), 1); b.an ("halten", "Spitzen halten", false);
        return b;
    }
    Prozessor() : Maschine (BusesProperties().withInput ("Eingang", juce::AudioChannelSet::stereo(), true).withOutput ("Ausgang", juce::AudioChannelSet::stereo(), true), "LOT", plan())
    { for (int i = 0; i < baender; ++i) for (int k = 0; k < 7; ++k) bp[(size_t) i][(size_t) k] = zeiger ((String (kuerzel[k]) + String (i + 1)).toRawUTF8()); pAus = zeiger ("ausgang"); pUm = zeiger ("umgehen"); }

    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto a = l.getMainOutputChannelSet(); return (a == juce::AudioChannelSet::mono() || a == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == a; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return zustand.getParameter ("umgehen"); }
    void prepareToPlay (double sr, int) override { rate.store (sr); fs = sr; for (auto& b : band) b.bereit (sr); aus.prepare (sr, 15); um.prepare (sr, 8); hoer.prepare (sr, 8); horchForm.setze (bandpass, 1000, 0, 2, 0, sr); erster = true; }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd; const int n = b.getNumSamples(); if (n == 0) return; const Spur s (*this, b, true, 0); if (! s.da) return; const bool mono = s.l == s.r;
        for (int i = 0; i < baender; ++i) band[(size_t) i].ziel (hole (i), erster); aus.set (mr::dbToGain (pAus->load())); um.set (pUm->load() > 0.5f ? 1 : 0); const int h = horch.load(); hoer.set (h >= 0 ? 1 : 0); if (h >= 0) { const auto e = hole (h); if (e.hz != horchHz || e.q != horchQ) { horchHz = e.hz; horchQ = e.q; horchForm.setze (bandpass, e.hz, 0, juce::jmax (1.0, e.q), 0, fs); } }
        if (erster) { erster = false; aus.snap (aus.target); um.snap (um.target); hoer.snap (hoer.target); }
        for (int i = 0; i < n;)
        {
            const int m = juce::jmin (16, n - i); for (auto& q : band) q.schritt (m, fs);
            for (int k = 0; k < m; ++k, ++i)
            {
                const D2 x (s.l[i], s.r[i]); D2 y = x; vor.push ({ s.l[i], s.r[i] }); for (auto& q : band) if (q.klingt) y = q.tick (y, mono); y *= D2 (aus.tick());
                const double hm = hoer.tick(); if (hm > 1e-4) y = y * D2 (1 - hm) + horchZ.tick (x, horchForm.c[0]) * D2 (hm); const double u = um.tick(); y = y * D2 (1 - u) + x * D2 (u);
                nach.push ({ (float) y.l, (float) y.r }); s.l[i] = (float) y.l; if (! mono) s.r[i] = (float) y.r;
            }
        }
    }
    struct Einstellung { bool an; int typ; double hz, gain, q; int stufe, kanal; };
    Einstellung hole (int i) const { const auto& q = bp[(size_t) i]; return { q[0]->load() > 0.5f, (int) q[1]->load(), q[2]->load(), q[3]->load(), q[4]->load(), (int) q[5]->load(), (int) q[6]->load() }; }

    const std::vector<Werkspreset>& werk() const override
    {
        static const std::vector<Werkspreset> w {
            { "Kick: Platz schaffen", "Einzelspur", "an1=1 fr1=28 st1=3 an3=1 fr3=260 gn3=-4 gu3=1.4 an5=1 fr5=3200 gn5=2 gu5=0.9" }, { "Kick: nur Körper", "Einzelspur", "an1=1 fr1=90 st1=5 an8=1 fr8=380 st8=5" }, { "Rumpel: unter die Kick", "Einzelspur", "an1=1 fr1=32 st1=5 gu1=0.707 an8=1 fr8=135 st8=3 an3=1 fr3=49 gn3=-3 gu3=1.2" }, { "Bass: Sub mono", "Einzelspur", "an1=1 fr1=150 st1=5 ka1=4 an2=1 fr2=30 typ2=3 st2=3" }, { "Percussion: Boden weg", "Einzelspur", "an1=1 fr1=180 st1=3 an7=1 fr7=9000 gn7=1.5" }, { "Hats: Schärfe raus", "Einzelspur", "an1=1 fr1=400 st1=3 an6=1 fr6=7500 gn6=-3 gu6=1.6 an7=1 fr7=12000 gn7=-1.5" }, { "Stimme: Telefon", "Einzelspur", "an1=1 fr1=420 st1=5 an8=1 fr8=3200 st8=5 an5=1 fr5=1400 gn5=5 gu5=1" },
            { "Bus: Kick mitte halten", "Gruppe", "an1=1 fr1=150 st1=5 ka1=4 an2=1 fr2=25 typ2=3 st2=3" }, { "Bus: Mitten lichten", "Gruppe", "an4=1 fr4=350 gn4=-2 gu4=0.8 an7=1 fr7=8000 gn7=1" }, { "Hall: aufräumen", "Gruppe", "an1=1 fr1=250 st1=3 an8=1 fr8=6000 st8=2 an4=1 fr4=700 gn4=-2 gu4=0.7" },
            { "Master: Seiten schlank", "Master", "an1=1 fr1=120 st1=4 ka1=4 an2=1 typ2=3 fr2=22 st2=3 an7=1 fr7=10000 gn7=1 ka7=4" }, { "Master: sanfte Kippe", "Master", "an2=1 fr2=90 gn2=1 an7=1 fr7=6000 gn7=1" }, { "Nur anzeigen", "Master", "spektrum=2 halten=1" } };
        return w;
    }
    juce::AudioProcessorEditor* createEditor() override;

    static constexpr const char* kuerzel[] = { "an", "typ", "fr", "gn", "gu", "st", "ka" };
    mr::ScopeRing<Paar, 15> vor, nach; std::atomic<double> rate { 48000 }; std::atomic<int> horch { -1 }; int gewaehlt = 0;

private:
    struct Band
    {
        Form form; std::array<mr::BiquadState<D2>, mr::CutCascade::maxSections> z; mr::Smoother f, g, q, w; int typ = -1, stufe = -1, kanal = 0; bool neu = true, klingt = false; double kw = 0;
        void bereit (double fs) { for (auto* s : { &f, &g, &q }) s->prepare (fs / 16, 12); w.prepare (fs, 6); for (auto& s : z) s.reset(); neu = true; typ = -1; klingt = false; }
        void ziel (const Einstellung& e, bool sofort) { f.set (std::log2 (e.hz)); g.set (e.gain); q.set (std::log2 (e.q)); w.set (e.an ? 1 : 0); if (sofort || (! klingt && e.an)) { f.snap (f.target); g.snap (g.target); q.snap (q.target); neu = true; if (! klingt) for (auto& s : z) s.reset(); } if (sofort) w.snap (w.target); if (e.typ != typ || e.stufe != stufe || e.kanal != kanal) { if (istSchnitt (e.typ) != istSchnitt (typ) || e.stufe != stufe || e.kanal != kanal) for (auto& s : z) s.reset(); typ = e.typ; stufe = e.stufe; kanal = e.kanal; neu = true; } klingt = e.an || w.value > 1e-5; }
        void schritt (int, double fs) { if (! klingt) return; if (neu || ! f.settled() || ! g.settled() || ! q.settled()) { f.tick(); g.tick(); q.tick(); form.setze (typ, std::exp2 (f.value), g.value, std::exp2 (q.value), stufe, fs); neu = false; } }
        D2 tick (D2 x, bool mono)
        {
            const double m = w.tick(); D2 v = kanal >= mitte && ! mono ? D2 (0.5 * (x.l + x.r), 0.5 * (x.l - x.r)) : x, y = v; for (int i = 0; i < form.n; ++i) y = z[(size_t) i].tick (y, form.c[(size_t) i]); y = v * D2 (1 - m) + y * D2 (m); if (mono) return kanal == seite ? x : y;
            switch (kanal) { case links: return { y.l, x.r }; case rechts: return { x.l, y.r }; case mitte: return { y.l + v.r, y.l - v.r }; case seite: return { v.l + y.r, v.l - y.r }; default: return y; }
        }
    };
    std::array<std::array<std::atomic<float>*, 7>, baender> bp {}; std::atomic<float>*pAus, *pUm; double fs = 48000, horchHz = 0, horchQ = 0; std::array<Band, baender> band; mr::Smoother aus, um, hoer; Form horchForm; mr::BiquadState<D2> horchZ; bool erster = true;
};

//==============================================================================
/** Hört in der Oberfläche mit: Grundton und Akkorde. */
struct Ohr
{
    explicit Ohr (Prozessor& q) : pr (q) {}
    void hoere()
    {
        const double sr = pr.rate.load(); if (sr != rate) { rate = sr; ton.prepare (sr); akkord.prepare (sr); gelesen = pr.vor.written(); puffer.resize (16384); } const auto w = pr.vor.written(); int n = (int) juce::jmin<juce::int64> (16384, w - gelesen); if (n <= 0) return; pr.vor.latest (puffer.data(), n); gelesen = w;
        for (int i = 0; i < n; ++i) { const double m = 0.5 * (puffer[(size_t) i].l + puffer[(size_t) i].r); laut = juce::jmax (laut * 0.99998, std::abs (m)); ton.push (m); akkord.push (m); }
    }
    void neu() { ton.reset(); akkord.reset(); }
    Prozessor& pr; mr::RootDetector ton; mr::ChordDetector akkord; double rate = 0, laut = 0; juce::int64 gelesen = 0; std::vector<Paar> puffer;
};

inline String notenText (double hz) { const double n = mr::hzToNote (hz); const int k = juce::roundToInt (n), c = juce::roundToInt ((n - k) * 100); return T (mr::noteName (k)) + String (k / 12 - 2) + (c == 0 ? String() : (c > 0 ? " +" : " ") + String (c) + " ct"); }

/** Spektrum und Kurve, Bänder direkt anfassen. */
class FilterGlas : public Anzeige, public juce::SettableTooltipClient
{
public:
    FilterGlas (Prozessor& q, Ohr& o, Colour a) : pr (q), ohr (o), hell (leucht (a).withMultipliedSaturation (0.75f)), fft (ordnung), fenster (mr::hannWindow (groesse)), puffer ((size_t) groesse), sp ((size_t) groesse) { setTooltip (T ("Doppelklick setzt ein Band, Ziehen stellt Frequenz und Gain, Mausrad die Güte, Rechtsklick öffnet die Auswahl")); }
    std::function<void()> beiWahl;

    void auffrischen() override
    {
        const int z = wahl ("spektrum"); if (z & 1) rechne (pr.vor, kurveV, haltV); if (z & 2) rechne (pr.nach, kurveN, haltN); const bool h = wahl ("halten") > 0; if (h != hielt) { hielt = h; std::fill (haltV.begin(), haltV.end(), -140.0f); std::fill (haltN.begin(), haltN.end(), -140.0f); } repaint();
    }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); const auto f = feld(); const double fs = pr.rate.load(); const int z = wahl ("spektrum");
        for (double hz : { 30., 40., 60., 70., 80., 90., 300., 400., 600., 700., 800., 900., 3000., 4000., 6000., 7000., 8000., 9000. }) { g.setColour (farbe::raster); g.fillRect (X (hz), f.getY(), 1.0f, f.getHeight()); }
        for (double hz : { 20., 50., 100., 200., 500., 1000., 2000., 5000., 10000., 20000. }) { g.setColour (farbe::rasterHell); g.fillRect (X (hz), f.getY(), 1.0f, f.getHeight()); g.setColour (farbe::lichtLeise); g.setFont (schrift (10.5f, ziffer)); g.drawText (hz >= 1000 ? String ((int) hz / 1000) + "k" : String ((int) hz), Rectangle<float> (X (hz) - 20, f.getBottom() + 2, 40, 13), juce::Justification::centred); }
        const float u = umfang(); for (int i = -3; i <= 3; ++i) { const float db = u * (float) i / 3; g.setColour (i == 0 ? farbe::rasterHell.brighter (0.25f) : farbe::raster); g.fillRect (f.getX(), Y (db), f.getWidth(), 1.0f); g.setColour (farbe::lichtLeise); g.setFont (schrift (10.5f, ziffer)); g.drawText ((i > 0 ? "+" : "") + String ((int) db), Rectangle<float> (f.getRight() + 3, Y (db) - 7, 26, 14), juce::Justification::centredLeft); }
        g.saveState(); g.reduceClipRegion (f.toNearestInt());

        if (const auto t = ohr.ton.result(); t.valid && t.confidence > 0.35) for (int k = 1; k <= 8; ++k) { const double hz = t.hz * k; g.setColour (farbe::licht.withAlpha (k == 1 ? 0.45f : 0.16f)); const float strich[] = { 3, 3 }; g.drawDashedLine ({ X (hz), f.getY(), X (hz), f.getBottom() }, strich, 2, 1.0f); if (k == 1) { g.setFont (schrift (11, zifferFett)); g.setColour (farbe::licht); g.drawText (notenText (t.hz), Rectangle<float> (X (hz) + 5, f.getY() + 4, 90, 13), juce::Justification::centredLeft); } }
        auto flaeche = [&] (const std::vector<float>& v, Colour fuell, Colour rand) { if (v.empty()) return; juce::Path p; p.startNewSubPath (f.getX(), f.getBottom()); for (int i = 0; i < spalten; ++i) p.lineTo (f.getX() + f.getWidth() * (float) i / (spalten - 1), S (v[(size_t) i])); p.lineTo (f.getRight(), f.getBottom()); p.closeSubPath(); if (! fuell.isTransparent()) { g.setGradientFill (juce::ColourGradient (fuell, 0, f.getY(), fuell.withMultipliedAlpha (0.25f), 0, f.getBottom(), false)); g.fillPath (p); } if (! rand.isTransparent()) { g.setColour (rand); g.strokePath (p, juce::PathStrokeType (1.0f)); } };
        if (z & 1) flaeche (kurveV, farbe::licht.withAlpha (z == 3 ? 0.13f : 0.26f), farbe::licht.withAlpha (0.25f)); if (z & 2) flaeche (kurveN, hell.withAlpha (0.38f), hell.withAlpha (0.55f)); if (hielt) flaeche (z & 2 ? haltN : haltV, {}, farbe::licht.withAlpha (0.55f));

        // Einzelne Bänder und Summen
        std::array<Form, baender> fo; std::array<Prozessor::Einstellung, baender> e; bool zweit = false; for (int i = 0; i < baender; ++i) { e[(size_t) i] = pr.hole (i); fo[(size_t) i].setze (e[(size_t) i].typ, e[(size_t) i].hz, e[(size_t) i].gain, e[(size_t) i].q, e[(size_t) i].stufe, fs); if (e[(size_t) i].an && e[(size_t) i].kanal != stereo) zweit = true; }
        const int w = (int) f.getWidth(); juce::Path a, b, einzel; for (int x = 0; x <= w; x += 1) { const double hz = H (f.getX() + (float) x), om = juce::jmin (3.1, juce::MathConstants<double>::twoPi * hz / fs); double ma = 1, mb = 1; for (int i = 0; i < baender; ++i) { const auto& k = e[(size_t) i]; if (! k.an) continue; const double m = fo[(size_t) i].betrag (om); if (k.kanal == stereo || k.kanal == links || k.kanal == mitte) ma *= m; if (k.kanal == stereo || k.kanal == rechts || k.kanal == seite) mb *= m; if (i == pr.gewaehlt) { const juce::Point<float> q (f.getX() + (float) x, Y ((float) mr::gainToDb (m))); if (einzel.isEmpty()) { einzel.startNewSubPath (f.getX(), Y (0)); } einzel.lineTo (q); } } const juce::Point<float> pa (f.getX() + (float) x, Y ((float) mr::gainToDb (ma))), pb (pa.x, Y ((float) mr::gainToDb (mb))); if (x == 0) { a.startNewSubPath (pa); b.startNewSubPath (pb); } else { a.lineTo (pa); b.lineTo (pb); } }
        if (! einzel.isEmpty()) { einzel.lineTo (f.getRight(), Y (0)); einzel.closeSubPath(); g.setColour (hell.withAlpha (0.18f)); g.fillPath (einzel); }
        if (zweit) { juce::Path d; const float strich[] = { 6, 4 }; juce::PathStrokeType (1.6f).createDashedStroke (d, b, strich, 2); g.setColour (farbe::licht.withAlpha (0.8f)); g.fillPath (d); } zeichneStrahl (g, a, hell.brighter (0.35f), 2.0f); g.restoreState();

        for (int i = 0; i < baender; ++i) { if (! e[(size_t) i].an) continue; const auto q = ort (i); const bool s = i == pr.gewaehlt; const float d = s ? 11.0f : 9.0f; g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (q.x - d, q.y - d + 1.5f, 2 * d, 2 * d); g.setColour (s ? farbe::licht : farbe::anthrazit); g.fillEllipse (q.x - d, q.y - d, 2 * d, 2 * d); g.setColour (s ? farbe::schwarz : hell); g.drawEllipse (q.x - d + 1, q.y - d + 1, 2 * d - 2, 2 * d - 2, 1.5f); g.setColour (s ? farbe::schwarz : farbe::licht); g.setFont (schrift (14, fett)); g.drawText (String (i + 1), Rectangle<float> (q.x - d, q.y - d, 2 * d, 2 * d), juce::Justification::centred); }
        if (maus.x > 0) { const double hz = H (maus.x); const String t = zahlText ((float) hz, "Hz") + "   " + notenText (hz); g.setFont (schrift (11, ziffer)); g.setColour (farbe::licht); g.drawText (t, f.toNearestInt().reduced (6, 4).removeFromTop (14), juce::Justification::centredRight); g.setColour (farbe::licht.withAlpha (0.12f)); g.fillRect (maus.x, f.getY(), 1.0f, f.getHeight()); }
    }
    void mouseMove (const juce::MouseEvent& e) override { maus = feld().contains (e.position) ? e.position : juce::Point<float>(); setMouseCursor (treffer (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); }
    void mouseExit (const juce::MouseEvent&) override { maus = {}; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        griff = treffer (e.position); if (griff < 0) return; pr.gewaehlt = griff; if (beiWahl) beiWahl(); if (e.mods.isPopupMenu()) { menue (griff); griff = -1; return; }
        const auto k = pr.hole (griff); startY = hatGain (k.typ) ? (float) k.gain : (float) std::log2 (k.q); for (auto* id : { "fr", "gn", "gu" }) par (id, griff).beginChangeGesture(); zieht = true;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (griff < 0 || ! zieht) return; maus = e.position; const auto k = pr.hole (griff); const float fein = e.mods.isShiftDown() ? 0.2f : 1.0f; setze ("fr", griff, (float) H (juce::jlimit (feld().getX(), feld().getRight(), e.position.x))); if (hatGain (k.typ)) setze ("gn", griff, juce::jlimit (-24.0f, 24.0f, startY - fein * (float) e.getDistanceFromDragStartY() * 2 * umfang() / feld().getHeight())); else setze ("gu", griff, juce::jlimit (0.1f, 40.0f, std::exp2 (startY - (float) e.getDistanceFromDragStartY() * 0.02f)));
    }
    void mouseUp (const juce::MouseEvent&) override { if (zieht && griff >= 0) for (auto* id : { "fr", "gn", "gu" }) par (id, griff).endChangeGesture(); zieht = false; griff = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (const int t = treffer (e.position); t >= 0) { if (zieht) { mouseUp (e); } setze ("gn", t, 0); return; } const double hz = H (e.position.x); int frei = -1; double d = 99; for (int i = 0; i < baender; ++i) if (! pr.hole (i).an) { const double q = std::abs (std::log2 (pr.hole (i).hz / hz)); if (q < d) { d = q; frei = i; } } if (frei < 0) return;
        pr.undo.beginNewTransaction(); const float db = juce::jlimit (-24.0f, 24.0f, (feld().getCentreY() - e.position.y) / (feld().getHeight() / 2) * umfang()); setze ("typ", frei, hz < 26 ? tiefSchnitt : hz > 17000 ? hochSchnitt : glocke); setze ("ka", frei, 0); setze ("gu", frei, 1); setze ("fr", frei, (float) hz); setze ("gn", frei, db); setze ("an", frei, 1); pr.gewaehlt = frei; if (beiWahl) beiWahl();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { int t = treffer (e.position); if (t < 0) t = pr.gewaehlt; if (! pr.hole (t).an) return; setze ("gu", t, juce::jlimit (0.1f, 40.0f, (float) pr.hole (t).q * std::exp2 (w.deltaY * 1.4f))); }
    void setze (const char* id, int b, float v) { auto& p = par (id, b); p.setValueNotifyingHost (p.convertTo0to1 (v)); }

private:
    static constexpr int ordnung = 13, groesse = 1 << ordnung, spalten = 480;
    juce::RangedAudioParameter& par (const char* id, int b) { return *pr.zustand.getParameter (String (id) + String (b + 1)); }
    int wahl (const char* id) const { return juce::roundToInt (pr.zustand.getRawParameterValue (id)->load()); }
    float umfang() const { const float u[] = { 6, 12, 24 }; return u[juce::jlimit (0, 2, wahl ("umfang"))] * 1.08f; }
    Rectangle<float> feld() const { return getLocalBounds().toFloat().reduced (10, 8).withTrimmedBottom (13).withTrimmedRight (24); }
    float X (double hz) const { const auto f = feld(); return f.getX() + f.getWidth() * (float) (std::log (hz / 18.0) / std::log (22000.0 / 18.0)); }
    double H (float x) const { const auto f = feld(); return 18.0 * std::pow (22000.0 / 18.0, (x - f.getX()) / f.getWidth()); }
    float Y (float db) const { const auto f = feld(); return f.getCentreY() - juce::jlimit (-3.0f, 3.0f, db / umfang()) * f.getHeight() / 2; }
    float S (float db) const { const auto f = feld(); return f.getBottom() - f.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 84.0f) / 84.0f); }
    juce::Point<float> ort (int i) const { const auto k = pr.hole (i); return { X (juce::jlimit (18.0, 22000.0, k.hz)), hatGain (k.typ) ? juce::jlimit (feld().getY() + 8, feld().getBottom() - 8, Y ((float) k.gain)) : Y (0) }; }
    int treffer (juce::Point<float> p) const { int b = -1; float d = 14; for (int i = 0; i < baender; ++i) if (pr.hole (i).an) if (const float q = ort (i).getDistanceFrom (p); q < d) { d = q; b = i; } return b; }
    void rechne (const mr::ScopeRing<Paar, 15>& ring, std::vector<float>& k, std::vector<float>& h)
    {
        ring.latest (puffer.data(), groesse); for (int i = 0; i < groesse; ++i) sp[(size_t) i] = { puffer[(size_t) i].l * fenster[(size_t) i], puffer[(size_t) i].r * fenster[(size_t) i] }; fft.forward (sp.data()); if (k.empty()) k.assign ((size_t) spalten, -140.0f); if (h.empty()) h = k; const double fs = pr.rate.load(), breite = fs / groesse; const double n[] = { 0, 3, 4.5 }; const double kipp = n[juce::jlimit (0, 2, wahl ("neigung"))];
        // Links steckt im Real-, rechts im Imaginärteil: beide Leistungen zusammen, Vollaussteuerung = 0 dB
        auto leistung = [&] (int i) { const auto a = sp[(size_t) i], b = std::conj (sp[(size_t) (groesse - i)]); const double s = 4.0 / groesse; return 0.5 * (std::norm (std::complex<double> (a + b) * 0.5 * s) + std::norm (std::complex<double> (a - b) * 0.5 * s)); };
        std::vector<double>& q = lw; q.resize ((size_t) groesse / 2); for (int i = 1; i < groesse / 2; ++i) q[(size_t) i] = leistung (i);
        for (int c = 0; c < spalten; ++c)
        {
            const double f0 = 18.0 * std::pow (22000.0 / 18.0, (c - 0.6) / (spalten - 1)), f1 = 18.0 * std::pow (22000.0 / 18.0, (c + 0.6) / (spalten - 1)), a = f0 / breite, b = f1 / breite; double v = 0; if (b >= groesse / 2 - 2) v = 1e-14; else if (b - a < 1.5) { const double m = 0.5 * (a + b); const int i = juce::jlimit (1, groesse / 2 - 3, (int) m); const double t = m - i; v = std::exp ((1 - t) * std::log (q[(size_t) i] + 1e-16) + t * std::log (q[(size_t) i + 1] + 1e-16)); } else for (int i = (int) a; i <= (int) b; ++i) v = juce::jmax (v, q[(size_t) juce::jmax (1, i)]);
            const float db = (float) (10 * std::log10 (v + 1e-14) + kipp * std::log2 (0.5 * (f0 + f1) / 1000.0)); auto& z = k[(size_t) c]; z = db > z ? z + (db - z) * 0.65f : juce::jmax (db, z - 1.1f); h[(size_t) c] = juce::jmax (h[(size_t) c], z);
        }
    }
    void menue (int i)
    {
        juce::PopupMenu m, t, s, k; const auto e = pr.hole (i); auto fuell = [&] (juce::PopupMenu& x, const char* id, int basis, int jetzt) { const auto v = par (id, i).getAllValueStrings(); for (int q = 0; q < v.size(); ++q) x.addItem (basis + q, v[q], true, q == jetzt); }; fuell (t, "typ", 100, e.typ); fuell (s, "st", 200, e.stufe); fuell (k, "ka", 300, e.kanal); m.addSectionHeader ("Band " + String (i + 1)); m.addSubMenu ("Bauart", t); m.addSubMenu ("Steilheit", s, istSchnitt (e.typ)); m.addSubMenu ("Kanal", k); m.addSeparator(); m.addItem (1, T ("Gain auf 0 dB")); m.addItem (2, T ("Band entfernen")); m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<FilterGlas> (this), i] (int r) { if (safe == nullptr || r == 0) return; if (r == 1) safe->setze ("gn", i, 0); else if (r == 2) safe->setze ("an", i, 0); else if (r < 200) safe->setze ("typ", i, (float) (r - 100)); else if (r < 300) safe->setze ("st", i, (float) (r - 200)); else safe->setze ("ka", i, (float) (r - 300)); });
    }
    Prozessor& pr; Ohr& ohr; Colour hell; mr::Fft<float> fft; std::vector<float> fenster, kurveV, kurveN, haltV, haltN; std::vector<Paar> puffer; std::vector<std::complex<float>> sp; std::vector<double> lw; juce::Point<float> maus; int griff = -1; float startY = 0; bool zieht = false, hielt = false;
};

/** Grundton: Note groß, darunter die Abweichung in Cent. */
class TonGlas : public Anzeige
{
public:
    TonGlas (Ohr& o, Colour a) : Anzeige (15), ohr (o), hell (leucht (a).withMultipliedSaturation (0.75f)) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); auto f = r.reduced (12, 9); const auto t = ohr.ton.result(); const bool ok = t.valid && t.confidence > 0.3; g.setColour (ok ? farbe::licht : farbe::lichtLeise.withAlpha (0.5f)); g.setFont (schrift (50, zifferFett)); g.drawFittedText (ok ? T (mr::noteName (t.note)) + String (t.note / 12 - 2) : T ("−"), f.removeFromTop (52).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        g.setFont (schrift (13, ziffer)); g.setColour (farbe::lichtLeise); g.drawText (ok ? String (t.hz, 2) + " Hz" : T ("hört zu"), f.removeFromTop (18), juce::Justification::centred); f.removeFromTop (6); auto s = f.removeFromTop (22); const float m = s.getCentreX(), b = s.getWidth() / 2 - 4; for (int i = -5; i <= 5; ++i) { g.setColour (i == 0 ? farbe::licht : farbe::rasterHell.brighter (0.2f)); g.fillRect (m + b * (float) i / 5 - 0.5f, s.getY() + (i % 5 == 0 ? 0.0f : 6.0f), 1.0f, i % 5 == 0 ? 22.0f : 10.0f); }
        if (ok) { zeiger += ((float) t.cents - zeiger) * 0.3f; g.setColour (std::abs (zeiger) < 6 ? hell : farbe::warnung.brighter (0.2f)); g.fillRoundedRectangle (m + b * juce::jlimit (-1.0f, 1.0f, zeiger / 50) - 2, s.getY() - 1, 4, 24, 2); } g.setFont (schrift (13, ziffer)); g.setColour (farbe::licht); g.drawText (ok ? (t.cents >= 0 ? "+" : "") + String (juce::roundToInt (t.cents)) + " Cent" : String(), f.removeFromTop (20), juce::Justification::centred); g.setColour (farbe::lichtLeise); g.setFont (schrift (12, mittel)); if (ok) g.drawText (T ("Sicherheit ") + String (juce::roundToInt (t.confidence * 100)) + " %", f.removeFromTop (16), juce::Justification::centred);
    }
private:
    Ohr& ohr; Colour hell; float zeiger = 0;
};

/** Aktueller Akkord, Tonklassen und Verlauf. */
class AkkordGlas : public Anzeige
{
public:
    AkkordGlas (Ohr& o, Colour a) : Anzeige (15), ohr (o), hell (leucht (a).withMultipliedSaturation (0.75f)) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); auto f = r.reduced (12, 9); const auto& c = ohr.akkord.chord(); g.setColour (c.valid ? farbe::licht : farbe::lichtLeise.withAlpha (0.5f)); g.setFont (schrift (38, zifferFett)); g.drawFittedText (c.valid ? T (c.name().c_str()) : T ("−"), f.removeFromTop (46).toNearestInt(), juce::Justification::centred, 1, 0.5f); auto k = f.removeFromTop (44); const float w = k.getWidth() / 12;
        for (int i = 0; i < 12; ++i) { const auto s = Rectangle<float> (k.getX() + w * (float) i, k.getY(), w, 30).reduced (1.5f, 0); g.setColour (farbe::raster); g.fillRect (s); g.setColour (hell); g.fillRect (s.withTop (s.getBottom() - s.getHeight() * juce::jlimit (0.0f, 1.0f, c.chroma[(size_t) i]))); g.setColour (farbe::lichtLeise); g.setFont (schrift (9.5f, mittel)); g.drawText (T (mr::noteName (i)), Rectangle<float> (s.getX() - 3, s.getBottom() + 1, s.getWidth() + 6, 11), juce::Justification::centred); }
        f.removeFromTop (6); const auto& h = ohr.akkord.progression(); const int n = juce::jmin (8, (int) h.size()); for (int i = 0; i < n; ++i) { const auto& x = h[h.size() - (size_t) n + (size_t) i]; const auto z = Rectangle<float> (f.getX() + f.getWidth() / 4 * (float) (i % 4), f.getY() + 22 * (float) (i / 4), f.getWidth() / 4, 20).reduced (1.5f, 1); g.setColour (i == n - 1 ? hell.withAlpha (0.35f) : farbe::raster); g.fillRoundedRectangle (z, 2); g.setColour (farbe::licht); g.setFont (schrift (12, halbfett)); g.drawFittedText (T (x.name().c_str()), z.toNearestInt(), juce::Justification::centred, 1, 0.6f); }
    }
private:
    Ohr& ohr; Colour hell;
};

/** Acht Reiter, Punkt zeigt an ob das Band arbeitet. */
class Reiter : public Anzeige
{
public:
    Reiter (Prozessor& q, Colour a) : Anzeige (10), pr (q), akz (a) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void()> beiWahl;
    void paint (Graphics& g) override { g.setColour (farbe::schwarz); g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.5f); const float w = (float) getWidth() / baender; for (int i = 0; i < baender; ++i) { const auto k = Rectangle<float> (w * (float) i, 0, w, (float) getHeight()).reduced (1.5f); const bool s = i == pr.gewaehlt, an = pr.hole (i).an; if (s) g.setColour (akz); else g.setGradientFill (juce::ColourGradient (Colour (0xff3f464a), 0, 0, Colour (0xff30363a), 0, k.getBottom(), false)); g.fillRoundedRectangle (k, 2.5f); g.setColour (an ? (s ? juce::Colours::white : leucht (akz).withMultipliedSaturation (0.75f)) : juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (k.getX() + 8, k.getCentreY() - 3, 6, 6); g.setColour (s ? farbe::auf (akz) : farbe::licht.withAlpha (an ? 1.0f : 0.55f)); g.setFont (schrift (17, fett)); g.drawText (String (i + 1), k.withTrimmedLeft (8), juce::Justification::centred); } }
    void mouseDown (const juce::MouseEvent& e) override { pr.gewaehlt = juce::jlimit (0, baender - 1, e.x * baender / juce::jmax (1, getWidth())); if (beiWahl) beiWahl(); repaint(); }
private:
    Prozessor& pr; Colour akz;
};

class Fenster : public Gehaeuse, private juce::Timer
{
public:
    static constexpr juce::uint32 signal = 0xff005387;
    explicit Fenster (Prozessor& q) : Gehaeuse (q, "EQ mit Grundton und Akkorden", Colour (signal), 1000, 640), pr (q), ohr (q), glas (q, ohr, akzent), ton (ohr, akzent), akkord (ohr, akzent), reiter (q, akzent), spektrum (q.zustand, "spektrum", T ("Spektrum")), neigung (q.zustand, "neigung", T ("Neigung"), T ("4,5 dB/Okt lässt dichten Techno waagerecht aussehen")), umfang (q.zustand, "umfang", T ("Umfang")), halten (q.zustand, "halten", T ("Spitzen"), akzent, T ("Hält die höchsten Werte des Spektrums fest")), umgehen (q.zustand, "umgehen", T ("Umgehen"), akzent, T ("Original hören")),
        aus (q.zustand, "ausgang", T ("Ausgang"), T ("Pegel nach allen Bändern")), neu (T ("Neu hören"), T ("Grundton und Akkorde vergessen und von vorn beginnen")), aufTon (T ("Auf Grundton"), T ("Setzt das gewählte Band auf den erkannten Grundton oder die nächstgelegene Oktave davon")), horchen (T ("Band hören"), T ("Hört nur diesen Frequenzbereich ab"))
    {
        for (auto* c : std::initializer_list<juce::Component*> { &glas, &ton, &akkord, &reiter, &spektrum, &neigung, &umfang, &halten, &umgehen, &aus, &neu, &aufTon, &horchen }) blatt.addAndMakeVisible (c);
        glas.setBounds (22, 62, 956, 358); reiter.setBounds (22, 430, 440, 28); ton.setBounds (646, 448, 142, 164); akkord.setBounds (812, 448, 156, 140); neu.setBounds (812, 592, 156, 20);
        spektrum.setBounds (490, 446, 124, 38); neigung.setBounds (490, 488, 124, 38); umfang.setBounds (490, 530, 60, 38); aus.setBounds (556, 530, 58, 78); halten.setBounds (490, 572, 60, 20); umgehen.setBounds (490, 595, 60, 20); aufTon.setBounds (350, 560, 98, 24); horchen.setBounds (350, 588, 98, 24);
        reiter.beiWahl = [this] { bauBand(); }; glas.beiWahl = [this] { bauBand(); }; neu.klick = [this] { ohr.neu(); }; horchen.klick = [this] { pr.horch = pr.horch.load() == pr.gewaehlt ? -1 : pr.gewaehlt; }; aufTon.klick = [this] { const auto t = ohr.ton.result(); if (! t.valid) return; const double jetzt = pr.hole (pr.gewaehlt).hz; double f = t.hz; while (f * 1.4142 < jetzt) f *= 2; pr.undo.beginNewTransaction(); glas.setze ("fr", pr.gewaehlt, (float) f); };
        bauBand(); startTimerHz (30); fertig();
    }
    ~Fenster() override { pr.horch = -1; }
    void zeichne (Graphics& g) override { zeichneFeld (g, { 22, 474, 440, 148 }, "BAND " + String (gebaut + 1)); zeichneFeld (g, { 476, 434, 150, 188 }, T ("ANZEIGE")); zeichneFeld (g, { 638, 434, 158, 188 }, T ("GRUNDTON")); zeichneFeld (g, { 804, 434, 174, 188 }, T ("AKKORDE")); }
    void presetGewechselt() override { for (int i = 0; i < baender; ++i) if (pr.hole (i).an) { pr.gewaehlt = i; break; } bauBand(); }
private:
    void bauBand()
    {
        const int i = pr.gewaehlt; const String s (i + 1); gebaut = i; bezug = pr.zustand.getParameter ("typ" + s); teile.clear(); if (pr.horch.load() >= 0) pr.horch = i; auto rein = [this] (std::unique_ptr<juce::Component> c, Rectangle<int> r) { c->setBounds (r); blatt.addAndMakeVisible (*c); c->sendLookAndFeelChange(); teile.push_back (std::move (c)); return teile.back().get(); };
        rein (std::make_unique<Taster> (pr.zustand, "an" + s, T ("An"), akzent), { 34, 492, 50, 24 }); auto typ = std::make_unique<Liste> (pr.zustand, "typ" + s); typ->beiWechsel = [this] (int) { sichtbar(); }; rein (std::move (typ), { 90, 492, 116, 24 }); rein (std::make_unique<Liste> (pr.zustand, "ka" + s, String(), T ("Auf welchen Kanal das Band wirkt")), { 212, 492, 90, 24 }); steil = rein (std::make_unique<Liste> (pr.zustand, "st" + s, String(), T ("Steilheit der Schnittfilter")), { 308, 492, 140, 24 });
        rein (std::make_unique<Regler> (pr.zustand, "fr" + s, T ("Frequenz"), T ("Mitte oder Eckfrequenz des Bandes")), { 40, 522, 90, 94 }); gain = rein (std::make_unique<Regler> (pr.zustand, "gn" + s, T ("Gain")), { 138, 522, 90, 94 }); rein (std::make_unique<Regler> (pr.zustand, "gu" + s, T ("Güte"), T ("Höher heißt schmaler. Bei Schnittfiltern die Resonanz an der Kante."), 0.0f), { 236, 522, 90, 94 }); sichtbar(); blatt.repaint(); reiter.repaint();
    }
    void sichtbar() { if (steil == nullptr || gain == nullptr) return; const int t = pr.hole (gebaut).typ; steil->setEnabled (istSchnitt (t)); gain->setEnabled (hatGain (t)); steil->repaint(); }
    void timerCallback() override { ohr.hoere(); horchen.setzeAktiv (pr.horch.load() >= 0, akzent); if (gebaut != pr.gewaehlt) bauBand(); }
    Prozessor& pr; Ohr ohr; FilterGlas glas; TonGlas ton; AkkordGlas akkord; Reiter reiter; Liste spektrum, neigung, umfang; Taster halten, umgehen; Regler aus; Knopf neu, aufTon, horchen; std::vector<std::unique_ptr<juce::Component>> teile; juce::Component *steil = nullptr, *gain = nullptr; int gebaut = -1; juce::RangedAudioParameter* bezug = nullptr;
};
inline juce::AudioProcessorEditor* Prozessor::createEditor() { return new Fenster (*this); }
} // namespace lot
