// KANTE: Clipper mit fünf Kennlinien, drei Bändern, bis zu 64-facher Überabtastung, True-Peak-Limiter und Lautheitsmessung
#pragma once
#include "../ui/Geraet.h"
#include "../core/mr/clipper.h"
#include "../core/mr/loudness.h"

namespace kante
{
using namespace ui;

struct Punkt { float ein = 0, clip = 0, aus = 0, weg = 0, limiter = 0; };

class Prozessor : public Maschine, private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    static Bauplan plan()
    {
        Bauplan b;
        b.zahl ("eingang", "Eingang", -24, 24, 0, "dB"); b.zahl ("schwelle", "Schwelle", -24, 0, -1, "dB"); b.wahl ("form", "Kennlinie", texte ({ "Hart", "Knie", "Rund", "Stufe", "Röhre" }), 1); b.zahl ("kante", "Weichheit", 0, 1, 0.35f, "%");
        b.an ("baender", "Bänder", false); b.zahl ("f1", "Trennung tief", 40, 600, 120, "Hz", Lauf::log); b.zahl ("f2", "Trennung hoch", 700, 12000, 2500, "Hz", Lauf::log);
        for (int i = 1; i <= 3; ++i) { const char* n[] = { "Bass", "Mitten", "Höhen" }; const String s (i); const String nn = T (n[i - 1]); b.zahl (("drive" + s).toRawUTF8(), (nn + " Drive").toRawUTF8(), 0, 24, 0, "dB"); b.an (("clip" + s).toRawUTF8(), (nn + " Clip").toRawUTF8(), true); b.an (("solo" + s).toRawUTF8(), (nn + " Solo").toRawUTF8(), false); }
        b.wahl ("os", "Überabtastung", texte ({ "1x", "2x", "4x", "8x", "16x", "32x", "64x" }), 3); b.wahl ("filter", "Filter", texte ({ "Schnell", "Linear" }), 0);
        b.an ("limiter", "Limiter", true); b.zahl ("decke", "Decke", -12, 0, -1, "dB"); b.zahl ("zeit", "Rücklauf", 10, 1000, 80, "ms", Lauf::log);
        b.zahl ("ausgang", "Ausgang", -24, 24, 0, "dB"); b.zahl ("mix", "Mischung", 0, 1, 1, "%"); b.an ("delta", "Nur Abfall hören", false); b.an ("gleich", "Gleich laut", false); b.an ("umgehen", "Umgehen", false);
        return b;
    }
    Prozessor() : Maschine (BusesProperties().withInput ("Eingang", juce::AudioChannelSet::stereo(), true).withOutput ("Ausgang", juce::AudioChannelSet::stereo(), true), "KANTE", plan())
    { for (auto* id : ids) p.push_back (zeiger (id)); zustand.addParameterListener ("os", this); zustand.addParameterListener ("filter", this); zustand.addParameterListener ("limiter", this); }
    ~Prozessor() override { zustand.removeParameterListener ("os", this); zustand.removeParameterListener ("filter", this); zustand.removeParameterListener ("limiter", this); cancelPendingUpdate(); }

    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto a = l.getMainOutputChannelSet(); return (a == juce::AudioChannelSet::mono() || a == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == a; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return zustand.getParameter ("umgehen"); }

