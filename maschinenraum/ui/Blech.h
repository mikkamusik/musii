// Oberfläche der Maschinen: hellgraues Schaltschrankblech, schwarze Drehknöpfe mit gedruckter Skala, dunkles Messglas
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Schriften.h"

namespace ui
{
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String;

inline String T (const char* utf8) { return String::fromUTF8 (utf8); }

namespace farbe
{
    const Colour blech { 0xffcbd0cc }, blechHell { 0xffdde1dd }, blechDunkel { 0xffb3b9b5 }, linie { 0xff919995 },
                 tinte { 0xff20262a }, tinteLeise { 0xff56605c }, schwarz { 0xff181c1e }, anthrazit { 0xff383e42 },
                 glas { 0xff0b1110 }, raster { 0xff1c2725 }, rasterHell { 0xff2c3b38 }, licht { 0xffe6eee9 }, lichtLeise { 0xff869490 }, warnung { 0xffd8382e };
    inline Colour auf (Colour c) { return c.getPerceivedBrightness() > 0.62f ? tinte : juce::Colours::white; }
}

enum Schnitt { mittel, halbfett, fett, text, ziffer, zifferFett };

inline juce::Font schrift (float h, Schnitt s = halbfett)
{
    struct Satz
    {
        juce::Typeface::Ptr t[6];
        Satz()
        {
            using namespace BinaryData; auto l = [] (const void* d, int n) { return juce::Typeface::createSystemTypefaceFor (d, (size_t) n); };
            t[0] = l (BarlowCondensedMedium_ttf, BarlowCondensedMedium_ttfSize); t[1] = l (BarlowCondensedSemiBold_ttf, BarlowCondensedSemiBold_ttfSize); t[2] = l (BarlowCondensedBold_ttf, BarlowCondensedBold_ttfSize);
            t[3] = l (BarlowMedium_ttf, BarlowMedium_ttfSize); t[4] = l (MaschinenZahlRegular_ttf, MaschinenZahlRegular_ttfSize); t[5] = l (MaschinenZahlBold_ttf, MaschinenZahlBold_ttfSize);
        }
    };
    static const Satz satz;
    return juce::Font (juce::FontOptions (satz.t[s]).withHeight (h));
}

/** Großbuchstaben samt Umlauten, unabhängig von der Spracheinstellung des Systems. */
inline String gross (const String& s) { return s.toUpperCase().replace (T ("ä"), T ("Ä")).replace (T ("ö"), T ("Ö")).replace (T ("ü"), T ("Ü")); }

//==============================================================================
/** Vertieftes, dunkles Messglas. */
inline void zeichneGlas (Graphics& g, Rectangle<float> r, float rund = 5.0f)
{
    g.setColour (farbe::blechHell); g.fillRoundedRectangle (r.translated (0, 1.0f), rund + 1);
    g.setColour (farbe::schwarz); g.fillRoundedRectangle (r, rund);
    g.setColour (farbe::glas); g.fillRoundedRectangle (r.reduced (1.5f), rund - 1);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0, r.getY(), juce::Colours::transparentBlack, 0, r.getY() + 14, false));
    g.fillRoundedRectangle (r.reduced (1.5f), rund - 1);
}

/** Gruppe: Linie mit eingelassener Beschriftung. */
inline void zeichneFeld (Graphics& g, Rectangle<float> r, const String& titel, Colour akzent = {})
{
    const auto f = schrift (14.0f, fett); const float w = titel.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (f, titel) + (akzent.isTransparent() ? 10.0f : 22.0f);
    juce::Path p; const float x = r.getX(), y = r.getY(), R = r.getRight(), B = r.getBottom(), c = 5.0f;
    p.startNewSubPath (x + 10 + w, y); p.lineTo (R - c, y); p.quadraticTo (R, y, R, y + c); p.lineTo (R, B - c); p.quadraticTo (R, B, R - c, B); p.lineTo (x + c, B); p.quadraticTo (x, B, x, B - c); p.lineTo (x, y + c); p.quadraticTo (x, y, x + c, y); if (w > 0) p.lineTo (x + 8, y);
    g.setColour (farbe::blechHell); g.strokePath (p, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0, 1));
    g.setColour (farbe::linie); g.strokePath (p, juce::PathStrokeType (1.0f));
    if (w <= 0) return;
    float tx = x + 13;
    if (! akzent.isTransparent()) { g.setColour (akzent); g.fillRect (tx, y - 4.0f, 8.0f, 8.0f); tx += 12; }
    g.setColour (farbe::tinte); g.setFont (f); g.drawText (titel, Rectangle<float> (tx, y - 9, w + 20, 18), juce::Justification::centredLeft, false);
}

