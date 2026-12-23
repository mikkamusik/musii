// Prüfstand: füttert jede Maschine mit Testmusik, misst sie und fotografiert die Oberfläche.
// Aufruf: Pruefstand <Ausgabeordner> [NAME ...] [--nur-messen] [--nur-bilder] [--nur-faeden=Sekunden] [--skala=1.5]
#include <iostream>
#include <map>
#include <set>
#if MR_MIT_SOG
 #include "../plugins/Sog.h"
#endif
#if MR_MIT_KANTE
 #include "../plugins/Kante.h"
#endif
#if MR_MIT_LOT
 #include "../plugins/Lot.h"
#endif
#if MR_MIT_WALZE
 #include "../plugins/Walze.h"
#endif
#if MR_MIT_HALLE
 #include "../plugins/Halle.h"
#endif
#if MR_MIT_STROM
 #include "../plugins/Strom.h"
#endif

using juce::String;

struct Kopf : juce::AudioPlayHead
{
    double bpm = 130, ppq = 0; bool laeuft = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (laeuft); p.setTimeInSamples ((juce::int64) (ppq * 60.0 / bpm * 48000.0)); return p; }
};

/** Testmusik: Kick auf jedem Viertel, Bass auf E1/Offbeat, Hats, Mollakkord. */
struct Musik
{
    double t = 0; juce::Random z { 5 }; float hp = 0;
    void rechne (float* kick, float* bass, float* rest, int n, double fs, double bpm)
    {
        for (int i = 0; i < n; ++i, t += 1.0 / fs)
        {
            const double beat = t * bpm / 60.0, b = beat - std::floor (beat), tk = b * 60.0 / bpm, ph = 41.2 * tk + 3.4 * (1 - std::exp (-tk / 0.022)); kick[i] = (float) (0.9 * std::sin (juce::MathConstants<double>::twoPi * ph) * std::exp (-tk / 0.14));
            const double s = beat * 4, sf = s - std::floor (s), te = sf * 15.0 / bpm; double saw = 0; for (int h = 1; h < 18; ++h) saw += std::sin (juce::MathConstants<double>::twoPi * 41.2 * h * t) / h * std::exp (-te * h * 2.2); bass[i] = (float) (0.33 * saw);
            const double o = beat * 2, of = o - std::floor (o), to = of * 30.0 / bpm; const float w = z.nextFloat() * 2 - 1; hp += 0.35f * (w - hp); const float hat = ((int) o % 2 == 1 ? 0.22f : 0.05f) * (w - hp) * (float) std::exp (-to / 0.03); double a = 0; for (double f : { 164.81, 196.0, 246.94 }) for (int h = 1; h < 7; ++h) a += std::sin (juce::MathConstants<double>::twoPi * f * h * t) / (h * 1.4); rest[i] = hat + (float) (0.045 * a);
        }
    }
};

static std::map<String, std::function<std::unique_ptr<ui::Maschine>()>> geraete()
{
    std::map<String, std::function<std::unique_ptr<ui::Maschine>()>> m;
   #if MR_MIT_SOG
    m["SOG"] = [] { return std::make_unique<sog::Prozessor>(); };
   #endif
   #if MR_MIT_KANTE
    m["KANTE"] = [] { return std::make_unique<kante::Prozessor>(); };
   #endif
   #if MR_MIT_LOT
    m["LOT"] = [] { return std::make_unique<lot::Prozessor>(); };
   #endif
   #if MR_MIT_WALZE
    m["WALZE"] = [] { return std::make_unique<walze::Prozessor>(); };
   #endif
   #if MR_MIT_HALLE
    m["HALLE"] = [] { return std::make_unique<halle::Prozessor>(); };
   #endif
   #if MR_MIT_STROM
    m["STROM"] = [] { return std::make_unique<strom::Prozessor>(); };
   #endif
    return m;
}

struct Lauf
{
    ui::Maschine& m; Kopf kopf; Musik musik; double fs = 48000; int block = 256; juce::AudioBuffer<float> puffer; std::vector<float> k, b, r; double spitze = 0, last = 0, sekunden = 0; bool kaputt = false; bool nurBass = false, klein = false; std::vector<float> aufnahme; juce::MidiBuffer midi; int noten = 0;
    explicit Lauf (ui::Maschine& q, double sr = 48000, int bl = 256) : m (q), fs (sr), block (bl)
    {
        m.setPlayHead (&kopf); m.setRateAndBufferSizeDetails (fs, block); m.prepareToPlay (fs, block); puffer.setSize (juce::jmax (m.getTotalNumInputChannels(), m.getTotalNumOutputChannels()), block); k.resize ((size_t) block); b = r = k;
    }
    void rechne (double sek, bool aufnehmen = false)
    {
        const int bl = (int) (sek * fs / block);
        for (int i = 0; i < bl; ++i)
        {
            puffer.clear(); musik.rechne (k.data(), b.data(), r.data(), block, fs, kopf.bpm); const bool effekt = m.getMainBusNumInputChannels() > 0;
            if (effekt) for (int c = 0; c < juce::jmin (2, puffer.getNumChannels()); ++c) for (int x = 0; x < block; ++x) puffer.setSample (c, x, nurBass ? b[(size_t) x] : (klein ? 0.25f : 0.8f) * (k[(size_t) x] + b[(size_t) x] + r[(size_t) x]));
            if (effekt && m.getBusCount (true) > 1) for (int c = 2; c < puffer.getNumChannels(); ++c) puffer.copyFrom (c, 0, k.data(), block);
            const auto t0 = juce::Time::getHighResolutionTicks(); m.processBlock (puffer, midi); last += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0); sekunden += block / fs; for (const auto e : midi) if (e.getMessage().isNoteOn()) ++noten; midi.clear();
            for (int c = 0; c < juce::jmin (2, m.getMainBusNumOutputChannels()); ++c) for (int x = 0; x < block; ++x) { const float v = puffer.getSample (c, x); if (! std::isfinite (v)) kaputt = true; spitze = juce::jmax (spitze, (double) std::abs (v)); if (aufnehmen && c == 0) aufnahme.push_back (v); }
            kopf.ppq += block / fs * kopf.bpm / 60;
        }
    }
};