    void prepareToPlay (double sr, int) override { lufs.prepare (sr); teiler = juce::jmax (1, juce::roundToInt (sr / 400.0)); zaehler = 0; sammel = {}; neuBauen (sr); }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd; const int n = b.getNumSamples(); if (n == 0 || kette == nullptr) return; const Spur s (*this, b, true, 0); if (! s.da) return; auto& [clip, grenze, trocken, vor, hp, v1, v2, w1, w2, ausgleich, um, eTrocken, eNass, fs, pos, latenz, os, filter, limDa] = *kette; einstellen (*kette); if (loeschen.exchange (false)) lufs.reset();
        const bool lim = W (kLimiter) > 0.5f, gl = W (kGleich) > 0.5f; const double kAus = 1 - std::exp (-1.0 / (0.4 * fs));
        for (int i = 0; i < n; ++i)
        {
            const D2 x (s.l[i], s.r[i]); trocken[(size_t) pos] = x; int q = pos - latenz; if (q < 0) q += (int) trocken.size(); const D2 dry = trocken[(size_t) q]; if (++pos >= (int) trocken.size()) pos = 0;
            double weg = 0, red = 0; D2 y = clip.process (x, weg); const double cp = mr::maxAbs (y); if (limDa) { const D2 z = grenze.process (y, red); if (lim) y = z; else red = 0; }
            // Gleich laut: Lautheit von trocken und nass über 400 ms, nur zum Vergleichen
            const D2 a = v2.tick (v1.tick (dry, vor), hp), c = w2.tick (w1.tick (y, vor), hp); eTrocken += (a.l * a.l + a.r * a.r - eTrocken) * kAus; eNass += (c.l * c.l + c.r * c.r - eNass) * kAus;
            if (eTrocken > 1e-7 && eNass > 1e-7) ausgleich.set (gl ? mr::clamp (std::sqrt (eTrocken / eNass), 0.03, 16.0) : 1.0); else if (! gl) ausgleich.set (1.0); y *= D2 (ausgleich.tick());
            const double u = um.tick(); y = y * D2 (1 - u) + dry * D2 (u); lufs.push (y);
            sammel.ein = juce::jmax (sammel.ein, (float) mr::maxAbs (dry)); sammel.clip = juce::jmax (sammel.clip, (float) cp); sammel.aus = juce::jmax (sammel.aus, (float) mr::maxAbs (y)); sammel.weg = juce::jmin (sammel.weg, -(float) std::abs (weg)); sammel.limiter = juce::jmin (sammel.limiter, -(float) std::abs (red));
            if (++zaehler >= teiler) { zaehler = 0; ring.push (sammel); sammel = {}; }
            s.l[i] = (float) y.l; s.r[i] = (float) y.r; if (s.l == s.r) s.l[i] = (float) (0.5 * (y.l + y.r));
        }
        momentan.store ((float) lufs.momentaryLufs()); kurz.store ((float) lufs.shortTermLufs()); gesamt.store ((float) lufs.integratedLufs()); spitze.store ((float) lufs.truePeakDb()); abgleichDb.store ((float) mr::gainToDb (ausgleich.value));
    }
    const std::vector<Werkspreset>& werk() const override
    {
        static const std::vector<Werkspreset> w {
            { "Kick: Kante", "Einzelspur", "eingang=5 schwelle=-1 form=0 kante=0 os=4 limiter=0" }, { "Kick: runder Druck", "Einzelspur", "eingang=6 form=2 kante=0.4 os=3 limiter=0" }, { "Kick: Sub bleibt sauber", "Einzelspur", "eingang=3 baender=1 f1=95 clip1=0 drive2=6 drive3=4 form=1 kante=0.3 os=4 limiter=0" },
            { "Rumpel: Röhre", "Einzelspur", "eingang=8 form=4 kante=0.6 os=3 schwelle=-3 limiter=0" }, { "Bass: Mitten aufreißen", "Einzelspur", "baender=1 f1=110 f2=3000 clip1=0 drive2=10 drive3=6 form=4 kante=0.5 os=4 limiter=0" }, { "Percussion: Spitzen ab", "Einzelspur", "eingang=2 schwelle=-4 form=1 kante=0.2 os=4 limiter=0" }, { "Treppenstufen", "Einzelspur", "eingang=9 form=3 kante=0.7 os=2 limiter=0" },
            { "Drum-Bus: kleben", "Gruppe", "eingang=4 form=2 kante=0.35 os=4 decke=-1 zeit=120" }, { "Drum-Bus: hart", "Gruppe", "eingang=7 form=0 kante=0 os=5 decke=-0.5 zeit=60" }, { "Musik-Bus: Höhen zähmen", "Gruppe", "baender=1 f2=5000 clip1=0 clip2=0 drive3=5 form=2 kante=0.6 os=4" },
            { "Master: durchsichtig", "Master", "eingang=2 schwelle=-1.5 form=1 kante=0.25 os=5 filter=1 decke=-1 zeit=150" }, { "Master: Club laut", "Master", "eingang=5 schwelle=-1.2 form=1 kante=0.15 os=6 decke=-0.8 zeit=70" }, { "Master: drei Bänder", "Master", "eingang=2 baender=1 f1=110 f2=4000 drive1=2 drive2=2 drive3=1.5 form=1 kante=0.3 os=5 decke=-1 zeit=110" }, { "Nur messen", "Master", "schwelle=0 form=0 kante=0 os=0 limiter=0" } };
        return w;
    }
    juce::AudioProcessorEditor* createEditor() override;

    enum { kEingang, kSchwelle, kForm, kKante, kBaender, kF1, kF2, kDrive1, kDrive2, kDrive3, kClip1, kClip2, kClip3, kSolo1, kSolo2, kSolo3, kOs, kFilter, kLimiter, kDecke, kZeit, kAusgang, kMix, kDelta, kGleich, kUmgehen };
    float W (int i) const { return p[(size_t) i]->load (std::memory_order_relaxed); }
    mr::ScopeRing<Punkt, 13> ring; std::atomic<float> momentan { -144 }, kurz { -144 }, gesamt { -144 }, spitze { -144 }, abgleichDb { 0 }; std::atomic<bool> loeschen { false }; double rate() const { return rate_.load() / teiler; }

