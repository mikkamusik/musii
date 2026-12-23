// STROM: Synth mit drei Oszillatoren, zwei Filtern, sechzehn Kabeln und zehn Effekten in freier Reihenfolge
#pragma once
#include "Klangwerk.h"

namespace strom
{
using namespace ui;
namespace sy = mr::sy;
using klangwerk::Kurve;

class Prozessor : public klangwerk::Prozessor
{
public:
    Prozessor() : klangwerk::Prozessor ("STROM", 's') { waehleWerk (0); undo.clearUndoHistory(); }
    juce::AudioProcessorEditor* createEditor() override;
};

/** Hüllen gelb, LFOs blau, Makros grün, alles vom Spieler orange. */
inline Colour quellenFarbe (int s) { return Colour (s < sy::sLfo1 ? 0xfff0ca00 : s < sy::sMacro1 ? 0xff2f8fd8 : s < sy::sVel ? 0xff35b475 : 0xffe8641c); }
inline String quellenName (Prozessor& pr, int s) { if (s >= sy::sMacro1 && s < sy::sVel) if (const auto n = pr.makroNamen[(size_t) (s - sy::sMacro1)].text(); n.isNotEmpty()) return n; return T (sy::sourceNames()[(size_t) s]); }

/** Menü mit allen Zielen, die sich bewegen lassen. Punkt n steht für Parameter n - 2, Punkt 1 für "kein Ziel". */
inline juce::PopupMenu zielMenue (int jetzt)
{
    const std::tuple<const char*, int, int> gruppen[] { { "Osz 1", sy::osc (0, 0), sy::osc (1, 0) }, { "Osz 2", sy::osc (1, 0), sy::osc (2, 0) }, { "Osz 3", sy::osc (2, 0), sy::fltBase }, { "Filter 1", sy::flt (0, 0), sy::flt (1, 0) }, { "Filter 2", sy::flt (1, 0), sy::envBase },
        { "Hüllen", sy::envBase, sy::lfoBase }, { "LFOs", sy::lfoBase, sy::macroBase }, { "Makros", sy::macroBase, sy::slotBase }, { "Spiel", sy::globBase, sy::fxBase }, { "Effekte", sy::fxBase, sy::total } };
    juce::PopupMenu m; m.addItem (1, T ("Kein Ziel"), true, jetzt < 0); m.addSeparator();
    for (auto& [n, a, b] : gruppen) { juce::PopupMenu u; for (int i = a; i < b; ++i) if (sy::defs()[(size_t) i].modulatable()) u.addItem (i + 2, Prozessor::nameVon (i), true, i == jetzt); m.addSubMenu (T (n), u, true, juce::Image(), jetzt >= a && jetzt < b); }
    return m;
}

//==============================================================================
/** Quelle als Stecker: auf einen Regler ziehen verbindet die beiden, Klick wählt sie aus. */
class Stecker : public juce::Component, public juce::SettableTooltipClient
{
public:
    Stecker (Prozessor& q, int s) : pr (q), quelle (s) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setTooltip (T (s >= sy::sMacro1 && s < sy::sVel ? "Auf einen Regler ziehen, um ihn zu bewegen. Doppelklick benennt das Makro." : "Auf einen Regler ziehen, um ihn zu bewegen")); }
    std::function<void()> klick, doppelklick; bool gewaehlt = false;
    void takt() { const float w = juce::jlimit (0.0f, 1.0f, std::abs (pr.engine.displaySource (quelle))); const auto n = quellenName (pr, quelle); if (std::abs (w - wert) > 0.01f || n != name) { wert = w; name = n; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f), k = r.reduced (1.5f); const auto c = quellenFarbe (quelle); g.setColour (farbe::schwarz); g.fillRoundedRectangle (r, 3);
        if (gewaehlt) g.setColour (farbe::glas); else g.setGradientFill (juce::ColourGradient (Colour (isMouseOver() ? 0xff4c5458 : 0xff434a4e), 0, k.getY(), Colour (0xff32383b), 0, k.getBottom(), false)); g.fillRoundedRectangle (k, 2.5f);
        const auto b = Rectangle<float> (k.getX() + 4, k.getCentreY() - 4.5f, 9, 9); g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillEllipse (b); g.setColour (c); g.drawEllipse (b.reduced (0.8f), 1.6f); g.setColour (c.withAlpha (wert)); g.fillEllipse (b.reduced (2.2f));
        g.setColour (farbe::licht.withAlpha (gewaehlt ? 1.0f : 0.85f)); g.setFont (schrift (juce::jmin (14.0f, r.getHeight() * 0.72f), halbfett)); g.drawFittedText (name, k.withTrimmedLeft (15).toNearestInt().reduced (1, 0), juce::Justification::centredLeft, 1, 0.65f);
        if (gewaehlt) { g.setColour (c); g.fillRoundedRectangle (k.withTop (k.getBottom() - 2.0f), 1); }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { if (klick) klick(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (doppelklick) doppelklick(); }
    void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() > 4) if (auto* d = juce::DragAndDropContainer::findParentDragContainerFor (this); d != nullptr && ! d->isDragAndDropActive()) d->startDragging ("quelle:" + String (quelle), this); }
    const int quelle;
private:
    Prozessor& pr; String name; float wert = 0;
};

//==============================================================================
/** Regler mit Kabelring: jeder farbige Bogen zeigt, wie weit eine Quelle ihn bewegt. */
class ModRegler : public Regler, public juce::DragAndDropTarget
{
public:
    ModRegler (Prozessor& q, int i, const String& label, const String& hilfe = {}) : Regler (q.zustand, Prozessor::id (i), label, hilfe), index (i), pr (q), griff (*this) { addChildComponent (griff); dreh.addMouseListener (this, false); }
    ~ModRegler() override { dreh.removeMouseListener (this); }
    std::function<void (const String&)> melden;
    void resized() override { Regler::resized(); const auto k = kreis(); griff.setBounds (Rectangle<float> (12, 12).withCentre ({ juce::jmin ((float) getWidth() - 6.0f, k.getCentreX() + k.getWidth() * 0.42f), k.getY() + 5 }).toNearestInt()); }
    void takt (const std::vector<Prozessor::Kabel>& alle)
    {
        std::vector<Prozessor::Kabel> m; for (auto& k : alle) if (k.ziel == index) m.push_back (k); if (m.empty() && kabel.empty()) return;
        float s = param.getValue(); const float n = s; for (auto& k : m) s += k.betrag * pr.engine.displaySource (k.quelle); s = juce::jlimit (0.0f, 1.0f, s);
        bool neu = m.size() != kabel.size() || std::abs (n - grund) > 1e-4f || std::abs (s - live) > 0.003f; for (size_t i = 0; ! neu && i < m.size(); ++i) neu = m[i].platz != kabel[i].platz || m[i].quelle != kabel[i].quelle || m[i].betrag != kabel[i].betrag;
        if (neu) { kabel = m; grund = n; live = s; if (aktiv >= (int) kabel.size()) aktiv = 0; griff.setVisible (! kabel.empty()); griff.zeige(); repaint(); }
    }
    void paintOverChildren (Graphics& g) override
    {
        const auto k = kreis(); const auto m = k.getCentre(); const float r = k.getWidth() * 0.5f;
        if (ziel) { g.setColour (quellenFarbe (zieht).withAlpha (0.9f)); g.drawEllipse (k.reduced (1), 2.5f); }
        const auto w = dreh.getRotaryParameters(); auto winkel = [&] (float n) { return w.startAngleRadians + juce::jlimit (0.0f, 1.0f, n) * (w.endAngleRadians - w.startAngleRadians); };
        float q = r * 0.97f; for (auto& c : kabel) { juce::Path p; p.addCentredArc (m.x, m.y, q, q, 0, winkel (grund), winkel (grund + c.betrag), true); g.setColour (juce::Colours::black.withAlpha (0.55f)); g.strokePath (p, juce::PathStrokeType (3.4f)); g.setColour (quellenFarbe (c.quelle)); g.strokePath (p, juce::PathStrokeType (2.2f)); q -= 3.0f; if (q < r * 0.7f) break; }
        if (! kabel.empty()) { const float a = winkel (live); const juce::Point<float> p (m.x + std::sin (a) * r * 0.80f, m.y - std::cos (a) * r * 0.80f); g.setColour (farbe::schwarz); g.fillEllipse (p.x - 3, p.y - 3, 6, 6); g.setColour (juce::Colours::white); g.fillEllipse (p.x - 2, p.y - 2, 4, 4); }
    }
    void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == &dreh && e.mods.isPopupMenu()) menue(); }

    bool isInterestedInDragSource (const SourceDetails& d) override { return isEnabled() && d.description.toString().startsWith ("quelle:") && sy::defs()[(size_t) index].modulatable(); }
    void itemDragEnter (const SourceDetails& d) override { ziel = true; zieht = nummer (d); repaint(); }
    void itemDragExit (const SourceDetails&) override { ziel = false; repaint(); }
    void itemDropped (const SourceDetails& d) override { ziel = false; repaint(); verbinde (nummer (d)); }
    const int index;

