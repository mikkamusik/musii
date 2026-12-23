// Gemeinsamer Unterbau aller Maschinen: Parameter, Zustand, Presets, A/B, Gehäuse
#pragma once
#include "Blech.h"

namespace ui
{
enum class Lauf { gerade, log, kubisch };

inline String zahlText (float v, const String& e)
{
    auto f = [] (float x, int n) { return n == 0 ? String (juce::roundToInt (x)) : String (x, n); };
    if (e == "Hz")  return v >= 9999.5f ? f (v / 1000, 1) + " kHz" : v >= 999.5f ? f (v / 1000, 2) + " kHz" : v >= 99.95f ? f (v, 0) + " Hz" : v >= 9.995f ? f (v, 1) + " Hz" : f (v, 2) + " Hz";
    if (e == "ms")  return v >= 999.5f ? f (v / 1000, 2) + " s" : v >= 99.95f ? f (v, 0) + " ms" : v >= 9.995f ? f (v, 1) + " ms" : f (v, 2) + " ms";
    if (e == "s")   return f (v, v < 10 ? 2 : 1) + " s";
    if (e == "%")   return String (juce::roundToInt (v * 100)) + " %";
    if (e == "dB")  return (v > 0.04f ? "+" : "") + f (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB";
    if (e == "st" || e == "ct") return (v > 0.004f ? "+" : "") + f (v, std::abs (v - std::round (v)) < 0.005f ? 0 : 1) + " " + e;
    if (e == "x")   return f (v, 2) + "x";
    if (e == "bit") return f (v, 1) + " bit";
    if (e == "pan") return std::abs (v) < 0.005f ? String ("Mitte") : (v < 0 ? "L " : "R ") + String (juce::roundToInt (std::abs (v) * 100));
    return e.isEmpty() ? f (v, std::abs (v - std::round (v)) < 0.005f ? 0 : 2) : f (v, 1) + " " + e;
}

inline float zahlLesen (const String& t, const String& e)
{
    const auto s = t.trim().toLowerCase().replaceCharacter (',', '.'); float v = s.retainCharacters ("0123456789.-+").getFloatValue();
    if (e == "%") return v / 100;
    if (e == "Hz" && s.containsChar ('k')) return v * 1000;
    if (e == "ms" && s.endsWithChar ('s') && ! s.endsWith ("ms")) return v * 1000;
    if (e == "pan") return s.startsWithChar ('l') ? -std::abs (v) / 100 : s.startsWithChar ('m') ? 0.0f : v / 100;
    return v;
}

inline juce::NormalisableRange<float> bereich (float lo, float hi, Lauf l, float schritt = 0)
{
    if (l == Lauf::log) return { lo, hi, [] (float a, float b, float n) { return a * std::pow (b / a, n); }, [] (float a, float b, float v) { return std::log (juce::jlimit (a, b, v) / a) / std::log (b / a); }, [] (float a, float b, float v) { return juce::jlimit (a, b, v); } };
    if (l == Lauf::kubisch) return { lo, hi, [] (float a, float b, float n) { return a + (b - a) * n * n * n; }, [] (float a, float b, float v) { return std::cbrt ((juce::jlimit (a, b, v) - a) / (b - a)); }, [] (float a, float b, float v) { return juce::jlimit (a, b, v); } };
    return { lo, hi, schritt };
}

/** Baut die Parameterliste eines Geräts. */
struct Bauplan
{
    juce::AudioProcessorValueTreeState::ParameterLayout liste;
    void zahl (const char* id, const char* name, float lo, float hi, float def, const char* einheit, Lauf l = Lauf::gerade, float schritt = 0)
    {
        const String e = T (einheit);
        liste.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id, 1), T (name), bereich (lo, hi, l, schritt), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([e] (float v, int) { return zahlText (v, e); }).withValueFromStringFunction ([e] (const String& t) { return zahlLesen (t, e); })));
    }
    void wahl (const char* id, const char* name, const juce::StringArray& t, int def) { liste.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id, 1), T (name), t, def)); }
    void an (const char* id, const char* name, bool def) { liste.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID (id, 1), T (name), def, juce::AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool b, int) { return b ? "An" : "Aus"; }))); }
    void ganz (const char* id, const char* name, int lo, int hi, int def, std::function<String (int)> text = {})
    {
        auto a = juce::AudioParameterIntAttributes(); if (text) a = a.withStringFromValueFunction ([text] (int v, int) { return text (v); });
        liste.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID (id, 1), T (name), lo, hi, def, a));
    }
};