private:
    using D2 = mr::D2;
    static constexpr const char* ids[] = { "eingang", "schwelle", "form", "kante", "baender", "f1", "f2", "drive1", "drive2", "drive3", "clip1", "clip2", "clip3", "solo1", "solo2", "solo3", "os", "filter", "limiter", "decke", "zeit", "ausgang", "mix", "delta", "gleich", "umgehen" };
    /** Alles, was zu einer Abtastrate und Überabtastung gehört. Wird fertig gebaut und dann in einem Zug getauscht. */
    struct Kette
    {
        mr::MultibandClipper clip; mr::TruePeakLimiter grenze; std::vector<D2> trocken; mr::BiquadCoefs vor, hp; mr::BiquadState<D2> v1, v2, w1, w2; mr::Smoother ausgleich, um; double eTrocken = 0, eNass = 0, fs = 48000; int pos = 0, latenz = 0, os = 0, filter = 0; bool limDa = true;
        Kette (double sr, int stufen, int bauart, bool lim) : vor (mr::design::shelf (false, 1500, 0.7071, 4, sr)), hp (mr::design::highpass (38, 0.5, sr)), fs (sr), os (stufen), filter (bauart), limDa (lim)
        { clip.prepare (sr, stufen, bauart == 1); grenze.prepare (sr, 2.0); latenz = clip.latencySamples() + (lim ? grenze.latencySamples() : 0); trocken.assign ((size_t) latenz + 1, {}); ausgleich.prepare (sr, 120); ausgleich.snap (1); um.prepare (sr, 8); }
    };
    void parameterChanged (const String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override
    {
        if (rate_.load() <= 0) return; { const juce::ScopedLock l (getCallbackLock()); if (kette != nullptr && kette->os == (int) W (kOs) && kette->filter == (int) W (kFilter) && kette->limDa == (W (kLimiter) > 0.5f)) return; } neuBauen (0);
    }
    /** Neue Kette bauen und einhängen. Hauptfaden (Überabtastung gewechselt, sr = 0) und Host (prepareToPlay) dürfen gleichzeitig kommen:
        Gebaut wird ohne Sperre, eingehängt nur, was jünger ist als die laufende Kette. Keine Sperre liegt in einer anderen. */
    void neuBauen (double sr)
    {
        if (sr > 0) rate_ = sr; const int nummer = ++auftrag; auto k = std::make_unique<Kette> (rate_.load(), (int) W (kOs), (int) W (kFilter), W (kLimiter) > 0.5f); k->um.snap (W (kUmgehen) > 0.5f ? 1 : 0);
        { const juce::ScopedLock l (getCallbackLock()); if (nummer < eingehaengt) return; eingehaengt = nummer; latenzJetzt = k->latenz; std::swap (kette, k); }
        for (int v = -1; v != latenzJetzt.load();) { v = latenzJetzt.load(); setLatencySamples (v); }
    }
    void einstellen (Kette& k)
    {
        mr::ClipperParams c; c.inputDb = W (kEingang); c.thresholdDb = W (kSchwelle); c.outputDb = W (kAusgang); c.mix = W (kMix); c.shapeAmount = W (kKante); c.shape = (mr::ClipShape) juce::jlimit (0, 4, (int) W (kForm)); c.multiband = W (kBaender) > 0.5f; c.delta = W (kDelta) > 0.5f; c.f1 = W (kF1); c.f2 = W (kF2);
        for (int i = 0; i < 3; ++i) { c.bandDriveDb[(size_t) i] = W (kDrive1 + i); c.bandClip[(size_t) i] = W (kClip1 + i) > 0.5f; c.bandSolo[(size_t) i] = W (kSolo1 + i) > 0.5f; } k.clip.setParams (c); k.grenze.set (W (kDecke), W (kZeit)); k.um.set (W (kUmgehen) > 0.5f ? 1 : 0);
    }
    std::vector<std::atomic<float>*> p; std::unique_ptr<Kette> kette; std::atomic<int> auftrag { 0 }, latenzJetzt { 0 }; int eingehaengt = 0; std::atomic<double> rate_ { 0 }; mr::LoudnessMeter lufs; int teiler = 120, zaehler = 0; Punkt sammel;
};