private:
    struct Griff : juce::Component, juce::SettableTooltipClient
    {
        explicit Griff (ModRegler& r) : m (r) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
        void zeige() { if (m.kabel.empty()) return; const auto& k = m.kabel[(size_t) m.aktiv]; setTooltip (quellenName (m.pr, k.quelle) + ": " + (k.betrag > 0 ? "+" : "") + String (juce::roundToInt (k.betrag * 100)) + T (" %. Ziehen ändert den Betrag, Rechtsklick zeigt alle Kabel.")); repaint(); }
        void paint (Graphics& g) override { if (m.kabel.empty()) return; const auto r = getLocalBounds().toFloat(); g.setColour (farbe::schwarz); g.fillEllipse (r); g.setColour (quellenFarbe (m.kabel[(size_t) m.aktiv].quelle)); g.fillEllipse (r.reduced (1.8f)); if (m.kabel.size() > 1) { g.setColour (farbe::schwarz); g.setFont (schrift (9, fett)); g.drawText (String ((int) m.kabel.size()), getLocalBounds(), juce::Justification::centred); } }
        void mouseDown (const juce::MouseEvent& e) override { if (m.kabel.empty()) return; if (e.mods.isPopupMenu()) { m.menue(); return; } platz = m.kabel[(size_t) m.aktiv].platz; start = m.kabel[(size_t) m.aktiv].betrag; m.pr.undo.beginNewTransaction(); m.pr.P (sy::slot (platz, sy::mAmt)).beginChangeGesture(); }
        void mouseDrag (const juce::MouseEvent& e) override { if (platz >= 0) { float b = juce::jlimit (-1.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 800.0f : 160.0f)); if (std::abs (b) < 0.01f) b = 0; m.pr.setze (sy::slot (platz, sy::mAmt), b); if (m.melden) m.melden (quellenName (m.pr, m.kabel[(size_t) m.aktiv].quelle) + T (" auf ") + Prozessor::nameVon (m.index) + ": " + (b > 0 ? "+" : "") + String (juce::roundToInt (b * 100)) + " %"); } }
        void mouseUp (const juce::MouseEvent& e) override { if (platz >= 0) m.pr.P (sy::slot (platz, sy::mAmt)).endChangeGesture(); platz = -1; if (! e.mouseWasDraggedSinceMouseDown() && m.kabel.size() > 1 && ! e.mods.isPopupMenu()) { m.aktiv = (m.aktiv + 1) % (int) m.kabel.size(); zeige(); } }
        ModRegler& m; int platz = -1; float start = 0;
    };
    static int nummer (const SourceDetails& d) { return d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue(); }
    Rectangle<float> kreis() const { auto r = dreh.getBounds().withTrimmedBottom (13).toFloat(); const float d = juce::jmin (r.getWidth(), r.getHeight()); return r.withSizeKeepingCentre (d, d); }
    void verbinde (int q) { if (! pr.stecke (q, index) && melden) melden (T ("Alle 16 Kabel sind belegt. Unter KABEL lässt sich eines lösen.")); }
    void menue()
    {
        juce::PopupMenu m, v; for (auto& k : kabel) m.addItem (100 + k.platz, quellenName (pr, k.quelle) + " (" + (k.betrag > 0 ? "+" : "") + String (juce::roundToInt (k.betrag * 100)) + T (" %) lösen")); if (! kabel.empty()) m.addSeparator();
        if (sy::defs()[(size_t) index].modulatable()) { for (int i = 1; i < sy::numSources; ++i) v.addItem (200 + i, quellenName (pr, i)); m.addSubMenu (T ("Quelle anschließen"), v); } m.addItem (1, T ("Grundwert"));
        m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMaximumNumColumns (2), [s = juce::Component::SafePointer<ModRegler> (this)] (int r) { if (s == nullptr || r == 0) return; if (r == 1) { s->pr.undo.beginNewTransaction(); s->param.setValueNotifyingHost (s->param.getDefaultValue()); } else if (r >= 200) s->verbinde (r - 200); else s->pr.loese (r - 100); });
    }
    Prozessor& pr; std::vector<Prozessor::Kabel> kabel; float grund = 0, live = 0; int aktiv = 0, zieht = 1; bool ziel = false; Griff griff;
};

//==============================================================================
/** Zeigt, was der Oszillator gerade liest. Ziehen bewegt die Stellung, Audiodateien lassen sich hineinziehen. */
class WellenGlas : public Anzeige, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    WellenGlas (Prozessor& q, int o, Colour a) : pr (q), osc (o), hell (leucht (a).withMultipliedSaturation (0.85f)) { setTooltip (T ("Ziehen bewegt die Stellung. Audiodatei hierher ziehen oder auf LADEN klicken.")); }
    std::function<void (const String&)> melden;
    void auffrischen() override { const std::array<float, 7> s { W (sy::oEngine), W (sy::oSource), pr.live (sy::osc (osc, sy::oPos)), pr.live (sy::osc (osc, sy::oForm)), pr.live (sy::osc (osc, sy::oExtra)), (float) pr.audioStand.load(), ueber ? 1.0f : 0.0f }; bool neu = false; for (size_t i = 0; i < s.size(); ++i) neu |= std::abs (s[i] - stand[i]) > 0.002f; if (neu) { stand = s; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r, 4); const auto f = r.reduced (6, 5); const int bau = (int) stand[0], quelle = juce::jmax (0, (int) stand[1]); const float pos = stand[2], form = stand[3], extra = stand[4]; g.saveState(); g.reduceClipRegion (f.toNearestInt());
        auto linie = [&] (juce::Path& p, Colour c, float d) { g.setColour (c); g.strokePath (p, juce::PathStrokeType (d, juce::PathStrokeType::curved)); };
        if (bau == sy::eTable)
        {
            // Tafel als gestaffelte Schar, die gelesene Welle leuchtet
            const auto t = mr::tables::get (quelle); const float tiefeX = f.getWidth() * 0.20f, tiefeY = f.getHeight() * 0.42f, b = f.getWidth() - tiefeX, h = (f.getHeight() - tiefeY) * 0.5f;
            auto welle = [&] (float q, bool biegen) { juce::Path p; const auto v = t->view (q, 5); const double w = 0.5 + 0.46 * form; for (int i = 0; i <= 110; ++i) { double x = (double) i / 110.0; const float px = f.getX() + tiefeX * (1 - q) + b * (float) x; if (x >= 1) x = 0; if (biegen) x = x < w ? x * 0.5 / w : 0.5 + (x - w) * 0.5 / (1.0 - w); const float y = f.getY() + tiefeY * q + h - mr::WaveTable::read (v, x >= 1 ? 0.0 : x) * h * 0.82f; if (i == 0) p.startNewSubPath (px, y); else p.lineTo (px, y); } return p; };
            for (int i = 0; i < 11; ++i) { const float q = (float) i / 10.0f; auto p = welle (q, false); linie (p, farbe::licht.withAlpha (0.10f + 0.10f * q), 1.0f); } auto p = welle (pos, true); zeichneStrahl (g, p, hell, 1.8f);
        }
        else if (bau == sy::ePartials)
        {
            const auto m = quelle >= (int) mr::spectra::names().size() && pr.modellVon (osc) ? pr.modellVon (osc) : mr::spectra::get (quelle); const int n = juce::jmin (64, m->partials); const double bild = pos * (m->frames - 1); std::array<float, 64> a {}; float top = 1e-6f; const float neig = form < 0.001f ? 0.0f : (form - 0.5f) * 3.0f;
            for (int k = 0; k < n; ++k) { a[(size_t) k] = m->ampAt (bild, k) * std::pow ((float) (k + 1), neig); top = juce::jmax (top, a[(size_t) k]); } const float w = f.getWidth() / 64.0f; for (int k = 0; k < n; ++k) { const float h = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (a[(size_t) k] / top, -54.0f) + 54.0f) / 54.0f) * f.getHeight() * 0.95f; g.setColour (hell.withAlpha (0.45f + 0.55f * h / f.getHeight())); g.fillRect (f.getX() + w * (float) k + 0.5f, f.getBottom() - h, w - 1.0f, h); }
        }
        else if (bau == sy::eString)
        {
            juce::Path p; const int n = (int) f.getWidth(); for (int i = 0; i <= n; ++i) { const float x = (float) i / (float) n; float y = 0, s = 0; for (int k = 1; k <= 7; ++k) { const float a = std::abs (std::sin (0.37f * (float) k)) / (float) k * std::pow (0.25f + 0.75f * pos, (float) (k - 1) * 0.7f); y += a * std::sin (juce::MathConstants<float>::twoPi * 13.0f * x * (float) k * (1 + 0.004f * form * (float) (k * k))) * std::exp (-x * (float) k * (0.6f + 5.0f * extra)); s += a; } y *= std::exp (-x * (1.2f + 6.0f * extra)) / s; const float yy = f.getCentreY() - y * f.getHeight() * 0.62f; if (i == 0) p.startNewSubPath (f.getX(), yy); else p.lineTo (f.getX() + (float) i, yy); } zeichneStrahl (g, p, hell, 1.4f);
        }
        else if (bau == sy::eGrains || bau == sy::eSample)
        {
            const auto eigen = pr.audioVon (osc); const auto a = eigen && (bau == sy::eSample || quelle >= (int) sy::textureNames().size()) ? eigen : mr::textures::get (bau == sy::eSample ? 0 : quelle); const int w = juce::jmax (1, (int) f.getWidth()); if (a.get() != gezeigt || (int) hoch.size() != w) { gezeigt = a.get(); hoch.assign ((size_t) w, 0); const size_t n = a->l.size(); float top = 1e-6f; for (size_t i = 0; i < n; ++i) { auto& z = hoch[juce::jmin ((size_t) w - 1, i * (size_t) w / n)]; z = juce::jmax (z, std::abs (a->l[i])); top = juce::jmax (top, z); } for (auto& z : hoch) z /= top; }
            const float von = pos, bis = bau == sy::eSample ? pos + (1 - pos) * (1 - 0.98f * form) : pos + 0.012f * std::pow (35.0f, form) * (float) (a->rate / (double) a->l.size()); for (int i = 0; i < w; ++i) { const float t = (float) i / (float) w, h = hoch[(size_t) i] * f.getHeight() * 0.9f; g.setColour (t >= von && t <= juce::jmax (bis, von + 2.0f / (float) w) ? hell : farbe::licht.withAlpha (0.28f)); g.fillRect (f.getX() + (float) i, f.getCentreY() - h / 2, 1.0f, juce::jmax (1.0f, h)); }
            g.setColour (farbe::licht); g.fillRect (f.getX() + von * f.getWidth(), f.getY(), 1.0f, f.getHeight()); if (bau == sy::eSample && eigen == nullptr) hinweis (g, f, "Audiodatei hierher ziehen");
        }
        else if (bau == sy::eNoise) { juce::Random z (5); juce::Path p; float v = 0, halt = 0, zaehl = 1; const float c = pos < 0.5f ? std::pow (0.03f, 1 - 2 * pos) : 1.0f, schritt = std::pow (0.05f, form); for (int i = 0; i <= (int) f.getWidth(); ++i) { zaehl += schritt; if (zaehl >= 1) { zaehl -= 1; halt = z.nextFloat() * 2 - 1; } v += (halt - v) * c; const float y = f.getCentreY() - v * f.getHeight() * 0.44f * (pos < 0.5f ? 1 + 2.0f * (0.5f - pos) : 1.0f); if (i == 0) p.startNewSubPath (f.getX(), y); else p.lineTo (f.getX() + (float) i, y); } linie (p, hell, 1.2f); }
        else hinweis (g, f, "Aus");
        g.restoreState();
        if (laedt (bau)) { const auto k = knopf(); g.setColour (farbe::glas.withAlpha (0.85f)); g.fillRoundedRectangle (k, 2); g.setColour (farbe::licht.withAlpha (0.8f)); g.drawRoundedRectangle (k.reduced (0.5f), 2, 1); g.setFont (schrift (11, halbfett)); g.drawText ("LADEN", k, juce::Justification::centred); if (const auto n = pr.audioName (osc); n.isNotEmpty() && (bau == sy::eSample || quelle > 0)) { g.setFont (schrift (11, mittel)); g.setColour (farbe::licht.withAlpha (0.8f)); g.drawFittedText (n, f.withTrimmedRight (50).withHeight (13).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f); } }
        if (ueber) { g.setColour (hell); g.drawRoundedRectangle (r.reduced (1.5f), 4, 2.5f); }
    }
    void mouseDown (const juce::MouseEvent& e) override { if (laedt ((int) stand[0]) && knopf().contains (e.position)) { waehle(); return; } if ((int) stand[0] == sy::eOff) return; zieht = true; auto& p = pr.P (sy::osc (osc, sy::oPos)); start = p.getValue(); pr.undo.beginNewTransaction(); p.beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { if (zieht) pr.P (sy::osc (osc, sy::oPos)).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 220.0f)); }
    void mouseUp (const juce::MouseEvent&) override { if (zieht) pr.P (sy::osc (osc, sy::oPos)).endChangeGesture(); zieht = false; }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1; }
    void fileDragEnter (const juce::StringArray&, int, int) override { ueber = true; } void fileDragExit (const juce::StringArray&) override { ueber = false; }
    void filesDropped (const juce::StringArray& f, int, int) override { ueber = false; lade (juce::File (f[0])); }