inline juce::StringArray texte (const std::vector<const char*>& v) { juce::StringArray a; for (auto* s : v) a.add (T (s)); return a; }

struct Werkspreset { const char *name, *gruppe, *daten; };

/** Text, den Oberfläche und Host gleichzeitig anfassen dürfen. */
class Text
{
public:
    Text() = default;
    explicit Text (const String& s) : t (s) {}
    String text() const { const juce::SpinLock::ScopedLockType l (schloss); return t; }
    void operator= (String neu) { const juce::SpinLock::ScopedLockType l (schloss); std::swap (t, neu); }
private:
    mutable juce::SpinLock schloss; String t;
};

//==============================================================================
class Maschine : public juce::AudioProcessor
{
public:
    Maschine (BusesProperties b, const char* n, Bauplan p) : AudioProcessor (b), zustand (*this, &undo, "ZUSTAND", std::move (p.liste)), name (T (n)) {}

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState zustand;
    const String name; Text presetName { T ("Grundstellung") };

    const String getName() const override { return name; }
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {} const String getProgramName (int) override { return {}; } void changeProgramName (int, const String&) override {}
    bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; }

    std::atomic<float>* zeiger (const char* id) { auto* p = zustand.getRawParameterValue (id); jassert (p != nullptr); return p; }

    //---- Zustand ----
    virtual void zusatzSchreiben (juce::ValueTree&) {}
    virtual void zusatzLesen (const juce::ValueTree&) {}
    juce::ValueTree alles() { auto t = zustand.copyState(); t.setProperty ("preset", presetName.text(), nullptr); if (auto z = t.getChildWithName ("ZUSATZ"); z.isValid()) t.removeChild (z, nullptr); juce::ValueTree z ("ZUSATZ"); zusatzSchreiben (z); t.appendChild (z, nullptr); return t; }
    void einsetzen (const juce::ValueTree& t)
    {
        if (! t.hasType (zustand.state.getType())) return;
        auto c = t.createCopy(); const auto z = c.getChildWithName ("ZUSATZ"); if (z.isValid()) c.removeChild (z, nullptr);
        zustand.replaceState (c); presetName = t.getProperty ("preset", presetName.text()).toString(); zusatzLesen (z.isValid() ? z : juce::ValueTree ("ZUSATZ")); gewechselt.sendChangeMessage();
    }
    void getStateInformation (juce::MemoryBlock& m) override
    {
        auto t = alles(); t.setProperty ("skala", skala.load(), nullptr); t.setProperty ("seite", abSeite.load(), nullptr); if (const auto a = holeAndere(); a.isValid()) { juce::ValueTree b ("ANDERE"); b.appendChild (a, nullptr); t.appendChild (b, nullptr); }
        if (auto x = t.createXml()) copyXmlToBinary (*x, m);
    }
    void setStateInformation (const void* d, int n) override
    {
        if (auto x = getXmlFromBinary (d, n))
        {
            auto t = juce::ValueTree::fromXml (*x); if (! t.isValid()) return;
            skala = juce::jlimit (0.5f, 3.0f, (float) t.getProperty ("skala", 1.0f)); abSeite = (int) t.getProperty ("seite", 0);
            if (auto b = t.getChildWithName ("ANDERE"); b.isValid()) { setzeAndere (b.getChild (0).createCopy()); t.removeChild (b, nullptr); }
            einsetzen (t);
        }
    }

    //---- Presets ----
    virtual const std::vector<Werkspreset>& werk() const { static const std::vector<Werkspreset> leer; return leer; }
    virtual int werkZahl() const { return (int) werk().size(); }
    virtual String werkName (int i) const { return T (werk()[(size_t) i].name); }
    virtual String werkGruppe (int i) const { return T (werk()[(size_t) i].gruppe); }
    virtual void werkLaden (int i) { grundstellung(); werteSetzen (T (werk()[(size_t) i].daten)); }
    void grundstellung() { for (auto* p : getParameters()) if (std::abs (p->getValue() - p->getDefaultValue()) > 1e-6f) p->setValueNotifyingHost (p->getDefaultValue()); }
    void werteSetzen (const String& daten)
    {
        for (auto& t : juce::StringArray::fromTokens (daten, " ", ""))
            if (auto* p = zustand.getParameter (t.upToFirstOccurrenceOf ("=", false, false))) p->setValueNotifyingHost (p->convertTo0to1 (t.fromFirstOccurrenceOf ("=", false, false).getFloatValue())); else jassert (t.isEmpty());
    }
    void waehleWerk (int i) { if (! juce::isPositiveAndBelow (i, werkZahl())) return; undo.beginNewTransaction(); werkLaden (i); presetName = werkName (i); gewechselt.sendChangeMessage(); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
    int werkIndex() const { const auto n = presetName.text(); for (int i = 0; i < werkZahl(); ++i) if (werkName (i) == n) return i; return -1; }

    juce::File ordner() const
    {
       #if JUCE_MAC
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support");
       #else
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #endif
        return d.getChildFile ("MUSII").getChildFile ("Maschinenraum").getChildFile (name);
    }
    juce::Array<juce::File> eigene() const { auto a = ordner().findChildFiles (juce::File::findFiles, false, "*.maschine"); a.sort(); return a; }
    bool sichere (const String& n)
    {
        const auto o = ordner(); if (! o.createDirectory()) return false; presetName = n; auto t = alles(); if (auto x = t.createXml()) { const bool ok = x->writeTo (o.getChildFile (juce::File::createLegalFileName (n) + ".maschine")); gewechselt.sendChangeMessage(); return ok; } return false;
    }
    void lade (const juce::File& f) { if (auto x = juce::parseXML (f)) { undo.beginNewTransaction(); auto t = juce::ValueTree::fromXml (*x); t.setProperty ("preset", f.getFileNameWithoutExtension(), nullptr); einsetzen (t); } }

    //---- A/B ----
    void tausche() { auto jetzt = alles(); const auto neu = holeAndere(); setzeAndere (jetzt); abSeite = 1 - abSeite.load(); if (neu.isValid()) einsetzen (neu); }
    void kopiere() { setzeAndere (alles()); }

    std::atomic<float> skala { 1.0f }; std::atomic<int> abSeite { 0 }; juce::ChangeBroadcaster gewechselt;                  // meldet im Hauptfaden: Preset, Seite oder Zustand ist neu
private:
    juce::ValueTree holeAndere() const { const juce::ScopedLock l (andereSchloss); return andere.createCopy(); }
    void setzeAndere (juce::ValueTree t) { const juce::ScopedLock l (andereSchloss); std::swap (andere, t); }
    juce::ValueTree andere; juce::CriticalSection andereSchloss;
    JUCE_DECLARE_NON_COPYABLE (Maschine)
};