//==============================================================================
/** Laufende Wellenform: hell was bleibt, rot was abgeschnitten wird. */
class VerlaufGlas : public Anzeige
{
public:
    VerlaufGlas (Prozessor& q, Colour a) : pr (q), hell (leucht (a)) { punkte.resize (4096); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); auto f = r.reduced (10, 10); const auto rand = f.removeFromRight (30); const float mitte = f.getCentreY(), h = f.getHeight() / 2;
        auto hoch = [&] (float v) { return h * juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (v, -30.0f) + 24.0f) / 30.0f); };
        for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f }) { const float y = hoch (juce::Decibels::decibelsToGain (db)); g.setColour (db == 0.0f ? farbe::rasterHell.brighter (0.2f) : farbe::raster); g.fillRect (f.getX(), mitte - y, f.getWidth(), 1.0f); g.fillRect (f.getX(), mitte + y, f.getWidth(), 1.0f); g.setColour (farbe::lichtLeise); g.setFont (schrift (10, ziffer)); g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (rand.getX(), mitte - y - 6, rand.getWidth() - 2, 12), juce::Justification::centredRight); }
        const int n = juce::jmin (2048, (int) f.getWidth() * 2); pr.ring.latest (punkte.data(), n); const double ein = mr::dbToGain (pr.W (Prozessor::kEingang)); const int w = (int) f.getWidth();
        juce::Path oben, unten, wegO, wegU; auto lege = [&] (juce::Path& p, float vz, const std::function<float (const Punkt&)>& wert, const std::function<float (const Punkt&)>& innen) { for (int x = 0; x <= w; ++x) { float v = 0; for (int k = 0; k < 2; ++k) v = juce::jmax (v, wert (punkte[(size_t) juce::jlimit (0, n - 1, x * 2 + k)])); const juce::Point<float> q (f.getX() + (float) x, mitte + vz * hoch (v)); if (x == 0) p.startNewSubPath (q); else p.lineTo (q); } for (int x = w; x >= 0; --x) { float v = 0; for (int k = 0; k < 2; ++k) v = juce::jmax (v, innen (punkte[(size_t) juce::jlimit (0, n - 1, x * 2 + k)])); p.lineTo (f.getX() + (float) x, mitte + vz * hoch (v)); } p.closeSubPath(); };
        auto null = [] (const Punkt&) { return 0.0f; }; auto rein = [ein] (const Punkt& q) { return (float) (q.ein * ein); }; auto raus = [ein] (const Punkt& q) { return juce::jmin (q.clip, (float) (q.ein * ein)); };
        lege (wegO, -1, rein, raus); lege (wegU, 1, rein, raus); g.setColour (hell.withAlpha (0.95f)); g.fillPath (wegO); g.fillPath (wegU); lege (oben, -1, raus, null); lege (unten, 1, raus, null); g.setColour (farbe::licht.withAlpha (0.62f)); g.fillPath (oben); g.fillPath (unten);
        const float s = hoch (juce::Decibels::decibelsToGain (pr.W (Prozessor::kSchwelle))); g.setColour (hell); const float strich[] = { 5, 4 }; g.drawDashedLine ({ f.getX(), mitte - s, f.getRight(), mitte - s }, strich, 2, 1.2f); g.drawDashedLine ({ f.getX(), mitte + s, f.getRight(), mitte + s }, strich, 2, 1.2f);
    }