private:
    static bool laedt (int b) { return b == sy::ePartials || b == sy::eGrains || b == sy::eSample; }
    Rectangle<float> knopf() const { return { (float) getWidth() - 46.0f, 5.0f, 40.0f, 14.0f }; }
    void hinweis (Graphics& g, Rectangle<float> f, const char* t) { g.setColour (farbe::licht.withAlpha (0.55f)); g.setFont (schrift (14, mittel)); g.drawText (T (t), f, juce::Justification::centred); }
    void lade (const juce::File& f) { String x; pr.undo.beginNewTransaction(); const bool ok = pr.ladeDatei (osc, f, x); if (melden) melden (ok ? f.getFileName() + T (" geladen, Grundton erkannt und gestimmt") : x); }
    void waehle() { frage = std::make_unique<juce::FileChooser> (T ("Audiodatei wählen"), juce::File::getSpecialLocation (juce::File::userMusicDirectory), pr.dateiMuster()); frage->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [s = juce::Component::SafePointer<WellenGlas> (this)] (const juce::FileChooser& c) { if (s != nullptr && c.getResult() != juce::File()) s->lade (c.getResult()); }); }
    float W (int p) const { return pr.W (sy::osc (osc, p)); }
    Prozessor& pr; const int osc; Colour hell; std::array<float, 7> stand { -1, -1, -1, -1, -1, -1, 0 }; const void* gezeigt = nullptr; std::vector<float> hoch; bool ueber = false, zieht = false; float start = 0; std::unique_ptr<juce::FileChooser> frage;
};

//==============================================================================
/** Frequenzgang, gemessen am echten Filter: ein leiser Impuls läuft hindurch und wird zerlegt. */
class FilterGlas : public Anzeige, public juce::SettableTooltipClient
{
public:
    FilterGlas (Prozessor& q, int i, Colour a) : pr (q), nr (i), hell (leucht (a).withMultipliedSaturation (0.85f)), fft (ordnung), d ((size_t) groesse), kurve ((size_t) spalten, 0.0f) { f.prepare (48000); setTooltip (T ("Ziehen: links und rechts die Frequenz, hoch und runter die Resonanz")); }
    void auffrischen() override
    {
        const std::array<float, 4> s { pr.W (sy::flt (nr, sy::fType)), pr.live (sy::flt (nr, sy::fCut)), pr.live (sy::flt (nr, sy::fRes)), pr.live (sy::flt (nr, sy::fMix)) }; bool neu = false; for (size_t i = 0; i < 4; ++i) neu |= std::abs (s[i] - stand[i]) > 0.002f * juce::jmax (1.0f, std::abs (s[i])); if (! neu) return; stand = s;
        f.set ((int) s[0], s[1], s[2], 0); f.reset(); f.set ((int) s[0], s[1], s[2], 0); for (int i = 0; i < groesse; ++i) { const double x = i == 0 ? 1.0e-3 : 0.0; const auto y = f.tick (mr::D2 (x, x)); d[(size_t) i] = { (x * (1 - s[3]) + y.l * s[3]) * 1.0e3 * (i > groesse / 2 ? 2.0 - 2.0 * i / groesse : 1.0), 0 }; } fft.forward (d.data());
        for (int i = 0; i < spalten; ++i) { const double b = hz ((float) i / (float) (spalten - 1)) * groesse / 48000.0; const int k = juce::jlimit (0, groesse / 2 - 1, (int) b); const double t = b - k; kurve[(size_t) i] = (float) (20.0 * std::log10 (std::abs (d[(size_t) k]) * (1 - t) + std::abs (d[(size_t) k + 1]) * t + 1.0e-6)); } repaint();
    }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r, 4); const auto q = r.reduced (6, 5); g.saveState(); g.reduceClipRegion (q.toNearestInt()); for (double h : { 100., 1000., 10000. }) { g.setColour (farbe::rasterHell); g.fillRect (q.getX() + q.getWidth() * lage (h), q.getY(), 1.0f, q.getHeight()); } auto Y = [&] (float db) { return q.getY() + q.getHeight() * juce::jlimit (0.0f, 1.1f, (18.0f - db) / 60.0f); }; g.setColour (farbe::rasterHell); g.fillRect (q.getX(), Y (0), q.getWidth(), 1.0f);
        juce::Path p; for (int i = 0; i < spalten; ++i) { const juce::Point<float> a (q.getX() + q.getWidth() * (float) i / (float) (spalten - 1), Y (kurve[(size_t) i])); if (i == 0) p.startNewSubPath (a); else p.lineTo (a); } auto fl = p; fl.lineTo (q.getRight(), q.getBottom() + 6); fl.lineTo (q.getX(), q.getBottom() + 6); fl.closeSubPath(); const bool an = stand[3] > 0.001f; g.setColour (hell.withAlpha (an ? 0.16f : 0.05f)); g.fillPath (fl); if (an) zeichneStrahl (g, p, hell, 1.8f); else { g.setColour (farbe::lichtLeise); g.strokePath (p, juce::PathStrokeType (1.2f)); }
        const float x = q.getX() + q.getWidth() * lage (stand[1]); g.setColour (farbe::licht.withAlpha (0.5f)); g.fillRect (x, q.getY(), 1.0f, q.getHeight()); g.restoreState();
    }
    void mouseDown (const juce::MouseEvent&) override { pr.undo.beginNewTransaction(); for (int p : { (int) sy::fCut, (int) sy::fRes }) { auto& x = pr.P (sy::flt (nr, p)); (p == sy::fCut ? s0 : r0) = x.getValue(); x.beginChangeGesture(); } }
    void mouseDrag (const juce::MouseEvent& e) override { pr.P (sy::flt (nr, sy::fCut)).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, s0 + (float) e.getDistanceFromDragStartX() / (float) getWidth())); pr.P (sy::flt (nr, sy::fRes)).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, r0 - (float) e.getDistanceFromDragStartY() / 110.0f)); }
    void mouseUp (const juce::MouseEvent&) override { for (int p : { (int) sy::fCut, (int) sy::fRes }) pr.P (sy::flt (nr, p)).endChangeGesture(); }