static void pumpen (int ms) { const auto ende = juce::Time::getMillisecondCounter() + (juce::uint32) ms; while (juce::Time::getMillisecondCounter() < ende) juce::MessageManager::getInstance()->runDispatchLoopUntil (5); }

int fehler = 0;
static void pruefe (bool ok, const String& t) { std::cout << (ok ? "  ok   " : "  FEHL ") << t << std::endl; if (! ok) ++fehler; }

static void allgemein (const String& name, const std::function<std::unique_ptr<ui::Maschine>()>& machen)
{
    // Zustand sichern und laden
    auto a = machen(), b = machen(); juce::Random z (3); for (auto* p : a->getParameters()) p->setValueNotifyingHost (z.nextFloat());
    juce::MemoryBlock m; a->getStateInformation (m); b->setStateInformation (m.getData(), (int) m.getSize()); int anders = 0; for (int i = 0; i < a->getParameters().size(); ++i) { auto* p = dynamic_cast<juce::RangedAudioParameter*> (a->getParameters()[i]); auto* q = dynamic_cast<juce::RangedAudioParameter*> (b->getParameters()[i]); const auto r = p->getNormalisableRange(); if (std::abs (r.convertTo0to1 (r.snapToLegalValue (p->convertFrom0to1 (p->getValue()))) - r.convertTo0to1 (r.snapToLegalValue (q->convertFrom0to1 (q->getValue())))) > 2e-4f) ++anders; } pruefe (anders == 0, name + ": Zustand ueberlebt Sichern und Laden (" + String (a->getParameters().size()) + " Parameter, " + String (anders) + " abweichend)");
    // Zufallseinstellungen, wechselnde Raten und Puffer
    bool kaputt = false; double spitze = 0; auto c = machen(); int runde = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int bl : { 17, 128, 1024 }) { Lauf l (*c, sr, bl); for (int k = 0; k < 3; ++k) { for (auto* p : c->getParameters()) if (z.nextFloat() < 0.5f) p->setValueNotifyingHost (z.nextFloat()); if (++runde % 2) l.midi.addEvent (juce::MidiMessage::noteOn (1, 40 + runde, 0.8f), 3); l.rechne (0.12); pumpen (2); } kaputt |= l.kaputt; spitze = juce::jmax (spitze, l.spitze); c->releaseResources(); }
    pruefe (! kaputt, name + ": 27 Zufallseinstellungen bei 44,1/48/96 kHz ohne NaN, Spitze " + String (juce::Decibels::gainToDecibels (spitze), 1) + " dB");
    // Werksklaenge
    auto d = machen(); int leer = 0; if (d->werkZahl() > 0) { std::set<String> namen; for (int i = 0; i < d->werkZahl(); ++i) { d->waehleWerk (i); namen.insert (d->werkName (i)); if (d->presetName.text() != d->werkName (i)) ++leer; } pruefe (leer == 0 && (int) namen.size() == d->werkZahl(), name + ": " + String (d->werkZahl()) + " Werksklaenge ladbar, Namen eindeutig"); }
}

static void foto (const String& name, ui::Maschine& m, const juce::File& ordner, float skala, const String& zusatz, Lauf& l, std::function<void (juce::Component&)> vorher = {})
{
    m.skala = 1; std::unique_ptr<juce::AudioProcessorEditor> e (m.createEditorAndMakeActive()); e->setTopLeftPosition (0, 0); e->addToDesktop (juce::ComponentPeer::windowHasTitleBar); e->setVisible (true); pumpen (150); if (vorher) vorher (*e);
    for (int i = 0; i < 28; ++i) { l.rechne (0.06); pumpen (30); }
    auto bild = e->createComponentSnapshot (e->getLocalBounds(), true, skala); const auto f = ordner.getChildFile (name + zusatz + ".png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (bild, o); std::cout << "  Bild " << f.getFullPathName() << " " << bild.getWidth() << "x" << bild.getHeight() << std::endl; m.editorBeingDeleted (e.get());
}

#include "Messungen.h"
#include "Faeden.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; juce::StringArray namen; juce::File ordner = juce::File::getCurrentWorkingDirectory(); bool messen = true, bilder = true, proben = true; double dauer = 3; float skala = 1;
    for (int i = 1; i < argc; ++i) { const String a (argv[i]); if (a == "--nur-messen") bilder = false; else if (a == "--nur-bilder") messen = proben = false; else if (a.startsWith ("--nur-faeden")) { messen = bilder = false; if (a.contains ("=")) dauer = a.fromFirstOccurrenceOf ("=", false, false).getDoubleValue(); } else if (a.startsWith ("--skala=")) skala = a.fromFirstOccurrenceOf ("=", false, false).getFloatValue(); else if (i == 1) ordner = juce::File::getCurrentWorkingDirectory().getChildFile (a); else namen.add (a); }
    ordner.createDirectory();
    for (auto& [name, machen] : geraete())
    {
        if (! namen.isEmpty() && ! namen.contains (name)) continue; std::cout << "== " << name << std::endl;
        if (messen) { allgemein (name, machen); messungen (name, machen); } if (proben) faeden (name, machen, dauer);
        if (bilder) bilderVon (name, machen, ordner, skala);
    }
    std::cout << "== " << fehler << " Fehler" << std::endl; return fehler ? 1 : 0;
}