private:
    Prozessor& pr; Colour hell; std::vector<Punkt> punkte;
};

/** Kennlinie mit wanderndem Pegelpunkt. Senkrecht ziehen stellt die Schwelle. */
class KennGlas : public Anzeige, public juce::SettableTooltipClient
{
public:
    KennGlas (Prozessor& q, Colour a) : pr (q), hell (leucht (a)) { setTooltip (T ("Senkrecht ziehen stellt die Schwelle")); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); const auto f = r.reduced (10); auto X = [&] (float v) { return f.getX() + f.getWidth() * v / 2.0f; }; auto Y = [&] (float v) { return f.getBottom() - f.getHeight() * v / 1.25f; };
        for (float v : { 0.5f, 1.0f, 1.5f }) { g.setColour (v == 1.0f ? farbe::rasterHell : farbe::raster); g.fillRect (X (v), f.getY(), 1.0f, f.getHeight()); if (v < 1.25f) g.fillRect (f.getX(), Y (v), f.getWidth(), 1.0f); }
        g.setColour (farbe::lichtLeise.withAlpha (0.5f)); g.drawLine (X (0), Y (0), X (1.25f), Y (1.25f), 1.0f); const double th = mr::dbToGain (pr.W (Prozessor::kSchwelle)); const auto form = (mr::ClipShape) (int) pr.W (Prozessor::kForm); auto aus = [&] (double x) { return (float) mr::clipStereo (form, mr::D2 (x), pr.W (Prozessor::kKante), th).l; };
        juce::Path p; for (int i = 0; i <= 120; ++i) { const float x = 2.0f * (float) i / 120; const juce::Point<float> q (X (x), Y (juce::jmin (1.25f, aus (x)))); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } zeichneStrahl (g, p, hell, 2.2f);
        Punkt k[8]; pr.ring.latest (k, 8); float v = 0; for (auto& q : k) v = juce::jmax (v, q.ein); v *= (float) mr::dbToGain (pr.W (Prozessor::kEingang)); halt = juce::jmax (v, halt * 0.90f); const float x = juce::jmin (2.0f, halt); g.setColour (farbe::licht); g.fillEllipse (X (x) - 4, Y (juce::jmin (1.25f, aus (x))) - 4, 8, 8);
    }
    void mouseDown (const juce::MouseEvent&) override { auto* q = pr.zustand.getParameter ("schwelle"); start = pr.W (Prozessor::kSchwelle); q->beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { auto* q = pr.zustand.getParameter ("schwelle"); q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (-24.0f, 0.0f, start - (float) e.getDistanceFromDragStartY() * 0.08f))); }
    void mouseUp (const juce::MouseEvent&) override { pr.zustand.getParameter ("schwelle")->endChangeGesture(); }
private:
    Prozessor& pr; Colour hell; float halt = 0, start = 0;
};