//==============================================================================
/** Symboltaste: Pfeile, Rückgängig, Menü. */
class Zeichen : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Art { links, rechts, zurueck, vor, sichern };
    Zeichen (Art a, const String& hilfe) : art (a) { setTooltip (hilfe); setTitle (hilfe); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (farbe::schwarz.withAlpha (isMouseOver() ? 1.0f : 0.86f)); g.fillRoundedRectangle (r, 3); g.setColour (farbe::licht); juce::Path p; const auto c = r.getCentre(); const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.24f;
        if (art == links)  { p.addTriangle (c.x + s * 0.8f, c.y - s, c.x + s * 0.8f, c.y + s, c.x - s * 0.9f, c.y); g.fillPath (p); }
        if (art == rechts) { p.addTriangle (c.x - s * 0.8f, c.y - s, c.x - s * 0.8f, c.y + s, c.x + s * 0.9f, c.y); g.fillPath (p); }
        if (art == zurueck || art == vor)
        {
            const float d = art == vor ? 1.0f : -1.0f; p.addCentredArc (c.x, c.y + s * 0.25f, s, s, 0, -1.9f * d, 1.5f * d * 0.6f, true); juce::Path q;
            q.startNewSubPath (c.x - d * s * 0.95f, c.y + s * 0.9f); q.quadraticTo (c.x - d * s * 0.9f, c.y - s * 0.6f, c.x + d * s * 0.55f, c.y - s * 0.45f); g.strokePath (q, juce::PathStrokeType (1.7f)); juce::Path t; t.addTriangle (c.x + d * s * 0.4f, c.y - s * 1.15f, c.x + d * s * 0.4f, c.y + s * 0.25f, c.x + d * s * 1.3f, c.y - s * 0.45f); g.fillPath (t);
        }
        if (art == sichern) { p.addRectangle (c.x - s, c.y + s * 0.75f, 2 * s, s * 0.35f); p.addRectangle (c.x - s * 0.18f, c.y - s * 1.1f, s * 0.36f, s * 1.1f); p.addTriangle (c.x - s * 0.7f, c.y - s * 0.25f, c.x + s * 0.7f, c.y - s * 0.25f, c.x, c.y + s * 0.5f); g.fillPath (p); }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && klick) klick(); }
    std::function<void()> klick;