private:
    static constexpr int ordnung = 12, groesse = 1 << ordnung, spalten = 160;
    static double hz (float t) { return 20.0 * std::pow (1000.0, t); } static float lage (double h) { return (float) (std::log (juce::jmax (20.0, h) / 20.0) / std::log (1000.0)); }
    Prozessor& pr; const int nr; Colour hell; mr::VoiceFilter f; mr::Fft<double> fft; std::vector<std::complex<double>> d; std::vector<float> kurve; std::array<float, 4> stand { -1, -1, -1, -1 }; float s0 = 0, r0 = 0;
};

//==============================================================================
/** Hüllkurve zum Anfassen: Attack, Halten, Decay samt Sustain, Release. */
class HuellenGlas : public Anzeige, public juce::SettableTooltipClient
{
public:
    explicit HuellenGlas (Prozessor& q) : pr (q), hell (quellenFarbe (sy::sEnv1)) { setTooltip (T ("Punkte ziehen")); }
    int nr = 0;
    void auffrischen() override { std::array<float, 8> s { (float) nr, pr.engine.displaySource (sy::sEnv1 + nr) }; for (int i = 0; i < 6; ++i) s[(size_t) i + 2] = n (i); bool neu = false; for (size_t i = 0; i < 8; ++i) neu |= std::abs (s[i] - stand[i]) > 0.002f; if (neu) { stand = s; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r, 4); const auto f = feld(); for (int i = 0; i <= 4; ++i) { g.setColour (farbe::raster); g.fillRect (f.getX(), f.getY() + f.getHeight() * (float) i / 4, f.getWidth(), 1.0f); } const auto p = punkte(); const float k = n (5) * 8.0f; juce::Path w; w.startNewSubPath (f.getX(), f.getBottom()); w.lineTo (p[0]); w.lineTo (p[1]);
        auto bogen = [&] (juce::Point<float> a, juce::Point<float> b) { for (int i = 1; i <= 24; ++i) { const float x = (float) i / 24, y = k < 0.01f ? x : (1 - std::exp (-k * x)) / (1 - std::exp (-k)); w.lineTo (a.x + (b.x - a.x) * x, a.y + (b.y - a.y) * y); } }; bogen (p[1], p[2]); const juce::Point<float> halt (p[2].x + f.getWidth() * plateau, p[2].y); w.lineTo (halt); bogen (halt, p[3]);
        auto fl = w; fl.lineTo (f.getX(), f.getBottom()); fl.closeSubPath(); g.setColour (hell.withAlpha (0.13f)); g.fillPath (fl); zeichneStrahl (g, w, hell, 1.8f); if (stand[1] > 0.002f) { const float y = f.getBottom() - stand[1] * f.getHeight(); g.setColour (farbe::licht.withAlpha (0.45f)); g.fillRect (f.getX(), y, f.getWidth(), 1.0f); }
        for (int i = 0; i < 4; ++i) { const float d = i == griff || i == ueber ? 5.5f : 4.0f; g.setColour (farbe::glas); g.fillEllipse (p[(size_t) i].x - d, p[(size_t) i].y - d, 2 * d, 2 * d); g.setColour (farbe::licht); g.drawEllipse (p[(size_t) i].x - d + 0.8f, p[(size_t) i].y - d + 0.8f, 2 * d - 1.6f, 2 * d - 1.6f, 1.6f); }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int u = naechster (e.position); if (u != ueber) { ueber = u; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { ueber = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { griff = naechster (e.position); if (griff < 0) return; pr.undo.beginNewTransaction(); start = n (par (griff)); startS = n (sy::eSus); P (par (griff)).beginChangeGesture(); if (griff == 2) P (sy::eSus).beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { if (griff < 0) return; P (par (griff)).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start + (float) e.getDistanceFromDragStartX() / (feld().getWidth() * abschnitt))); if (griff == 2) P (sy::eSus).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startS - (float) e.getDistanceFromDragStartY() / feld().getHeight())); }
    void mouseUp (const juce::MouseEvent&) override { if (griff >= 0) { P (par (griff)).endChangeGesture(); if (griff == 2) P (sy::eSus).endChangeGesture(); } griff = -1; repaint(); }
private:
    static constexpr float plateau = 0.08f, abschnitt = (1.0f - plateau) / 4;
    static int par (int g) { const int p[] = { sy::eAtt, sy::eHold, sy::eDec, sy::eRel }; return p[g]; }
    juce::RangedAudioParameter& P (int p) const { return pr.P (sy::env (nr, p)); } float n (int p) const { return P (p).getValue(); }
    Rectangle<float> feld() const { return getLocalBounds().toFloat().reduced (9, 8); }
    std::array<juce::Point<float>, 4> punkte() const { const auto f = feld(); const float s = f.getWidth() * abschnitt, a = f.getX() + n (sy::eAtt) * s, h = a + n (sy::eHold) * s, d = h + n (sy::eDec) * s, r = d + f.getWidth() * plateau + n (sy::eRel) * s; return { { { a, f.getY() }, { h, f.getY() }, { d, f.getBottom() - n (sy::eSus) * f.getHeight() }, { r, f.getBottom() } } }; }
    int naechster (juce::Point<float> p) const { const auto k = punkte(); int b = -1; float d = 12; for (int i = 3; i >= 0; --i) if (const float q = k[(size_t) i].getDistanceFrom (p); q < d) { d = q; b = i; } return b; }
    Prozessor& pr; Colour hell; std::array<float, 8> stand {}; int griff = -1, ueber = -1; float start = 0, startS = 0;
};