inline void zeichneSchraube (Graphics& g, float x, float y, float winkel)
{
    const Rectangle<float> r (x - 5, y - 5, 10, 10);
    g.setColour (farbe::blechHell); g.fillEllipse (r.translated (0, 1)); g.setColour (Colour (0xff9aa29e)); g.fillEllipse (r);
    g.setGradientFill (juce::ColourGradient (Colour (0xffc4cac6), x, y - 5, Colour (0xff8b938f), x, y + 5, false)); g.fillEllipse (r.reduced (1));
    g.setColour (Colour (0xff4b5350)); juce::Path p; p.addRectangle (-3.6f, -0.7f, 7.2f, 1.4f); g.fillPath (p, juce::AffineTransform::rotation (winkel).translated (x, y));
}

//==============================================================================
class Look : public juce::LookAndFeel_V4
{
public:
    Colour akzent;
    explicit Look (Colour a) : akzent (a)
    {
        setDefaultSansSerifTypeface (schrift (14, mittel).getTypefacePtr());
        setColour (juce::PopupMenu::backgroundColourId, farbe::anthrazit); setColour (juce::PopupMenu::textColourId, farbe::licht); setColour (juce::PopupMenu::headerTextColourId, farbe::lichtLeise);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, a); setColour (juce::PopupMenu::highlightedTextColourId, farbe::auf (a));
        setColour (juce::TooltipWindow::backgroundColourId, farbe::schwarz); setColour (juce::TooltipWindow::textColourId, farbe::licht); setColour (juce::TooltipWindow::outlineColourId, farbe::schwarz);
        setColour (juce::Slider::textBoxTextColourId, farbe::tinte); setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack); setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack); setColour (juce::Slider::textBoxHighlightColourId, a.withAlpha (0.4f));
        setColour (juce::TextEditor::backgroundColourId, farbe::blechHell); setColour (juce::TextEditor::textColourId, farbe::tinte); setColour (juce::TextEditor::highlightColourId, a.withAlpha (0.4f)); setColour (juce::TextEditor::highlightedTextColourId, farbe::tinte); setColour (juce::TextEditor::focusedOutlineColourId, a); setColour (juce::TextEditor::outlineColourId, farbe::linie);
        setColour (juce::CaretComponent::caretColourId, farbe::tinte); setColour (juce::Label::textWhenEditingColourId, farbe::tinte);
        setColour (juce::AlertWindow::backgroundColourId, farbe::blech); setColour (juce::AlertWindow::textColourId, farbe::tinte); setColour (juce::AlertWindow::outlineColourId, farbe::anthrazit);
        setColour (juce::TextButton::buttonColourId, farbe::blechHell); setColour (juce::TextButton::textColourOffId, farbe::tinte); setColour (juce::ScrollBar::thumbColourId, farbe::lichtLeise);
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    }

    juce::Font getPopupMenuFont() override { return schrift (17.0f, mittel); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return schrift (12, ziffer); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return schrift (16, halbfett); }

    /** Text und Rahmen so, dass Umlaute und kleine Größen lesbar bleiben. */
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const float d = (float) juce::jmin (w, h), cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f, r = d * 0.5f; const bool on = s.isEnabled();
        const float zero = (float) (double) s.getProperties().getWithDefault ("null", 0.0), kr = r * 0.70f;
        // Skala: Striche bis zum eingestellten Wert leuchten in der Signalfarbe
        const int n = d > 52 ? 40 : 30; const Colour hot = akzent.getPerceivedBrightness() > 0.62f ? akzent.darker (0.12f) : akzent;
        for (int i = 0; i <= n; ++i)
        {
            const float t = (float) i / (float) n, a = a0 + t * (a1 - a0), lo = juce::jmin (zero, pos), hi = juce::jmax (zero, pos); const bool major = i % (n / 10) == 0, lit = on && t >= lo - 0.001f && t <= hi + 0.001f && hi - lo > 0.004f;
            const float r0 = r * 0.80f, r1 = r * (major ? 0.97f : 0.90f); const juce::Point<float> u (std::sin (a), -std::cos (a));
            g.setColour (lit ? hot : farbe::tinteLeise.withAlpha (on ? (major ? 0.85f : 0.45f) : 0.25f)); g.drawLine (cx + u.x * r0, cy + u.y * r0, cx + u.x * r1, cy + u.y * r1, lit ? 1.9f : major ? 1.3f : 1.0f);
        }
        const Rectangle<float> k (cx - kr, cy - kr, 2 * kr, 2 * kr);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.42f), cx, cy + kr * 0.4f, juce::Colours::transparentBlack, cx, cy + kr * 1.35f, true)); g.fillEllipse (k.translated (0, kr * 0.16f).expanded (kr * 0.10f));
        g.setGradientFill (juce::ColourGradient (Colour (0xff474e52), cx, k.getY(), Colour (0xff15181a), cx, k.getBottom(), false)); g.fillEllipse (k);
        // Griffrillen
        g.setColour (juce::Colours::black.withAlpha (0.35f)); const float va = a0 + pos * (a1 - a0);
        for (int i = 0; i < 24; ++i) { const float a = va + (float) i * juce::MathConstants<float>::twoPi / 24; g.drawLine (cx + std::sin (a) * kr * 0.84f, cy - std::cos (a) * kr * 0.84f, cx + std::sin (a) * kr * 0.985f, cy - std::cos (a) * kr * 0.985f, kr * 0.07f); }
        const auto c = k.reduced (kr * 0.20f); g.setGradientFill (juce::ColourGradient (Colour (0xff33393c), cx, c.getY(), Colour (0xff22272a), cx, c.getBottom(), false)); g.fillEllipse (c);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawEllipse (c.reduced (0.5f), 1.0f);
        juce::Path z; z.addRoundedRectangle (-kr * 0.065f, -kr * 0.96f, kr * 0.13f, kr * 0.66f, kr * 0.05f);
        g.setColour (on ? (akzent.getPerceivedBrightness() < 0.35f ? akzent.brighter (0.9f) : akzent) : farbe::lichtLeise); g.fillPath (z, juce::AffineTransform::rotation (va).translated (cx, cy));
    }

    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, const juce::Slider::SliderStyle st, juce::Slider& s) override
    {
        const bool v = st == juce::Slider::LinearVertical; auto r = Rectangle<int> (x, y, w, h).toFloat();
        auto t = v ? r.withSizeKeepingCentre (6, r.getHeight()) : r.withSizeKeepingCentre (r.getWidth(), 6);
        g.setColour (farbe::blechHell); g.fillRoundedRectangle (t.translated (0, 1), 3); g.setColour (farbe::schwarz); g.fillRoundedRectangle (t, 3);
        g.setColour (s.isEnabled() ? akzent : farbe::lichtLeise); g.fillRoundedRectangle (v ? t.withTop (pos).reduced (1) : t.withRight (pos).reduced (1), 2);
        const auto k = v ? Rectangle<float> (r.getCentreX() - 13, pos - 7, 26, 14) : Rectangle<float> (pos - 6, r.getCentreY() - 10, 12, 20);
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (k.translated (0, 2), 3); g.setGradientFill (juce::ColourGradient (Colour (0xff4a5155), 0, k.getY(), Colour (0xff1a1e20), 0, k.getBottom(), false)); g.fillRoundedRectangle (k, 3);
        g.setColour (juce::Colours::white); if (v) g.fillRect (k.getX() + 3, k.getCentreY() - 0.75f, k.getWidth() - 6, 1.5f); else g.fillRect (k.getCentreX() - 0.75f, k.getY() + 3, 1.5f, k.getHeight() - 6);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s); l->setFont (schrift (11.0f, ziffer)); l->setJustificationType (juce::Justification::centred); l->setMinimumHorizontalScale (0.8f); l->setBorderSize ({ 0, 0, 0, 0 }); return l;
    }
    juce::Label* createLabel() { return nullptr; }
    void drawLabel (Graphics& g, juce::Label& l) override
    {
        if (l.isBeingEdited()) return;
        g.setColour (l.findColour (juce::Label::textColourId).withMultipliedAlpha (l.isEnabled() ? 1.0f : 0.4f)); g.setFont (l.getFont()); g.drawFittedText (l.getText(), l.getLocalBounds(), l.getJustificationType(), 1, 0.7f);
    }

    void drawPopupMenuBackground (Graphics& g, int w, int h) override { g.fillAll (farbe::anthrazit); g.setColour (akzent); g.fillRect (0, 0, 3, h); juce::ignoreUnused (w); }
    void drawTooltip (Graphics& g, const String& t, int w, int h) override
    {
        g.fillAll (farbe::schwarz); g.setColour (akzent); g.fillRect (0, 0, 3, h); layout (t).draw (g, Rectangle<int> (w, h).toFloat().reduced (10, 6).withTrimmedLeft (3));
    }
    Rectangle<int> getTooltipBounds (const String& t, juce::Point<int> p, Rectangle<int> parent) override
    {
        const auto l = layout (t); const int w = (int) std::ceil (l.getWidth()) + 26, h = (int) std::ceil (l.getHeight()) + 13;
        return Rectangle<int> (p.x > parent.getCentreX() ? p.x - (w + 12) : p.x + 20, p.y > parent.getCentreY() ? p.y - (h + 6) : p.y + 14, w, h).constrainedWithin (parent);
    }