private:
    Art art;
};

/** Gehäuse: Signalband mit Name und Presets, Blech mit Schrauben, stufenlos skalierbar. */
class Gehaeuse : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::ChangeListener
{
public:
    static constexpr int kopf = 48;

    Gehaeuse (Maschine& m, const char* unter, Colour a, int w, int h)
        : AudioProcessorEditor (m), geraet (m), akzent (a), breite (w), hoehe (h), untertitel (T (unter)), look (a), blatt (*this)
    {
        setLookAndFeel (&look); addAndMakeVisible (blatt); blatt.setBounds (0, 0, w, h);
        for (auto* c : std::initializer_list<juce::Component*> { &prevB, &nextB, &saveB, &undoB, &redoB, &abB, &copyB, &feld }) blatt.addAndMakeVisible (c);
        const int y = 11, hh = 26; int x = w - 14;
        auto rechts = [&] (juce::Component& c, int ww, int luecke = 4) { x -= ww; c.setBounds (x, y, ww, hh); x -= luecke; };
        rechts (copyB, 44); rechts (abB, 44, 12); rechts (redoB, 26, 2); rechts (undoB, 26, 12); rechts (saveB, 26); rechts (nextB, 26, 2); rechts (feld, 210, 2); rechts (prevB, 26);
        prevB.klick = [this] { blaettere (-1); }; nextB.klick = [this] { blaettere (1); }; undoB.klick = [this] { geraet.undo.undo(); }; redoB.klick = [this] { geraet.undo.redo(); };
        abB.klick = [this] { geraet.tausche(); zeigeSeite(); }; copyB.klick = [this] { geraet.kopiere(); }; saveB.klick = [this] { frageName(); }; feld.klick = [this] { menue(); };
        geraet.gewechselt.addChangeListener (this);
        zeigeSeite();
    }
    ~Gehaeuse() override { geraet.gewechselt.removeChangeListener (this); setLookAndFeel (nullptr); }

