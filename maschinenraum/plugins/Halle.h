// HALLE: Rave-Instrument. 64 Klänge auf einer Wand, vier Makros, Akkordspeicher, 12-Bit-Wandler.
#pragma once
#include "Klangwerk.h"

namespace halle
{
using namespace ui;
namespace sy = mr::sy;

class Prozessor : public klangwerk::Prozessor
{
public:
    Prozessor() : klangwerk::Prozessor ("HALLE", 'h') { waehleWerk (0); undo.clearUndoHistory(); }
    juce::AudioProcessorEditor* createEditor() override;
};

/** Alle Klänge auf einen Blick, nach Art sortiert. Klick lädt und spielt an. */
class Klangwand : public Anzeige
{
public:
    Klangwand (Prozessor& q, Colour a) : Anzeige (12), pr (q), akz (a), hell (leucht (a).withMultipliedSaturation (0.8f))
    {
        String gruppe; std::vector<Zeile> z; for (int i = 0; i < q.werkZahl(); ++i) { if (q.werkGruppe (i) != gruppe) { gruppe = q.werkGruppe (i); z.push_back ({ gruppe, -1 }); } z.push_back ({ q.werkName (i), i }); }
        // Spalten füllen, Überschriften nie allein ans Spaltenende setzen
        const int reihen = ((int) z.size() + spalten - 1) / spalten + 1; int s = 0, r = 0; for (size_t k = 0; k < z.size(); ++k) { if (r >= reihen || (z[k].klang < 0 && r >= reihen - 1)) { ++s; r = 0; } z[k].spalte = juce::jmin (s, spalten - 1); z[k].reihe = r++; hoechste = juce::jmax (hoechste, r); } zeilen = z; setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    bool anspielen = true;
    void auffrischen() override { const int w = pr.werkIndex(); if (w != wahl) { wahl = w; repaint(); } if (klingt >= 0 && juce::Time::getMillisecondCounter() > ende) stumm(); }
    ~Klangwand() override { stumm(); }
    void paint (Graphics& g) override
    {
        zeichneGlas (g, getLocalBounds().toFloat());
        for (auto& z : zeilen)
        {
            const auto r = feld (z); if (z.klang < 0) { g.setColour (hell); g.setFont (schrift (13, fett).withExtraKerningFactor (0.08f)); g.drawText (gross (z.text), r.withTrimmedLeft (7), juce::Justification::centredLeft); g.setColour (hell.withAlpha (0.35f)); g.fillRect (r.getX() + 7, r.getBottom() - 1.0f, r.getWidth() - 14, 1.0f); continue; }
            const bool a = z.klang == wahl; if (a) { g.setColour (akz); g.fillRoundedRectangle (r.reduced (2, 0.5f), 2.5f); } else if (z.klang == ueber) { g.setColour (farbe::rasterHell); g.fillRoundedRectangle (r.reduced (2, 0.5f), 2.5f); }
            g.setColour (a ? juce::Colours::white : farbe::licht.withAlpha (0.88f)); g.setFont (schrift (15.5f, a ? fett : mittel)); g.drawFittedText (z.text, r.toNearestInt().reduced (8, 0), juce::Justification::centredLeft, 1, 0.8f);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int k = bei (e.position); if (k != ueber) { ueber = k; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { ueber = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int k = bei (e.position); if (k < 0) return; stumm(); pr.waehleWerk (k); wahl = k; repaint(); if (! anspielen || pr.laeuft.load()) return; const auto gr = pr.werkGruppe (k); const int t = gr == "Bass" ? 41 : gr == T ("Fläche") ? 53 : 60; pr.tasten.noteOn (1, t, 0.85f); klingt = t; ende = juce::Time::getMillisecondCounter() + (gr == T ("Fläche") ? 1400u : 420u);
    }
private:
    static constexpr int spalten = 4; struct Zeile { String text; int klang = -1, spalte = 0, reihe = 0; };
    Rectangle<float> feld (const Zeile& z) const { const auto r = getLocalBounds().toFloat().reduced (8, 7); const float w = r.getWidth() / spalten, h = r.getHeight() / (float) hoechste; return { r.getX() + w * (float) z.spalte, r.getY() + h * (float) z.reihe, w, h }; }
    int bei (juce::Point<float> p) const { for (auto& z : zeilen) if (z.klang >= 0 && feld (z).contains (p)) return z.klang; return -1; }
    void stumm() { if (klingt >= 0) pr.tasten.noteOff (1, klingt, 0); klingt = -1; }
    Prozessor& pr; Colour akz, hell; std::vector<Zeile> zeilen; int hoechste = 1, wahl = -2, ueber = -1, klingt = -1; juce::uint32 ende = 0;
};

class Fenster : public Gehaeuse
{
public:
    static constexpr juce::uint32 signal = 0xffbc4077;
    explicit Fenster (Prozessor& q) : Gehaeuse (q, "Rave aus dem Schaltschrank", Colour (signal), 1000, 640), pr (q), wand (q, akzent), klaviatur (q.tasten, akzent, 36, 96), probe (T ("Anspielen"), T ("Spielt jeden angeklickten Klang kurz an, solange Live steht"))
    {
        for (auto* c : std::initializer_list<juce::Component*> { &wand, &klaviatur, &probe }) blatt.addAndMakeVisible (c); wand.setBounds (22, 62, 620, 372); klaviatur.setBounds (22, 562, 956, 62); probe.setBounds (882, 246, 84, 22); probe.klick = [this] { wand.anspielen = ! wand.anspielen; probe.setzeAktiv (wand.anspielen, akzent); }; probe.setzeAktiv (true, akzent);
        for (int i = 0; i < 4; ++i) makros[(size_t) i] = regler (sy::macro (i), "", "Frei belegtes Makro dieses Klangs", { 668 + i * 76, 72, 72, 92 });
        liste (sy::glob (sy::gChord), "Akkord", { 670, 192, 100, 38 }); liste (sy::glob (sy::gVoices), "Spielweise", { 670, 232, 100, 38 }); regler (sy::glob (sy::gTranspose), "Transp.", "Transponiert in Halbtönen", { 774, 194, 52, 74 }); regler (sy::glob (sy::gGlide), "Glide", "Gleitzeit zwischen den Tönen", { 828, 194, 52, 74 });
        const std::tuple<int, const char*, const char*> k[] { { sy::flt (0, sy::fCut), "Filter", "Eckfrequenz des Filters" }, { sy::flt (0, sy::fRes), "Resonanz", "Betont die Eckfrequenz" }, { sy::flt (0, sy::fEnv), "Hülle", "Wie weit die zweite Hüllkurve das Filter öffnet" }, { sy::flt (0, sy::fDrive), "Druck", "Übersteuert den Filtereingang" }, { sy::env (0, sy::eAtt), "Attack", "" }, { sy::env (0, sy::eDec), "Decay", "" }, { sy::env (0, sy::eSus), "Sustain", "" }, { sy::env (0, sy::eRel), "Release", "" } };
        for (int i = 0; i < 8; ++i) regler (std::get<0> (k[i]), std::get<1> (k[i]), std::get<2> (k[i]), { 668 + (i % 4) * 76, 294 + (i / 4) * 68, 72, 66 });

        effekt (22, 178, "WANDLER", sy::xGritOn, { { sy::xGritRate, "Rate" }, { sy::xGritBits, "Bits" }, { sy::xGritMix, "Anteil" } }); effekt (208, 178, "CHORUS", sy::xChoOn, { { sy::xChoRate, "Tempo" }, { sy::xChoDepth, "Tiefe" }, { sy::xChoMix, "Anteil" } }); effekt (394, 178, "ECHO", sy::xEchoOn, { { sy::xEchoFb, "Rückweg" }, { sy::xEchoTone, "Klang" }, { sy::xEchoMix, "Anteil" } }); effekt (580, 178, "HALL", sy::xHallOn, { { sy::xHallDecay, "Zeit" }, { sy::xHallSize, "Größe" }, { sy::xHallMix, "Anteil" } });
        liste (sy::fx (sy::xEchoDiv), "", { 482, 455, 82, 20 }); felder.push_back ({ { 766, 446, 212, 106 }, "AUSGANG" }); regler (sy::fx (sy::xWidthAmt), "Breite", "Breite der Seiten, Bass bleibt mono", { 774, 476, 64, 72 }); regler (sy::glob (sy::gDrift), "Toleranz", "Kleine Abweichungen wie bei alten Bauteilen", { 840, 476, 64, 72 }); regler (sy::glob (sy::gVolume), "Pegel", "", { 906, 476, 64, 72 });
        namen(); fertig();
    }
    void zeichne (Graphics& g) override { zeichneFeld (g, { 658, 62, 320, 106 }, "MAKROS"); zeichneFeld (g, { 658, 180, 320, 94 }, "SPIELEN"); zeichneFeld (g, { 658, 286, 320, 148 }, "FORMEN"); for (auto& f : felder) zeichneFeld (g, f.first, T (f.second)); }
    void presetGewechselt() override { namen(); }
private:
    Regler* regler (int i, const char* n, const char* h, Rectangle<int> r) { auto x = std::make_unique<Regler> (pr.zustand, klangwerk::Prozessor::id (i), T (n), T (h)); x->setBounds (r); blatt.addAndMakeVisible (*x); auto* z = x.get(); teile.push_back (std::move (x)); return z; }
    void liste (int i, const char* n, Rectangle<int> r) { auto x = std::make_unique<Liste> (pr.zustand, klangwerk::Prozessor::id (i), T (n)); x->setBounds (r); blatt.addAndMakeVisible (*x); teile.push_back (std::move (x)); }
    void effekt (int x, int w, const char* n, int an, std::initializer_list<std::pair<int, const char*>> k) { felder.push_back ({ Rectangle<float> ((float) x, 446, (float) w, 106), n }); auto t = std::make_unique<Taster> (pr.zustand, klangwerk::Prozessor::id (sy::fx (an)), "An", akzent); t->setBounds (x + 10, 456, 44, 18); blatt.addAndMakeVisible (*t); teile.push_back (std::move (t)); int i = 0; for (auto& q : k) regler (sy::fx (q.first), q.second, "", { x + 7 + i++ * 55, 476, 54, 72 }); }
    void namen() { for (int i = 0; i < 4; ++i) { const auto n = pr.makroNamen[(size_t) i].text(); makros[(size_t) i]->setzeName (n.isEmpty() ? "Makro " + String (i + 1) : n); } }
    Prozessor& pr; Klangwand wand; klangwerk::Klaviatur klaviatur; Knopf probe; std::array<Regler*, 4> makros {}; std::vector<std::pair<Rectangle<float>, const char*>> felder; std::vector<std::unique_ptr<juce::Component>> teile;
};
inline juce::AudioProcessorEditor* Prozessor::createEditor() { return new Fenster (*this); }
} // namespace halle