private:
    static juce::TextLayout layout (const String& t) { juce::AttributedString s; s.setJustification (juce::Justification::centredLeft); s.append (t, schrift (14.0f, text), farbe::licht); juce::TextLayout l; l.createLayoutWithBalancedLineLengths (s, 300.0f); return l; }
};

//==============================================================================
/** Drehknopf mit Beschriftung und Zahlenfeld, fest an einen Host-Parameter gebunden. */
class Regler : public juce::Component
{
public:
    Regler (juce::AudioProcessorValueTreeState& s, const String& paramId, const String& label, const String& hilfe = {}, float nullpunkt = -1.0f)
        : id (paramId), name (label), param (*s.getParameter (paramId))
    {
        dreh.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); dreh.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 14); dreh.setMouseDragSensitivity (210);
        dreh.getProperties().set ("null", nullpunkt >= 0 ? (double) nullpunkt : param.getNormalisableRange().start < 0 ? (double) param.convertTo0to1 (0.0f) : 0.0);
        dreh.setTooltip (hilfe); dreh.setTitle (label); addAndMakeVisible (dreh);
        an = std::make_unique<juce::SliderParameterAttachment> (param, dreh, s.undoManager);
        dreh.setPopupMenuEnabled (false);
    }
    void paint (Graphics& g) override { g.setColour (farbe::tinte.withAlpha (isEnabled() ? 1.0f : 0.4f)); g.setFont (schrift (14.0f, halbfett)); g.drawFittedText (name, getLocalBounds().removeFromTop (15), juce::Justification::centred, 1, 0.75f); }
    void resized() override { auto r = getLocalBounds(); r.removeFromTop (15); dreh.setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 13); dreh.setBounds (r); }
    void enablementChanged() override { repaint(); }
    void setzeName (const String& n) { if (n != name) { name = n; dreh.setTitle (n); repaint(); } }

    const String id; juce::Slider dreh;