    /** Am Ende des Konstruktors der abgeleiteten Klasse aufrufen. */
    void fertig()
    {
        sendLookAndFeelChange();                                   // Zahlenfelder der Regler neu aufbauen, jetzt mit eigener Schrift
        setResizable (true, true); if (auto* c = getConstrainer()) { c->setFixedAspectRatio ((double) breite / hoehe); c->setSizeLimits (breite * 6 / 10, hoehe * 6 / 10, breite * 5 / 2, hoehe * 5 / 2); }
        setSize (juce::roundToInt ((float) breite * geraet.skala), juce::roundToInt ((float) hoehe * geraet.skala));
    }
    void paint (Graphics& g) override { g.fillAll (farbe::blech); }
    void resized() override { const float s = (float) getWidth() / (float) breite; blatt.setTransform (juce::AffineTransform::scale (s)); geraet.skala = s; }

protected:
    virtual void zeichne (Graphics&) {}
    virtual void presetGewechselt() {}

    Maschine& geraet; const Colour akzent; const int breite, hoehe; const String untertitel; Look look;
    struct Blatt : juce::Component { explicit Blatt (Gehaeuse& e) : g (e) { setOpaque (true); } void paint (Graphics& c) override { g.zeichneBlatt (c); } Gehaeuse& g; } blatt;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { feld.repaint(); zeigeSeite(); presetGewechselt(); }

    struct Feld : juce::Component
    {
        explicit Feld (Gehaeuse& e) : g (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (Graphics& c) override { const auto r = getLocalBounds().toFloat().reduced (1); c.setColour (farbe::schwarz); c.fillRoundedRectangle (r, 3); c.setColour (farbe::licht); c.setFont (schrift (16, halbfett)); c.drawFittedText (g.geraet.presetName.text(), getLocalBounds().reduced (10, 0), juce::Justification::centred, 1, 0.7f); }
        void mouseDown (const juce::MouseEvent&) override { if (klick) klick(); }
        std::function<void()> klick; Gehaeuse& g;
    };

    struct NamensFeld : juce::Component
    {
        NamensFeld (Gehaeuse& e) : g (e), ok (T ("Sichern")), weg (T ("Abbrechen"))
        {
            addAndMakeVisible (t); addAndMakeVisible (ok); addAndMakeVisible (weg); t.setFont (schrift (17, mittel)); t.setText (g.geraet.presetName.text(), false); t.selectAll();
            auto s = [this] { const auto n = t.getText().trim(); if (n.isNotEmpty()) g.geraet.sichere (n); schliessen(); }; ok.klick = s; t.onReturnKey = s; weg.klick = [this] { schliessen(); }; t.onEscapeKey = [this] { schliessen(); };
        }
        void schliessen() { juce::MessageManager::callAsync ([s = juce::Component::SafePointer<Gehaeuse> (&g)] { if (s != nullptr) s->namensFeld.reset(); }); }
        void paint (Graphics& c) override { c.fillAll (juce::Colours::black.withAlpha (0.45f)); const auto r = kasten().toFloat(); c.setColour (farbe::blech); c.fillRoundedRectangle (r, 6); c.setColour (farbe::anthrazit); c.drawRoundedRectangle (r, 6, 1.5f); c.setColour (farbe::tinte); c.setFont (schrift (19, fett)); c.drawText (T ("Klang sichern als"), kasten().reduced (18, 12).removeFromTop (24), juce::Justification::centredLeft); }
        void resized() override { auto r = kasten().reduced (18, 12); r.removeFromTop (30); t.setBounds (r.removeFromTop (30)); r.removeFromTop (12); ok.setBounds (r.removeFromRight (100).removeFromTop (28)); r.removeFromRight (8); weg.setBounds (r.removeFromRight (100).removeFromTop (28)); }
        Rectangle<int> kasten() const { return getLocalBounds().withSizeKeepingCentre (360, 136); }
        Gehaeuse& g; juce::TextEditor t; Knopf ok, weg;
    };