//==============================================================================
/** LFO-Form. Mit "Gezeichnet" wird sie zur Zeichenfläche. */
class LfoGlas : public Anzeige, public juce::SettableTooltipClient
{
public:
    explicit LfoGlas (Prozessor& q) : pr (q), hell (quellenFarbe (sy::sLfo1)) { setTooltip (T ("Doppelklick schaltet auf Gezeichnet. Dann: Punkte ziehen, Doppelklick setzt oder löscht, dazwischen ziehen biegt die Linie, Umschalt rastet ein.")); }
    int nr = 0;
    void auffrischen() override { const std::array<float, 5> s { (float) nr, W (sy::lShape), W (sy::lPhase), (float) pr.kurvenStand.load(), pr.engine.displaySource (sy::sLfo1 + nr) }; bool neu = false; for (size_t i = 0; i < 5; ++i) neu |= std::abs (s[i] - stand[i]) > 0.004f; if (neu) { stand = s; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r, 4); const auto f = feld(); for (int i = 0; i <= 16; ++i) { g.setColour (i % 4 == 0 ? farbe::rasterHell : farbe::raster); g.fillRect (f.getX() + f.getWidth() * (float) i / 16, f.getY(), 1.0f, f.getHeight()); } g.setColour (farbe::rasterHell); g.fillRect (f.getX(), f.getCentreY(), f.getWidth(), 1.0f);
        const int form = (int) stand[1]; const auto k = pr.kurve (nr); juce::Path p; static const float zuf[] = { 0.3f, -0.7f, 0.9f, -0.2f, 0.55f, -0.9f, 0.1f, 0.7f, 0.3f }; const int w = (int) f.getWidth();
        for (int i = 0; i <= w; ++i) { const float x = (float) i / (float) w; float q = x + (form == 7 ? 0.0f : stand[2]); q -= std::floor (q); float y = 0; switch (form) { case 0: y = std::sin (juce::MathConstants<float>::twoPi * q); break; case 1: y = q < 0.25f ? q * 4 : q < 0.75f ? 2 - q * 4 : q * 4 - 4; break; case 2: y = 1 - 2 * q; break; case 3: y = 2 * q - 1; break; case 4: y = q < 0.5f ? 1.0f : -1.0f; break; case 5: y = zuf[(int) (x * 7.99f)]; break; case 6: { const float t = x * 7.99f; const int a = (int) t; const float m = t - (float) a; y = zuf[a] + (zuf[a + 1] - zuf[a]) * m * m * (3 - 2 * m); break; } default: y = mr::evalNodes (k, x) * 2 - 1; } const juce::Point<float> a (f.getX() + (float) i, f.getCentreY() - y * f.getHeight() / 2); if (i == 0) p.startNewSubPath (a); else p.lineTo (a); }
        zeichneStrahl (g, p, hell, 1.8f); g.setColour (farbe::licht.withAlpha (0.45f)); g.fillRect (f.getX(), f.getCentreY() - juce::jlimit (-1.0f, 1.0f, stand[4]) * f.getHeight() / 2, f.getWidth(), 1.0f);
        if (form == 7) for (size_t i = 0; i < k.size(); ++i) { const auto q = ort (k[i]); const float d = (int) i == griff || (int) i == ueber ? 5.5f : 4.0f; g.setColour (farbe::glas); g.fillEllipse (q.x - d, q.y - d, 2 * d, 2 * d); g.setColour (farbe::licht); g.drawEllipse (q.x - d + 0.8f, q.y - d + 0.8f, 2 * d - 1.6f, 2 * d - 1.6f, 1.6f); }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int u = zeichnet() ? naechster (e.position) : -1; if (u != ueber) { ueber = u; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { ueber = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { griff = strecke = -1; if (! zeichnet()) return; griff = naechster (e.position); const auto k = pr.kurve (nr); if (griff < 0) { const float x = wert (e.position).x; for (size_t i = 0; i + 1 < k.size(); ++i) if (x >= k[i].x && x <= k[i + 1].x) strecke = (int) i; if (strecke >= 0) biegung = k[(size_t) strecke].bend; } }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto k = pr.kurve (nr); if (griff >= 0 && griff < (int) k.size()) { auto v = wert (e.position); if (e.mods.isShiftDown()) { v.x = std::round (v.x * 16) / 16; v.y = std::round (v.y * 8) / 8; } const auto i = (size_t) griff; k[i].y = v.y; if (griff == 0) k[i].x = 0; else if (i + 1 == k.size()) k[i].x = 1; else k[i].x = juce::jlimit (k[i - 1].x + 0.002f, juce::jmax (k[i - 1].x + 0.002f, k[i + 1].x - 0.002f), v.x); pr.setzeKurve (nr, k); }
        else if (strecke >= 0 && strecke + 1 < (int) k.size()) { const bool auf = k[(size_t) strecke + 1].y >= k[(size_t) strecke].y; k[(size_t) strecke].bend = juce::jlimit (-1.0f, 1.0f, biegung + (float) e.getDistanceFromDragStartY() / 90.0f * (auf ? 1.0f : -1.0f)); pr.setzeKurve (nr, k); }
    }
    void mouseUp (const juce::MouseEvent&) override { griff = strecke = -1; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! zeichnet()) { pr.undo.beginNewTransaction(); pr.setze (sy::lfo (nr, sy::lShape), 7); return; } auto k = pr.kurve (nr); const int i = naechster (e.position); if (i > 0 && i + 1 < (int) k.size()) k.erase (k.begin() + i); else if (i < 0 && k.size() < 48) { const auto v = wert (e.position); auto it = std::find_if (k.begin(), k.end(), [&] (auto& q) { return q.x > v.x; }); if (it != k.begin() && it != k.end()) k.insert (it, { v.x, v.y, 0 }); } pr.setzeKurve (nr, k); }
private:
    bool zeichnet() const { return (int) W (sy::lShape) == 7; } float W (int p) const { return pr.W (sy::lfo (nr, p)); }
    Rectangle<float> feld() const { return getLocalBounds().toFloat().reduced (9, 8); }
    juce::Point<float> ort (const mr::CurveNode& k) const { const auto f = feld(); return { f.getX() + k.x * f.getWidth(), f.getBottom() - k.y * f.getHeight() }; }
    juce::Point<float> wert (juce::Point<float> p) const { const auto f = feld(); return { juce::jlimit (0.0f, 1.0f, (p.x - f.getX()) / f.getWidth()), juce::jlimit (0.0f, 1.0f, (f.getBottom() - p.y) / f.getHeight()) }; }
    int naechster (juce::Point<float> p) const { const auto k = pr.kurve (nr); int b = -1; float d = 11; for (size_t i = 0; i < k.size(); ++i) if (const float q = ort (k[i]).getDistanceFrom (p); q < d) { d = q; b = (int) i; } return b; }
    Prozessor& pr; Colour hell; std::array<float, 5> stand {}; int griff = -1, ueber = -1, strecke = -1; float biegung = 0;
};

//==============================================================================
/** Ausgangssignal mit Trigger auf den Nulldurchgang, daneben Pegel und Stimmenzahl. */
class Schirm : public Anzeige
{
public:
    Schirm (Prozessor& q, Colour a) : Anzeige (24), pr (q), hell (leucht (a)), d (4096) {}
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r, 4); auto f = r.reduced (7, 6); const auto m = f.removeFromRight (7); f.removeFromRight (6); pr.ring.latest (d.data(), (int) d.size()); const int n = 1400; int s = (int) d.size() - n - 1; for (int i = s; i > 1; --i) if (d[(size_t) i - 1] <= 0 && d[(size_t) i] > 0) { s = i; break; }
        g.setColour (farbe::rasterHell); g.fillRect (f.getX(), f.getCentreY(), f.getWidth(), 1.0f); juce::Path p; const int w = (int) f.getWidth(); for (int i = 0; i <= w; ++i) { const float v = juce::jlimit (-1.0f, 1.0f, d[(size_t) juce::jmin ((int) d.size() - 1, s + i * n / w)]); const juce::Point<float> a (f.getX() + (float) i, f.getCentreY() - v * f.getHeight() * 0.5f); if (i == 0) p.startNewSubPath (a); else p.lineTo (a); } zeichneStrahl (g, p, hell, 1.4f);
        const float db = juce::Decibels::gainToDecibels (pr.spitze.load(), -48.0f), h = juce::jlimit (0.0f, 1.0f, (db + 48) / 48); g.setColour (farbe::raster); g.fillRect (m); g.setColour (db > -0.1f ? farbe::warnung : hell); g.fillRect (m.withTop (m.getBottom() - m.getHeight() * h)); g.setFont (schrift (10, ziffer)); g.setColour (farbe::lichtLeise); g.drawText (String (pr.stimmen.load()) + " Stimmen", f.toNearestInt(), juce::Justification::bottomLeft);
    }
private:
    Prozessor& pr; Colour hell; std::vector<float> d;
};

using ReglerListe = std::vector<ModRegler*>;