protected:
    String name; juce::RangedAudioParameter& param; std::unique_ptr<juce::SliderParameterAttachment> an;
};

/** Taster mit Lampe für An/Aus-Parameter. */
class Taster : public juce::Component, public juce::SettableTooltipClient
{
public:
    Taster (juce::AudioProcessorValueTreeState& s, const String& id, const String& label, Colour a, const String& hilfe = {})
        : name (label), farbeAn (a), at (*s.getParameter (id), [this] (float v) { an = v > 0.5f; repaint(); if (beiWechsel) beiWechsel (an); }, s.undoManager) { setTooltip (hilfe); setTitle (label); at.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); const bool u = isMouseOver();
        g.setColour (farbe::schwarz); g.fillRoundedRectangle (r, 3); auto k = r.reduced (1.5f); if (! an) k = k.withTrimmedBottom (1.5f);
        g.setGradientFill (juce::ColourGradient (an ? Colour (0xff23292b) : Colour (u ? 0xff4c5458 : 0xff434a4e), 0, k.getY(), an ? Colour (0xff2d3437) : Colour (0xff32383b), 0, k.getBottom(), false)); g.fillRoundedRectangle (k, 2.5f);
        const bool text = name.isNotEmpty(); const auto l = text ? Rectangle<float> (k.getX() + 5, k.getCentreY() - 4, 5, 8) : k.withSizeKeepingCentre (8, 8);
        if (an) { g.setColour (farbeAn.withAlpha (0.35f)); g.fillRoundedRectangle (l.expanded (2.5f), 3); } g.setColour (an ? farbeAn.brighter (0.25f) : Colour (0xff1a1e20)); g.fillRoundedRectangle (l, 1.5f);
        if (text) { g.setColour (an ? juce::Colours::white : farbe::licht.withAlpha (0.8f)); g.setFont (schrift (juce::jmin (14.0f, r.getHeight() * 0.68f), halbfett)); g.drawFittedText (name, k.withTrimmedLeft (13).toNearestInt(), juce::Justification::centred, 1, 0.75f); }
    }
    void mouseDown (const juce::MouseEvent&) override { if (isEnabled()) at.setValueAsCompleteGesture (an ? 0.0f : 1.0f); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    bool istAn() const { return an; }
    std::function<void (bool)> beiWechsel;
private:
    String name; Colour farbeAn; bool an = false; juce::ParameterAttachment at;
};