    void blaettere (int d) { const int n = geraet.werkZahl(); if (n == 0) return; const int i = geraet.werkIndex(); geraet.waehleWerk (i < 0 ? (d > 0 ? 0 : n - 1) : (i + d + n) % n); }
    void zeigeSeite() { abB.setzeText (geraet.abSeite == 0 ? "A" : "B"); abB.setzeAktiv (geraet.abSeite == 1, farbe::licht); }
    void frageName() { namensFeld = std::make_unique<NamensFeld> (*this); blatt.addAndMakeVisible (*namensFeld); namensFeld->setBounds (blatt.getLocalBounds()); namensFeld->t.grabKeyboardFocus(); }
    void menue()
    {
        juce::PopupMenu m; juce::StringArray gruppen; const int jetzt = geraet.werkIndex(); for (int i = 0; i < geraet.werkZahl(); ++i) gruppen.addIfNotAlreadyThere (geraet.werkGruppe (i));
        for (auto& gr : gruppen) { juce::PopupMenu s; bool drin = false; for (int i = 0; i < geraet.werkZahl(); ++i) if (geraet.werkGruppe (i) == gr) { s.addItem (i + 1, geraet.werkName (i), true, i == jetzt); drin |= i == jetzt; } if (gruppen.size() == 1) m = s; else m.addSubMenu (gr, s, true, nullptr, drin); }
        const auto e = geraet.eigene(); juce::PopupMenu s; for (int i = 0; i < e.size(); ++i) s.addItem (10001 + i, e[i].getFileNameWithoutExtension(), true, e[i].getFileNameWithoutExtension() == geraet.presetName.text());
        m.addSeparator(); m.addSubMenu (T ("Eigene Klänge"), s, ! e.isEmpty()); m.addItem (9001, T ("Sichern als ...")); m.addItem (9002, T ("Ordner öffnen")); m.addItem (9003, T ("Grundstellung"));
        m.setLookAndFeel (&look); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (feld).withMinimumWidth (230).withMaximumNumColumns (4), [safe = juce::Component::SafePointer<Gehaeuse> (this), e] (int r)
        {
            if (safe == nullptr || r == 0) return; auto& g = safe->geraet;
            if (r > 10000) g.lade (e[r - 10001]); else if (r == 9001) safe->frageName(); else if (r == 9002) { g.ordner().createDirectory(); g.ordner().revealToUser(); } else if (r == 9003) { g.undo.beginNewTransaction(); g.grundstellung(); g.presetName = T ("Grundstellung"); g.zusatzLesen (juce::ValueTree ("ZUSATZ")); g.gewechselt.sendChangeMessage(); } else g.waehleWerk (r - 1);
        });
    }
    void zeichneBlatt (Graphics& g)
    {
        static const juce::Image struktur = [] { juce::Image i (juce::Image::ARGB, 512, 256, true); juce::Random r (7); for (int y = 0; y < 256; ++y) { float a = 0; for (int x = 0; x < 512; ++x) { a = a * 0.93f + (r.nextFloat() - 0.5f) * 0.20f; i.setPixelAt (x, y, (a > 0 ? juce::Colours::white : juce::Colours::black).withAlpha (juce::jmin (0.10f, std::abs (a) * 0.12f))); } } return i; }();
        const auto r = blatt.getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (Colour (0xffd4d9d5), 0, kopf, Colour (0xffc3c9c5), 0, r.getBottom(), false)); g.fillAll(); g.setTiledImageFill (struktur, 0, 0, 1.0f); g.fillAll();
        g.setColour (akzent); g.fillRect (r.withHeight ((float) kopf)); g.setColour (juce::Colours::white.withAlpha (0.18f)); g.fillRect (r.withHeight (1.5f)); g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (0.0f, (float) kopf - 1.5f, r.getWidth(), 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.10f)); g.fillRect (0.0f, (float) kopf, r.getWidth(), 3.0f);
        const auto c = farbe::auf (akzent); const auto f = schrift (40, fett); g.setColour (c); g.setFont (f); g.drawText (geraet.name, 16, 1, 260, kopf - 2, juce::Justification::centredLeft); const float w = juce::GlyphArrangement::getStringWidth (f, geraet.name);
        g.setColour (c.withAlpha (0.85f)); g.setFont (schrift (15, mittel)); g.drawText (untertitel, juce::roundToInt (w) + 28, 9, 240, 16, juce::Justification::centredLeft); g.setFont (schrift (11, fett).withExtraKerningFactor (0.12f)); g.drawText (T ("MUSII MASCHINENRAUM"), juce::roundToInt (w) + 28, 25, 240, 13, juce::Justification::centredLeft);
        for (auto p : { std::array<float, 3> { 10, (float) kopf + 11, 0.4f }, { r.getRight() - 10, (float) kopf + 11, 1.9f }, { 10, r.getBottom() - 10, 2.6f } }) zeichneSchraube (g, p[0], p[1], p[2]);
        zeichne (g);
    }

    Zeichen prevB { Zeichen::links, T ("Voriger Klang") }, nextB { Zeichen::rechts, T ("Nächster Klang") }, saveB { Zeichen::sichern, T ("Klang sichern") }, undoB { Zeichen::zurueck, T ("Rückgängig") }, redoB { Zeichen::vor, T ("Wiederholen") };
    Knopf abB { "A", T ("Zwischen zwei Einstellungen A und B umschalten") }, copyB { "A = B", T ("Aktuelle Einstellung auf die andere Seite kopieren") }; Feld feld { *this };
    std::unique_ptr<NamensFeld> namensFeld; juce::TooltipWindow tipp { this, 650 };
};