//==============================================================================
/** Zehn Effekte. Am Kopf ziehen ändert die Reihenfolge, der Begrenzer bleibt am Ende. */
class FxKette : public juce::Component
{
public:
    FxKette (Prozessor& q, Colour a, ReglerListe& alle) : pr (q), akz (a) { for (int i = 0; i < sy::numFx; ++i) { zellen[(size_t) i] = std::make_unique<Zelle> (*this, i, alle); addAndMakeVisible (*zellen[(size_t) i]); } }
    void resized() override { ordne (false); }
    void takt() { const auto o = pr.fxReihenfolge(); if (o != gezeigt && ! zieht) ordne (true); }
private:
    struct Bau { int an, liste; std::vector<std::pair<int, const char*>> regler; };
    static const Bau& bau (int i)
    {
        static const std::vector<Bau> b {
            { sy::xDriveOn, sy::xDriveType, { { sy::xDriveAmt, "Menge" }, { sy::xDriveTone, "Klang" }, { sy::xDriveMix, "Anteil" } } }, { sy::xGritOn, -1, { { sy::xGritRate, "Rate" }, { sy::xGritBits, "Bits" }, { sy::xGritMix, "Anteil" } } },
            { sy::xToneOn, -1, { { sy::xToneLow, "Tief" }, { sy::xToneHigh, "Hoch" }, { sy::xToneFreq, "Frequenz" }, { sy::xToneMid, "Mitte" } } }, { sy::xChoOn, -1, { { sy::xChoRate, "Tempo" }, { sy::xChoDepth, "Tiefe" }, { sy::xChoMix, "Anteil" } } },
            { sy::xPhaOn, -1, { { sy::xPhaRate, "Tempo" }, { sy::xPhaDepth, "Tiefe" }, { sy::xPhaFb, "Rückweg" }, { sy::xPhaMix, "Anteil" } } }, { sy::xEchoOn, sy::xEchoDiv, { { sy::xEchoFb, "Rückweg" }, { sy::xEchoTone, "Klang" }, { sy::xEchoCross, "Kreuz" }, { sy::xEchoMix, "Anteil" } } },
            { sy::xHallOn, -1, { { sy::xHallDecay, "Zeit" }, { sy::xHallSize, "Größe" }, { sy::xHallPre, "Vorlauf" }, { sy::xHallDamp, "Dämpf." }, { sy::xHallLow, "Tiefen" }, { sy::xHallMix, "Anteil" } } }, { sy::xPressOn, -1, { { sy::xPressAmt, "Menge" }, { sy::xPressSpeed, "Tempo" }, { sy::xPressMix, "Anteil" } } },
            { sy::xWidthOn, -1, { { sy::xWidthAmt, "Breite" }, { sy::xWidthMono, "Mono bis" } } }, { sy::xLimOn, -1, { { sy::xLimGain, "Druck" }, { sy::xLimCeil, "Decke" } } } }; return b[(size_t) i];
    }
    struct Zelle : juce::Component
    {
        Zelle (FxKette& k, int i, ReglerListe& alle) : kette (k), art (i), an (k.pr.zustand, Prozessor::id (sy::fx (bau (i).an)), "", k.akz)
        {
            addAndMakeVisible (an); an.beiWechsel = [this] (bool) { zeigeAn(); }; if (bau (i).liste >= 0) { liste = std::make_unique<Liste> (k.pr.zustand, Prozessor::id (sy::fx (bau (i).liste))); addAndMakeVisible (*liste); }
            for (auto& r : bau (i).regler) { regler.push_back (std::make_unique<ModRegler> (k.pr, sy::fx (r.first), T (r.second))); addAndMakeVisible (*regler.back()); alle.push_back (regler.back().get()); } setMouseCursor (fest() ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor); zeigeAn();
        }
        bool fest() const { return art == sy::numFx - 1; }
        void zeigeAn() { const float a = an.istAn() ? 1.0f : 0.55f; for (auto& r : regler) r->setAlpha (a); if (liste) liste->setAlpha (a); repaint(); }
        void resized() override
        {
            auto r = getLocalBounds().reduced (3, 2); an.setBounds (r.removeFromTop (20).removeFromLeft (20).reduced (1)); r.removeFromTop (3); if (liste) { liste->setBounds (r.removeFromTop (20)); r.removeFromTop (2); } const int n = (int) regler.size(), sp = n > 4 ? 3 : 2, h = r.getHeight() / 2, w = r.getWidth() / sp;
            for (int i = 0; i < n; ++i) { const int z = i / sp, inZeile = juce::jmin (sp, n - z * sp); regler[(size_t) i]->setBounds (r.getX() + (r.getWidth() - inZeile * w) / 2 + (i % sp) * w, r.getY() + z * h, w, h); }
        }
        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (farbe::blechHell.withAlpha (hebt ? 0.95f : 0.45f)); g.fillRoundedRectangle (r, 4); g.setColour (hebt ? kette.akz : farbe::linie); g.drawRoundedRectangle (r, 4, hebt ? 2.0f : 1.0f); auto k = r.withHeight (22).reduced (3, 2); k.removeFromLeft (21);
            g.setColour (farbe::tinte.withAlpha (an.istAn() ? 1.0f : 0.6f)); g.setFont (schrift (14, fett)); g.drawFittedText (T (sy::fxNames()[(size_t) art]), k.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f); if (! fest()) { g.setColour (farbe::tinteLeise.withAlpha (0.7f)); for (int x = 0; x < 2; ++x) for (int y = 0; y < 3; ++y) g.fillEllipse (k.getRight() - 9 + (float) x * 4, k.getCentreY() - 5 + (float) y * 4, 2, 2); }
        }
        void mouseDown (const juce::MouseEvent& e) override { if (! fest() && e.y < 24) { hebt = kette.zieht = true; startX = getX(); toFront (false); repaint(); } }
        void mouseDrag (const juce::MouseEvent& e) override { if (hebt) kette.schiebe (*this, startX + e.getEventRelativeTo (&kette).getPosition().x - e.getEventRelativeTo (&kette).getMouseDownX()); }
        void mouseUp (const juce::MouseEvent&) override { if (hebt) { hebt = kette.zieht = false; kette.ordne (true); repaint(); } }
        FxKette& kette; const int art; Taster an; std::unique_ptr<Liste> liste; std::vector<std::unique_ptr<ModRegler>> regler; bool hebt = false; int startX = 0;
    };
    Rectangle<int> platz (int i) const { const float w = (float) (getWidth() + 5) / sy::numFx; return Rectangle<float> (w * (float) i, 0, w - 5, (float) getHeight()).toNearestInt(); }
    void ordne (bool gleiten) { gezeigt = pr.fxReihenfolge(); for (int i = 0; i < sy::numFx; ++i) { auto& z = *zellen[(size_t) gezeigt[(size_t) i]]; if (z.hebt) continue; if (gleiten && isShowing()) juce::Desktop::getInstance().getAnimator().animateComponent (&z, platz (i), 1.0f, 140, false, 1, 0); else z.setBounds (platz (i)); } }
    void schiebe (Zelle& z, int x) { z.setTopLeftPosition (juce::jlimit (0, platz (sy::numFx - 2).getX(), x), 0); auto o = pr.fxReihenfolge(); const int von = (int) (std::find (o.begin(), o.end(), z.art) - o.begin()), nach = juce::jlimit (0, sy::numFx - 2, juce::roundToInt ((float) z.getX() / ((float) (getWidth() + 5) / sy::numFx))); if (von == nach) return; if (von < nach) std::rotate (o.begin() + von, o.begin() + von + 1, o.begin() + nach + 1); else std::rotate (o.begin() + nach, o.begin() + von, o.begin() + von + 1); pr.setzeFx (o); ordne (true); }
    Prozessor& pr; Colour akz; std::array<std::unique_ptr<Zelle>, sy::numFx> zellen; klangwerk::Reihenfolge gezeigt {}; bool zieht = false;
};

//==============================================================================
/** Betrag eines Kabels als Balken ab der Mitte. Ziehen ändert, Doppelklick stellt auf null, Umschalt macht es feiner. */
class Balken : public juce::Component, public juce::SettableTooltipClient
{
public:
    Balken (Prozessor& q, int platz) : pr (q), index (sy::slot (platz, sy::mAmt)) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); setTooltip (T ("Betrag. Ziehen ändert, Doppelklick stellt auf null.")); }
    void zeige (float b, int quelle, bool an) { if (b != wert || quelle != q || an != aktiv) { wert = b; q = quelle; aktiv = an; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r, 3.5f); const auto f = r.reduced (4, 4); const float m = f.getCentreX(), x = m + wert * f.getWidth() / 2; if (aktiv) { g.setColour (quellenFarbe (q).withAlpha (0.75f)); g.fillRect (Rectangle<float>::leftTopRightBottom (juce::jmin (m, x), f.getY(), juce::jmax (m, x), f.getBottom())); }
        g.setColour (farbe::licht.withAlpha (0.35f)); g.fillRect (m - 0.5f, f.getY(), 1.0f, f.getHeight()); g.setColour (aktiv ? juce::Colours::white : farbe::lichtLeise); g.setFont (schrift (12, zifferFett)); g.drawText ((wert > 0.004f ? "+" : "") + String (juce::roundToInt (wert * 100)) + " %", r, juce::Justification::centred);
    }
    void mouseDown (const juce::MouseEvent&) override { start = wert; pr.undo.beginNewTransaction(); pr.P (index).beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { float b = juce::jlimit (-1.0f, 1.0f, start + (float) e.getDistanceFromDragStartX() / (e.mods.isShiftDown() ? 400.0f : (float) getWidth() * 0.6f)); if (std::abs (b) < 0.015f) b = 0; pr.setze (index, b); }
    void mouseUp (const juce::MouseEvent&) override { pr.P (index).endChangeGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { pr.setze (index, 0); }
private:
    Prozessor& pr; const int index; float wert = 0, start = 0; int q = 0; bool aktiv = false;
};

/** Alle sechzehn Kabel als Liste: Quelle, Ziel, Betrag. */
class KabelFeld : public juce::Component
{
public:
    explicit KabelFeld (Prozessor& q) { for (int i = 0; i < sy::numSlots; ++i) { zeilen[(size_t) i] = std::make_unique<Zeile> (q, i); addAndMakeVisible (*zeilen[(size_t) i]); } }
    void resized() override { const int w = (getWidth() + 10) / 4, h = getHeight() / 4; for (int i = 0; i < sy::numSlots; ++i) zeilen[(size_t) i]->setBounds ((i / 4) * w, (i % 4) * h, w - 10, h); }
    void takt() { for (auto& z : zeilen) z->takt(); }
private:
    struct Zeile : juce::Component
    {
        Zeile (Prozessor& q, int i) : pr (q), nr (i), quelle (q.zustand, Prozessor::id (sy::slot (i, sy::mSrc)), {}, {}, [&q] { juce::StringArray t; for (int s = 0; s < sy::numSources; ++s) t.add (quellenName (q, s)); return t; }), ziel ("-", T ("Wohin das Kabel führt")), betrag (q, i)
        {
            for (auto* c : std::initializer_list<juce::Component*> { &quelle, &ziel, &betrag }) addAndMakeVisible (c);
            ziel.klick = [this] { auto m = zielMenue ((int) pr.W (sy::slot (nr, sy::mDst))); m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ziel).withMaximumNumColumns (3), [s = juce::Component::SafePointer<Zeile> (this)] (int r) { if (s != nullptr && r > 0) { s->pr.undo.beginNewTransaction(); s->pr.setze (sy::slot (s->nr, sy::mDst), (float) (r - 2)); } }); };
        }
        void takt() { const int z = (int) pr.W (sy::slot (nr, sy::mDst)), q = (int) pr.W (sy::slot (nr, sy::mSrc)); ziel.setzeText (z < 0 ? String ("-") : Prozessor::nameVon (z)); betrag.zeige (pr.W (sy::slot (nr, sy::mAmt)), q, q > 0 && z >= 0); }
        void resized() override { auto r = getLocalBounds().reduced (0, 8); r.removeFromLeft (20); quelle.setBounds (r.removeFromLeft (78)); r.removeFromLeft (4); ziel.setBounds (r.removeFromLeft (96)); r.removeFromLeft (4); betrag.setBounds (r.reduced (0, 1)); }
        void paint (Graphics& g) override { g.setFont (schrift (12, ziffer)); g.setColour (farbe::tinteLeise); g.drawText (String (nr + 1), getLocalBounds().removeFromLeft (17), juce::Justification::centredRight); }
        Prozessor& pr; const int nr; Liste quelle; Knopf ziel; Balken betrag;
    };
    std::array<std::unique_ptr<Zeile>, sy::numSlots> zeilen;
};