/** Reihe von Tasten für Auswahl-Parameter. */
class Leiste : public juce::Component, public juce::SettableTooltipClient
{
public:
    Leiste (juce::AudioProcessorValueTreeState& s, const String& id, Colour a, const String& hilfe = {}, juce::StringArray texte = {}, int zeilen = 1)
        : farbeAn (a), reihen (zeilen), eintraege (texte), at (*s.getParameter (id), [this] (float v) { wahl = juce::roundToInt (v); repaint(); if (beiWechsel) beiWechsel (wahl); }, s.undoManager)
    { if (eintraege.isEmpty()) eintraege = s.getParameter (id)->getAllValueStrings(); setTooltip (hilfe); at.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (Graphics& g) override
    {
        g.setColour (farbe::schwarz); g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.5f);
        for (int i = 0; i < eintraege.size(); ++i)
        {
            const auto k = feld (i).reduced (1.5f); const bool a = i == wahl;
            if (a) g.setColour (farbeAn); else g.setGradientFill (juce::ColourGradient (Colour (i == ueber ? 0xff4c5458 : 0xff3f464a), 0, k.getY(), Colour (0xff30363a), 0, k.getBottom(), false));
            g.fillRoundedRectangle (k, 2.5f); g.setColour (a ? farbe::auf (farbeAn) : farbe::licht.withAlpha (0.85f)); g.setFont (schrift (juce::jmin (14.0f, k.getHeight() * 0.78f), halbfett)); g.drawFittedText (eintraege[i], k.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { if (const int i = index (e.position); i >= 0 && isEnabled()) at.setValueAsCompleteGesture ((float) i); }
    void mouseMove (const juce::MouseEvent& e) override { const int i = index (e.position); if (i != ueber) { ueber = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { ueber = -1; repaint(); }
    int gewaehlt() const { return wahl; }
    std::function<void (int)> beiWechsel;
private:
    int spalten() const { return (eintraege.size() + reihen - 1) / reihen; }
    Rectangle<float> feld (int i) const { const float w = (float) getWidth() / (float) spalten(), h = (float) getHeight() / (float) reihen; return { w * (float) (i % spalten()), h * (float) (i / spalten()), w, h }; }
    int index (juce::Point<float> p) const { for (int i = 0; i < eintraege.size(); ++i) if (feld (i).contains (p)) return i; return -1; }
    Colour farbeAn; int reihen, wahl = 0, ueber = -1; juce::StringArray eintraege; juce::ParameterAttachment at;
};

/** Aufklappliste im dunklen Feld. */
class Liste : public juce::Component, public juce::SettableTooltipClient
{
public:
    Liste (juce::AudioProcessorValueTreeState& s, const String& id, const String& label = {}, const String& hilfe = {}, std::function<juce::StringArray()> dynamisch = {})
        : name (label), param (*s.getParameter (id)), holen (std::move (dynamisch)), at (param, [this] (float v) { wahl = juce::roundToInt (v); repaint(); if (beiWechsel) beiWechsel (wahl); }, s.undoManager)
    { setTooltip (hilfe); setTitle (label); at.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    juce::StringArray texte() const { return holen ? holen() : param.getAllValueStrings(); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); if (name.isNotEmpty()) { g.setColour (farbe::tinte.withAlpha (isEnabled() ? 1.0f : 0.4f)); g.setFont (schrift (14, halbfett)); g.drawText (name, r.removeFromTop (15), juce::Justification::centred); }
        zeichneGlas (g, r.withTrimmedBottom (1), 3.5f); const auto t = texte(); g.setColour (farbe::licht.withAlpha (isEnabled() ? 1.0f : 0.4f)); g.setFont (schrift (juce::jmin (15.0f, r.getHeight() * 0.72f), halbfett)); g.drawFittedText (t[juce::jlimit (0, juce::jmax (0, t.size() - 1), wahl - versatz())], r.reduced (7, 0).withTrimmedRight (9).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        juce::Path p; const float x = r.getRight() - 11, y = r.getCentreY(); p.addTriangle (x - 3.5f, y - 2, x + 3.5f, y - 2, x, y + 3); g.setColour (farbe::lichtLeise); g.fillPath (p);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        if (! isEnabled()) return;
        juce::PopupMenu m; const auto t = texte(); for (int i = 0; i < t.size(); ++i) m.addItem (i + 1, t[i], true, i == wahl - versatz());
        m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()).withMaximumNumColumns (3), [safe = juce::Component::SafePointer<Liste> (this)] (int r) { if (safe != nullptr && r > 0) safe->at.setValueAsCompleteGesture ((float) (r - 1 + safe->versatz())); });
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (! isEnabled() || std::abs (w.deltaY) < 0.02f) return; const auto now = juce::Time::getMillisecondCounter(); if (now - zuletzt < 90) return; zuletzt = now; at.setValueAsCompleteGesture ((float) juce::jlimit (versatz(), versatz() + texte().size() - 1, wahl + (w.deltaY > 0 ? -1 : 1))); }
    std::function<void (int)> beiWechsel;
    int gewaehlt() const { return wahl; }
private:
    int versatz() const { return juce::roundToInt (param.getNormalisableRange().start); }
    String name; juce::RangedAudioParameter& param; int wahl = 0; juce::uint32 zuletzt = 0; std::function<juce::StringArray()> holen; juce::ParameterAttachment at;
};

/** Einfacher Druckknopf ohne Parameter. */
class Knopf : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Knopf (const String& t, const String& hilfe = {}) : name (t) { setTooltip (hilfe); setTitle (t); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (farbe::schwarz); g.fillRoundedRectangle (r, 3); auto k = r.reduced (1.5f); if (! unten) k = k.withTrimmedBottom (1.5f);
        if (aktiv) g.setColour (farbeAn); else g.setGradientFill (juce::ColourGradient (Colour (isMouseOver() ? 0xff4c5458 : 0xff434a4e), 0, k.getY(), Colour (0xff32383b), 0, k.getBottom(), false)); g.fillRoundedRectangle (k, 2.5f);
        g.setColour ((aktiv ? farbe::auf (farbeAn) : farbe::licht).withAlpha (isEnabled() ? 1.0f : 0.4f)); g.setFont (schrift (juce::jmin (15.0f, r.getHeight() * 0.7f), halbfett)); g.drawFittedText (name, k.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.75f);
    }
    void mouseDown (const juce::MouseEvent&) override { unten = isEnabled(); repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { const bool los = unten && getLocalBounds().contains (e.getPosition()); unten = false; repaint(); if (los && klick) klick(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void setzeAktiv (bool a, Colour c) { if (a != aktiv || c != farbeAn) { aktiv = a; farbeAn = c; repaint(); } }
    void setzeText (const String& t) { if (t != name) { name = t; repaint(); } }
    std::function<void()> klick;
private:
    String name; bool unten = false, aktiv = false; Colour farbeAn;
};

/** Anzeige, die sich mit fester Bildrate auffrischt. */
class Anzeige : public juce::Component, private juce::Timer
{
public:
    explicit Anzeige (int hz = 30) { startTimerHz (hz); }
    virtual void auffrischen() { repaint(); }
private:
    void timerCallback() override { if (isShowing()) auffrischen(); }
};
} // namespace ui