/** Stereo-Zugriff auf einen Bus, Mono wird verdoppelt. */
struct Spur
{
    float *l = nullptr, *r = nullptr; bool da = false;
    Spur (juce::AudioProcessor& p, juce::AudioBuffer<float>& b, bool ein, int bus)
    {
        if (p.getBusCount (ein) <= bus || p.getChannelCountOfBus (ein, bus) == 0) return;
        auto t = p.getBusBuffer (b, ein, bus); if (t.getNumChannels() == 0) return;
        l = t.getWritePointer (0); r = t.getNumChannels() > 1 ? t.getWritePointer (1) : l; da = true;
    }
};

/** Kräftige Fassung der Signalfarbe für dunkles Glas. */
inline Colour leucht (Colour c) { return Colour::fromHSV (c.getHue(), juce::jmin (0.82f, c.getSaturation()), juce::jmax (0.96f, c.getBrightness()), 1.0f); }

/** Linie mit leichtem Nachleuchten. */
inline void zeichneStrahl (Graphics& g, const juce::Path& p, Colour c, float dicke = 1.8f)
{
    g.setColour (c.withAlpha (0.13f)); g.strokePath (p, juce::PathStrokeType (dicke * 4.0f, juce::PathStrokeType::curved)); g.setColour (c.withAlpha (0.25f)); g.strokePath (p, juce::PathStrokeType (dicke * 2.1f, juce::PathStrokeType::curved));
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (dicke, juce::PathStrokeType::curved));
}

/** Liest Tempo und Position des Hosts. */
struct Takt
{
    double bpm = 130.0, ppq = 0.0; bool laeuft = false;
    void lies (juce::AudioPlayHead* h) { laeuft = false; if (h == nullptr) return; if (const auto p = h->getPosition()) { if (const auto b = p->getBpm(); b && *b > 1.0) bpm = *b; if (const auto q = p->getPpqPosition()) ppq = *q; laeuft = p->getIsPlaying() || p->getIsRecording(); } }
};
} // namespace ui