//==============================================================================
class Fenster : public Gehaeuse, private juce::Timer
{
public:
    static constexpr juce::uint32 signal = 0xff237f52;
    explicit Fenster (Prozessor& q) : Gehaeuse (q, "Synth mit sechzehn Kabeln", Colour (signal), 1180, 780), pr (q), huelle (q), lfo (q), kette (q, akzent, mods), kabel (q), schirm (q, akzent), klaviatur (q.tasten, akzent, 24, 96), fxKnopf ("EFFEKTE"), kabelKnopf ("KABEL")
    {
        auto melde = [this] (const String& t) { meldung = t; meldungBis = juce::Time::getMillisecondCounter() + 4000; blatt.repaint (meldeFeld()); };
        for (int o = 0; o < sy::numOsc; ++o)
        {
            const int x = 16 + o * 260; liste (sy::osc (o, sy::oEngine), {}, { x + 8, 74, 82, 20 }); auto* e = teile.back().get(); juce::ignoreUnused (e); quellenListe (o, { x + 93, 74, 86, 20 }); liste (sy::osc (o, sy::oRoute), {}, { x + 182, 74, 62, 20 });
            wellen[(size_t) o] = std::make_unique<WellenGlas> (q, o, akzent); wellen[(size_t) o]->melden = melde; blatt.addAndMakeVisible (*wellen[(size_t) o]); wellen[(size_t) o]->setBounds (x + 8, 98, 236, 66);
            const std::pair<int, const char*> k[] { { sy::oPos, "Stellung" }, { sy::oForm, "Form" }, { sy::oExtra, "Zusatz" }, { sy::oMove, "Lauf" }, { sy::oPan, "Pan" }, { sy::oLevel, "Pegel" }, { sy::oOct, "Oktave" }, { sy::oSemi, "Halbton" }, { sy::oFine, "Fein" }, { sy::oUnison, "Stimmen" }, { sy::oDetune, "Verst." }, { sy::oSpread, "Breite" } };
            for (int i = 0; i < 12; ++i) { auto* r = regler (sy::osc (o, k[i].first), k[i].second, "", { x + 7 + (i % 6) * 40, 167 + (i / 6) * 66, 39, 64 }); if (i < 4) formen[(size_t) o][(size_t) i] = r; oszRegler[(size_t) o].push_back (r); }
        }
        for (int f = 0; f < sy::numFlt; ++f)
        {
            const int x = 796 + f * 188; liste (sy::flt (f, sy::fType), {}, { x + 8, 74, 164, 20 }); filter[(size_t) f] = std::make_unique<FilterGlas> (q, f, akzent); blatt.addAndMakeVisible (*filter[(size_t) f]); filter[(size_t) f]->setBounds (x + 8, 98, 164, 66);
            const std::tuple<int, const char*, const char*> k[] { { sy::fCut, "Frequenz", "" }, { sy::fRes, "Resonanz", "" }, { sy::fEnv, "Hülle 2", "Wie weit Hülle 2 das Filter öffnet" }, { sy::fDrive, "Druck", "Übersteuert den Filtereingang" }, { sy::fKey, "Tonfolge", "Filter folgt der gespielten Tonhöhe" }, { sy::fMix, "Anteil", "Mischung aus trocken und gefiltert" } }; for (int i = 0; i < 6; ++i) regler (sy::flt (f, std::get<0> (k[i])), std::get<1> (k[i]), std::get<2> (k[i]), { x + 8 + (i % 3) * 55, 167 + (i / 3) * 66, 54, 64 });
        }
        for (int i = 0; i < 4; ++i) { stecker (sy::sEnv1 + i, { 24 + i * 80, 322, 77, 22 }).klick = [this, i] { zeigeHuelle (i); }; stecker (sy::sLfo1 + i, { 364 + i * 80, 322, 77, 22 }).klick = [this, i] { zeigeLfo (i); }; }
        for (auto* c : std::initializer_list<juce::Component*> { &huelle, &lfo, &kette, &schirm, &klaviatur, &fxKnopf, &kabelKnopf }) blatt.addAndMakeVisible (c); blatt.addChildComponent (kabel); huelle.setBounds (24, 348, 316, 76); lfo.setBounds (364, 348, 316, 76);
        const char* hn[] { "Attack", "Halten", "Decay", "Sustain", "Release", "Bogen" }; for (int i = 0; i < 4; ++i) for (int k = 0; k < 6; ++k) { auto* r = regler (sy::env (i, k), hn[k], "", { 24 + k * 53, 427, 51, 66 }); huellenTeile[(size_t) i].push_back (r); }
        for (int i = 0; i < 4; ++i)
        {
            auto merke = [&] { lfoTeile[(size_t) i].push_back (teile.back().get()); }; liste (sy::lfo (i, sy::lShape), {}, { 364, 434, 98, 24 }); merke(); liste (sy::lfo (i, sy::lMode), {}, { 364, 463, 98, 24 }); merke(); teile.push_back (std::make_unique<Leiste> (q.zustand, Prozessor::id (sy::lfo (i, sy::lSync)), quellenFarbe (sy::sLfo1), T ("Frei in Hertz oder im Takt"))); teile.back()->setBounds (468, 434, 96, 24); blatt.addAndMakeVisible (*teile.back()); merke(); liste (sy::lfo (i, sy::lDiv), {}, { 468, 463, 96, 24 }); merke();
            lfoTeile[(size_t) i].push_back (regler (sy::lfo (i, sy::lHz), "Tempo", "Gilt, wenn der LFO frei läuft", { 570, 427, 54, 66 })); lfoTeile[(size_t) i].push_back (regler (sy::lfo (i, sy::lPhase), "Phase", "", { 626, 427, 54, 66 }));
        }
        for (int i = 0; i < sy::numMacro; ++i) { const Rectangle<int> r (704 + (i % 4) * 55, 322 + (i / 4) * 86, 53, 84); regler (sy::macro (i), "", "", r.withTrimmedTop (3)); auto& s = stecker (sy::sMacro1 + i, r.withHeight (18)); s.doppelklick = [this, i, &s] { benenne (i, s); }; }
        liste (sy::glob (sy::gVoices), "Spielweise", { 944, 318, 68, 36 }); liste (sy::glob (sy::gChord), "Akkord", { 1016, 318, 68, 36 }); teile.push_back (std::make_unique<Liste> (q.zustand, Prozessor::id (sy::glob (sy::gRouting)), "Filterweg", T ("Filter 1 speist Filter 2, oder beide arbeiten für sich"), [] { return juce::StringArray { "In Reihe", "Parallel" }; })); teile.back()->setBounds (1088, 318, 68, 36); blatt.addAndMakeVisible (*teile.back());
        const std::tuple<int, const char*, const char*> gk[] { { sy::gGlide, "Glide", "Gleitzeit zwischen den Tönen" }, { sy::gTranspose, "Transp.", "Transponiert in Halbtönen" }, { sy::gDrift, "Toleranz", "Kleine Abweichungen wie bei alten Bauteilen" }, { sy::gVolume, "Pegel", "" }, { sy::gBend, "Bend", "Umfang des Pitchbend-Rads" }, { sy::gTune, "Stimmung", "Feinstimmung in Cent" }, { sy::gSweep, "Fahrt", "Hülle 3 fährt die Tonhöhe um so viele Halbtöne, z. B. +24 bis +30 st für Kicks" }, { sy::gVel, "Anschlag", "Wie stark der Anschlag den Pegel bestimmt" } };
        for (int i = 0; i < 8; ++i) regler (sy::glob (std::get<0> (gk[i])), std::get<1> (gk[i]), std::get<2> (gk[i]), { 943 + (i % 4) * 54, 356 + (i / 4) * 58, 52, 58 }); { int x = 942; const int breit[] { 54, 38, 42, 45, 38 }; for (int i = 0; i < 5; ++i) { stecker (sy::sVel + i, { x, 474, breit[i] - 1, 18 }); x += breit[i]; } }
        kette.setBounds (24, 526, 1132, 164); kabel.setBounds (24, 526, 1132, 164); fxKnopf.setBounds (28, 501, 78, 20); kabelKnopf.setBounds (108, 501, 78, 20); fxKnopf.klick = [this] { zeigeKabel (false); }; kabelKnopf.klick = [this] { zeigeKabel (true); };
        schirm.setBounds (16, 706, 200, 62); klaviatur.setBounds (222, 706, 942, 62); for (auto* r : mods) r->melden = melde; zeigeHuelle (0); zeigeLfo (0); zeigeKabel (false); timerCallback(); startTimerHz (30); fertig();
    }
    ~Fenster() override { stopTimer(); }
    void zeichne (Graphics& g) override
    {
        for (int o = 0; o < 3; ++o) zeichneFeld (g, { 16.0f + (float) o * 260, 62, 252, 238 }, "OSZILLATOR " + String (o + 1)); zeichneFeld (g, { 796, 62, 180, 238 }, "FILTER 1"); zeichneFeld (g, { 984, 62, 180, 238 }, "FILTER 2"); zeichneFeld (g, { 16, 310, 332, 188 }, T ("HÜLLEN")); zeichneFeld (g, { 356, 310, 332, 188 }, "LFO"); zeichneFeld (g, { 696, 310, 232, 188 }, "MAKROS"); zeichneFeld (g, { 936, 310, 228, 188 }, "SPIEL"); zeichneFeld (g, { 16, 511, 1148, 185 }, {});
        if (meldung.isNotEmpty()) { const auto r = meldeFeld().toFloat(); g.setColour (farbe::blech); g.fillRect (r); g.setColour (farbe::tinte); g.setFont (schrift (14, halbfett)); g.drawText (meldung, r, juce::Justification::centred); }
    }
    void zeigeKabel (bool k) { kette.setVisible (! k); kabel.setVisible (k); fxKnopf.setzeAktiv (! k, akzent); kabelKnopf.setzeAktiv (k, akzent); }
    void zeigeHuelle (int n) { huelle.nr = n; for (int i = 0; i < 4; ++i) { for (auto* c : huellenTeile[(size_t) i]) c->setVisible (i == n); waehle (sy::sEnv1 + i, i == n); } }
    void zeigeLfo (int n) { lfo.nr = n; for (int i = 0; i < 4; ++i) { for (auto* c : lfoTeile[(size_t) i]) c->setVisible (i == n); waehle (sy::sLfo1 + i, i == n); } }

private:
    ModRegler* regler (int i, const char* n, const char* h, Rectangle<int> r) { auto x = std::make_unique<ModRegler> (pr, i, T (n), T (h)); x->setBounds (r); blatt.addAndMakeVisible (*x); auto* z = x.get(); mods.push_back (z); teile.push_back (std::move (x)); return z; }
    void liste (int i, const String& n, Rectangle<int> r) { teile.push_back (std::make_unique<Liste> (pr.zustand, Prozessor::id (i), n)); teile.back()->setBounds (r); blatt.addAndMakeVisible (*teile.back()); }
    void quellenListe (int o, Rectangle<int> r) { auto x = std::make_unique<Liste> (pr.zustand, Prozessor::id (sy::osc (o, sy::oSource)), String(), String(), [this, o] { const int e = (int) pr.W (sy::osc (o, sy::oEngine)); auto t = texte (sy::sourceList (e)); if ((e == sy::ePartials || e == sy::eGrains) && pr.audioName (o).isNotEmpty()) t.add (pr.audioName (o)); return t; }); x->setBounds (r); blatt.addAndMakeVisible (*x); quellen[(size_t) o] = x.get(); teile.push_back (std::move (x)); }
    Stecker& stecker (int s, Rectangle<int> r) { alleStecker.push_back (std::make_unique<Stecker> (pr, s)); auto& x = *alleStecker.back(); x.setBounds (r); blatt.addAndMakeVisible (x); return x; }
    void waehle (int s, bool an) { for (auto& x : alleStecker) if (x->quelle == s && x->gewaehlt != an) { x->gewaehlt = an; x->repaint(); } }
    static Rectangle<int> meldeFeld() { return { 360, 501, 460, 20 }; }
    void benenne (int i, Stecker& s)
    {
        namensFeld = std::make_unique<juce::TextEditor>(); auto& t = *namensFeld; t.setFont (schrift (14, mittel)); t.setText (pr.makroNamen[(size_t) i].text(), false); t.setInputRestrictions (24); blatt.addAndMakeVisible (t); t.setBounds (s.getBounds().expanded (14, 3).constrainedWithin (blatt.getLocalBounds())); t.selectAll(); t.grabKeyboardFocus();
        auto zu = [this] { juce::MessageManager::callAsync ([s2 = juce::Component::SafePointer<Fenster> (this)] { if (s2 != nullptr) s2->namensFeld.reset(); }); }; auto ok = [this, i, zu] { if (namensFeld) { pr.makroNamen[(size_t) i] = namensFeld->getText().trim(); pr.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); } zu(); }; t.onReturnKey = ok; t.onFocusLost = ok; t.onEscapeKey = zu;
    }
    void timerCallback() override
    {
        const auto k = pr.kabel(); for (auto* r : mods) if (r->isVisible()) r->takt (k); for (auto& s : alleStecker) s->takt(); if (kette.isVisible()) kette.takt(); if (kabel.isVisible()) kabel.takt(); if (meldung.isNotEmpty() && juce::Time::getMillisecondCounter() > meldungBis) { meldung.clear(); blatt.repaint (meldeFeld()); }
        // Beschriftung und Bedienbarkeit nach Bauart
        static const char* const namen[7][4] { { "Stellung", "Form", "Zusatz", "Lauf" }, { "Stellung", "Biegung", "FM 1", "" }, { "Stellung", "Neigung", "Spreiz.", "Lauf" }, { "Härte", "Steife", "Dämpf.", "" }, { "Stelle", "Korn", "Dichte", "Lauf" }, { "Anfang", "Kürzen", "Schleife", "" }, { "Farbe", "Halten", "Stereo", "" } };
        for (int o = 0; o < sy::numOsc; ++o) { const int e = (int) pr.W (sy::osc (o, sy::oEngine)); if (const int st = pr.audioStand.load() * 16 + e; st != bauStand[(size_t) o]) { bauStand[(size_t) o] = st; quellen[(size_t) o]->repaint(); quellen[(size_t) o]->setEnabled (e != sy::eOff && e != sy::eNoise && e != sy::eSample); for (auto* r : oszRegler[(size_t) o]) r->setEnabled (e != sy::eOff); for (int i = 0; i < 4; ++i) { const String n = T (namen[e][i]); auto& r = *formen[(size_t) o][(size_t) i]; const bool geht = n.isNotEmpty() && ! (e == sy::eTable && i == 2 && o == 0); r.setzeName (n.isEmpty() ? String ("Lauf") : n); r.setEnabled (geht && e != sy::eOff); } } }
        for (int i = 0; i < 4; ++i) { const bool takt = pr.W (sy::lfo (i, sy::lSync)) > 0.5f; lfoTeile[(size_t) i][3]->setEnabled (takt); lfoTeile[(size_t) i][4]->setEnabled (! takt); }
    }
    Prozessor& pr; ReglerListe mods; std::vector<std::unique_ptr<juce::Component>> teile; std::array<std::unique_ptr<WellenGlas>, sy::numOsc> wellen; std::array<std::unique_ptr<FilterGlas>, sy::numFlt> filter; HuellenGlas huelle; LfoGlas lfo; FxKette kette; KabelFeld kabel; Schirm schirm; klangwerk::Klaviatur klaviatur; Knopf fxKnopf, kabelKnopf; std::vector<std::unique_ptr<Stecker>> alleStecker; std::unique_ptr<juce::TextEditor> namensFeld;
    std::array<std::array<ModRegler*, 4>, sy::numOsc> formen {}; std::array<ReglerListe, sy::numOsc> oszRegler; std::array<Liste*, sy::numOsc> quellen {}; std::array<std::vector<juce::Component*>, 4> huellenTeile, lfoTeile; std::array<int, sy::numOsc> bauStand { -1, -1, -1 }; String meldung; juce::uint32 meldungBis = 0;
};
inline juce::AudioProcessorEditor* Prozessor::createEditor() { return new Fenster (*this); }
} // namespace strom