/** Lautheit als große Zahlen, daneben zwei Balken für Clipper und Limiter. Klick setzt zurück. */
class MessGlas : public Anzeige, public juce::SettableTooltipClient
{
public:
    MessGlas (Prozessor& q, Colour a) : Anzeige (20), pr (q), hell (leucht (a)) { setTooltip (T ("Klick setzt Gesamtlautheit und Spitze zurück")); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); zeichneGlas (g, r); auto f = r.reduced (12, 10); auto zahl = [] (float v) { return v < -99 ? T ("−−.−") : String (v, 1).replaceCharacter ('-', 0x2212); };
        auto gr = f.removeFromTop (54); g.setColour (farbe::licht); g.setFont (schrift (42, zifferFett)); g.drawFittedText (zahl (pr.gesamt.load()), gr.toNearestInt().withTrimmedRight (40), juce::Justification::centredLeft, 1, 0.8f); g.setColour (farbe::lichtLeise); g.setFont (schrift (13, halbfett)); const auto e = gr.removeFromRight (44); g.drawText ("LUFS", e.withTrimmedTop (12).withHeight (16), juce::Justification::centredRight); g.drawText (T ("gesamt"), e.withTrimmedTop (28).withHeight (16), juce::Justification::centredRight);
        auto zeile = [&] (const char* n, float v, const char* e, Colour c) { auto z = f.removeFromTop (19); g.setColour (farbe::lichtLeise); g.setFont (schrift (14, mittel)); g.drawText (T (n), z, juce::Justification::centredLeft); g.setColour (c); g.setFont (schrift (13, ziffer)); g.drawText (zahl (v) + e, z, juce::Justification::centredRight); };
        zeile ("Momentan 400 ms", pr.momentan.load(), " LUFS", farbe::licht); zeile ("Kurz 3 s", pr.kurz.load(), " LUFS", farbe::licht); const float tp = pr.spitze.load(); zeile ("Wahre Spitze", tp, " dBTP", tp > 0 ? farbe::warnung.brighter (0.3f) : farbe::licht); f.removeFromTop (6);
        Punkt k[24]; pr.ring.latest (k, 24); float c = 0, l = 0; for (auto& q : k) { c = juce::jmin (c, q.weg); l = juce::jmin (l, q.limiter); } hC = juce::jmin (c, hC + 0.5f); hL = juce::jmin (l, hL + 0.5f);
        auto balken = [&] (const char* n, float db, Colour col) { auto z = f.removeFromTop (18); g.setColour (farbe::lichtLeise); g.setFont (schrift (14, mittel)); g.drawText (T (n), z.removeFromLeft (52), juce::Justification::centredLeft); g.setColour (farbe::licht); g.setFont (schrift (12, ziffer)); g.drawText (String (juce::jmin (0.0f, db), 1).replace ("-0.0", "0.0"), z.removeFromRight (38), juce::Justification::centredRight); const auto b = z.withSizeKeepingCentre (z.getWidth() - 8, 7); g.setColour (farbe::raster); g.fillRect (b); g.setColour (col); g.fillRect (b.withWidth (b.getWidth() * juce::jlimit (0.0f, 1.0f, -db / 12))); };
        balken ("Clipper", hC, hell); balken ("Limiter", hL, farbe::licht);
    }
    void mouseDown (const juce::MouseEvent&) override { pr.loeschen = true; }
private:
    Prozessor& pr; Colour hell; float hC = 0, hL = 0;
};

class Fenster : public Gehaeuse
{
public:
    static constexpr juce::uint32 signal = 0xffb8232a;
    explicit Fenster (Prozessor& q) : Gehaeuse (q, "Clipper und Limiter", Colour (signal), 940, 590), pr (q), verlauf (q, akzent), kenn (q, akzent), mess (q, akzent), form (q.zustand, "form", akzent, T ("Hart schneidet glatt ab, Knie rundet kurz davor, Rund sättigt früh, Stufe knickt zweimal, Röhre ist unsymmetrisch und bringt gerade Obertöne")), os (q.zustand, "os", akzent, T ("Mehr Überabtastung, weniger Spiegelfrequenzen. 8x genügt meist, 32x und 64x für den letzten Export.")), filter (q.zustand, "filter", akzent, T ("Schnell: kaum Latenz. Linear: keine Phasendrehung, dafür mehr Latenz.")),
        baender (q.zustand, "baender", T ("getrennt"), akzent, T ("Bass, Mitten und Höhen einzeln anfahren")), limiter (q.zustand, "limiter", T ("aktiv"), akzent, T ("True-Peak-Limiter mit 2 ms Vorausschau")), delta (q.zustand, "delta", T ("Nur Abfall"), akzent, T ("Zu hören ist nur, was der Clipper wegnimmt")), gleich (q.zustand, "gleich", T ("Gleich laut"), akzent, T ("Gleicht die Lautheit an den Eingang an, damit der Vergleich ehrlich ist. Vor dem Export ausschalten.")), umgehen (q.zustand, "umgehen", T ("Umgehen"), akzent, T ("Original hören, Latenz bleibt ausgeglichen"))
    {
        for (auto* c : std::initializer_list<juce::Component*> { &verlauf, &kenn, &mess, &form, &os, &filter, &baender, &limiter, &delta, &gleich, &umgehen }) blatt.addAndMakeVisible (c);
        verlauf.setBounds (22, 62, 640, 226); kenn.setBounds (22, 312, 196, 176); mess.setBounds (686, 62, 232, 188); form.setBounds (22, 494, 196, 24);
        const int y = 326; regler ("eingang", "Eingang", 250, y, "Mehr Pegel in den Clipper", 84); regler ("schwelle", "Schwelle", 338, y, "Ab hier wird geschnitten", 84); regler ("kante", "Weichheit", 426, y, "Wie früh die Kennlinie zu runden beginnt", 84); regler ("mix", "Mischung", 514, y, "Anteil des bearbeiteten Signals", 72); regler ("ausgang", "Ausgang", 588, y, "Pegel hinter dem Clipper, vor dem Limiter", 72);
        baender.setBounds (252, 456, 78, 22); regler ("f1", "Grenze 1", 244, 484, "Grenze zwischen Bass und Mitten", 48); regler ("f2", "Grenze 2", 296, 484, "Grenze zwischen Mitten und Höhen", 48);
        const char* n[] = { "Bass", "Mitten", "Höhen" }; for (int i = 0; i < 3; ++i) { const int x = 350 + i * 104; const String s (i + 1); regler ("drive" + s, n[i], x, 452, "Pegel in dieses Band, danach wird zurückgeregelt", 60); auto t = std::make_unique<Taster> (q.zustand, "clip" + s, "Clip", akzent, T ("Dieses Band schneiden")), u = std::make_unique<Taster> (q.zustand, "solo" + s, "Solo", akzent, T ("Nur dieses Band hören")); t->setBounds (x + 58, 474, 42, 20); u->setBounds (x + 58, 498, 42, 20); blatt.addAndMakeVisible (*t); blatt.addAndMakeVisible (*u); band.push_back (std::move (t)); band.push_back (std::move (u)); }
        os.setBounds (698, 278, 208, 24); filter.setBounds (698, 306, 208, 22); limiter.setBounds (698, 366, 60, 22); regler ("decke", "Decke", 762, 358, "Wahre Spitze des Ausgangs", 72); regler ("zeit", "Rücklauf", 836, 358, "Erholung des Limiters", 72); gleich.setBounds (698, 478, 100, 26); delta.setBounds (806, 478, 100, 26); umgehen.setBounds (698, 510, 208, 26);
        baender.beiWechsel = [this] (bool) { sichtbar(); }; limiter.beiWechsel = [this] (bool) { sichtbar(); }; sichtbar(); fertig();
    }
    void zeichne (Graphics& g) override
    {
        zeichneFeld (g, { 232, 304, 430, 116 }, T ("CLIPPER")); zeichneFeld (g, { 232, 434, 430, 128 }, T ("BÄNDER")); zeichneFeld (g, { 686, 264, 232, 74 }, T ("ÜBERABTASTUNG")); zeichneFeld (g, { 686, 352, 232, 100 }, T ("LIMITER")); zeichneFeld (g, { 686, 466, 232, 96 }, T ("VERGLEICHEN"));
        g.setColour (farbe::tinteLeise); g.setFont (schrift (13, text)); g.drawText (T ("Kennlinie"), 22, 522, 196, 16, juce::Justification::centredLeft); g.drawText (T ("Oben: hell bleibt, rot fällt weg"), 22, 540, 200, 16, juce::Justification::centredLeft);
    }
private:
    void regler (const String& id, const char* name, int x, int y, const char* hilfe, int w) { alle.push_back (std::make_unique<Regler> (pr.zustand, id, T (name), T (hilfe))); alle.back()->setBounds (x, y, w, w + (w < 50 ? 22 : 8)); blatt.addAndMakeVisible (*alle.back()); }
    void sichtbar() { const bool b = baender.istAn(), l = limiter.istAn(); for (auto& r : alle) { if (r->id.startsWith ("drive") || r->id == "f1" || r->id == "f2") r->setEnabled (b); if (r->id == "decke" || r->id == "zeit") r->setEnabled (l); } for (auto& t : band) { t->setEnabled (b); t->setAlpha (b ? 1.0f : 0.45f); } }
    Prozessor& pr; VerlaufGlas verlauf; KennGlas kenn; MessGlas mess; Leiste form, os, filter; Taster baender, limiter, delta, gleich, umgehen; std::vector<std::unique_ptr<Regler>> alle; std::vector<std::unique_ptr<Taster>> band;
};
inline juce::AudioProcessorEditor* Prozessor::createEditor() { return new Fenster (*this); }
} // namespace kante
