// Gerätespezifische Messungen und Bilder des Prüfstands
using Machen = std::function<std::unique_ptr<ui::Maschine>()>;
static double rmsDb (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += (double) v[i] * v[i]; return 10 * std::log10 (s / (double) (b - a) + 1e-14); }
static void setze (ui::Maschine& m, const char* id, float w) { auto* p = m.zustand.getParameter (id); jassert (p != nullptr); p->setValueNotifyingHost (p->convertTo0to1 (w)); }

#if MR_MIT_HALLE || MR_MIT_STROM
/** Frequenz des Teiltons nahe der erwarteten Tonhöhe, aus 32768 Samples auf Hundertstel Hertz genau. */
static double tonhoehe (const std::vector<float>& v, double erwartet)
{
    const int n = 32768; if ((int) v.size() < n) return 0; mr::Fft<double> fft (15); const auto w = mr::hannWindow (n); std::vector<std::complex<double>> d ((size_t) n); for (int i = 0; i < n; ++i) d[(size_t) i] = { v[v.size() - (size_t) n + (size_t) i] * w[(size_t) i], 0 }; fft.forward (d.data());
    int b = 1; for (int i = (int) (erwartet * 0.94 * n / 48000); i <= (int) (erwartet * 1.06 * n / 48000); ++i) if (std::abs (d[(size_t) i]) > std::abs (d[(size_t) b]) || b == 1) b = i; const double x = std::log (std::abs (d[(size_t) b - 1]) + 1e-12), y = std::log (std::abs (d[(size_t) b]) + 1e-12), z = std::log (std::abs (d[(size_t) b + 1]) + 1e-12); return (b + 0.5 * (x - z) / (x - 2 * y + z)) * 48000 / n;
}

static void synthMessungen (const String& name, const Machen& machen)
{
    namespace sy = mr::sy; auto kern = [] (ui::Maschine& m) -> klangwerk::Prozessor& { return static_cast<klangwerk::Prozessor&> (m); }; auto grund = [&] { auto m = machen(); auto& k = kern (*m); for (int i = 0; i < sy::total; ++i) k.setze (i, sy::defs()[(size_t) i].def); k.setze (sy::glob (sy::gDrift), 0); return m; };
    auto an = [] (Lauf& l, int n, float v = 0.8f, int wo = 0) { l.midi.addEvent (juce::MidiMessage::noteOn (1, n, v), wo); }; auto aus = [] (Lauf& l, int n) { l.midi.addEvent (juce::MidiMessage::noteOff (1, n), 0); };
    { auto m = grund(); Lauf l (*m); an (l, 69); l.rechne (1.2, true); const double hz = tonhoehe (l.aufnahme, 440); pruefe (std::abs (hz - 440) < 0.1, name + ": Taste A4 klingt mit " + String (hz, 2) + " Hz"); }
    { auto m = grund(); Lauf l (*m); an (l, 48, 0.8f, 100); l.rechne (256 / 48000.0 + 1e-6, true); int erster = -1; for (int i = 0; i < 256; ++i) if (std::abs (l.aufnahme[(size_t) i]) > 1e-7f) { erster = i; break; } pruefe (erster >= 100 && erster <= 117, name + ": Note auf Sample 100 beginnt bei Sample " + String (erster)); }
    // Jeder Werksklang: klingt, bleibt unter 0 dBFS, verstummt nach dem Loslassen, Rechenlast
    { double teuer = 0, laut = -99; String wer, werLaut; int stumm = 0, haengt = 0; auto m = machen(); auto& k = kern (*m); for (int i = 0; i < m->werkZahl(); ++i) { m->waehleWerk (i); Lauf l (*m); const bool bass = m->werkGruppe (i) == "Bass"; for (int t : { 0, 3, 7 }) if (! bass || t == 0) an (l, (bass ? 36 : 57) + t); l.rechne (0.5); if (l.spitze < 0.02) ++stumm; const double la = l.last / l.sekunden * 100; if (la > teuer) { teuer = la; wer = m->werkName (i); } if (const double p = juce::Decibels::gainToDecibels (l.spitze); p > laut) { laut = p; werLaut = m->werkName (i); } for (int t : { 0, 3, 7 }) aus (l, (bass ? 36 : 57) + t); double s = 0; for (; s < 24 && k.stimmen.load() > 0; s += 0.5) l.rechne (0.5); if (k.stimmen.load() > 0) { ++haengt; std::cout << "       haengt: " << m->werkName (i) << std::endl; } }
      pruefe (stumm == 0 && haengt == 0, name + ": " + String (m->werkZahl()) + " Werksklaenge klingen und enden, stumm " + String (stumm) + ", haengend " + String (haengt)); pruefe (laut < 0.1, name + ": lautester Werksklang " + werLaut + " mit " + String (laut, 1) + " dB Spitze (Dreiklang)"); std::cout << "       Rechenlast hoechstens " << String (teuer, 1) << " % (" << wer << ")" << std::endl; }
    // Eigene Audiodatei: laden, sichern, zurückholen, gleicher Klang. Dazu Effektfolge, gezeichneter LFO und Makroname
    { const auto f = juce::File::createTempFile (".wav"); { juce::WavAudioFormat w; std::unique_ptr<juce::OutputStream> o = f.createOutputStream(); auto s = w.createWriterFor (o, juce::AudioFormatWriterOptions().withSampleRate (44100).withNumChannels (1).withBitsPerSample (24)); juce::AudioBuffer<float> b (1, 44100); for (int i = 0; i < 44100; ++i) { double y = 0; for (int h = 1; h < 9; ++h) y += std::sin (juce::MathConstants<double>::twoPi * 98.0 * h * i / 44100.0) / h; b.setSample (0, i, (float) (0.3 * y * std::exp (-i / 30000.0))); } s->writeFromAudioSampleBuffer (b, 0, 44100); }
      for (int bau : { (int) sy::eSample, (int) sy::ePartials, (int) sy::eGrains })
      {
          auto a = grund(); auto& k = kern (*a); k.setze (sy::osc (0, sy::oEngine), (float) bau); k.setze (sy::osc (0, sy::oPos), 0.05f); String x; const bool ok = k.ladeDatei (0, f, x); auto o = k.fxReihenfolge(); std::swap (o[0], o[6]); k.setzeFx (o); k.setzeKurve (1, { { 0, 0.2f, 0.5f }, { 0.4f, 0.9f, 0 }, { 1, 0.1f, 0 } }); k.makroNamen[2] = ui::T ("Schärfe"); juce::MemoryBlock mb; a->getStateInformation (mb); auto b = machen(); auto& q = kern (*b); b->setStateInformation (mb.getData(), (int) mb.getSize());
          const auto kv = q.kurve (1); const bool gleich = q.fxReihenfolge() == o && q.makroNamen[2].text() == ui::T ("Schärfe") && kv.size() == 3 && std::abs (kv[1].y - 0.9f) < 1e-3f; Lauf la (*a), lb (*b); an (la, 55); an (lb, 55); la.rechne (0.8, true); lb.rechne (0.8, true); double e = 0, s = 1e-12; for (size_t i = 0; i < la.aufnahme.size(); ++i) { e += std::pow (la.aufnahme[i] - lb.aufnahme[i], 2.0); s += std::pow (la.aufnahme[i], 2.0); }
          const double hz = tonhoehe (la.aufnahme, 196), abw = 1200 * std::log2 (juce::jmax (1.0, hz) / 196.0); pruefe (ok && gleich && s > 0.1 && 10 * std::log10 (e / s) < (bau == sy::eGrains ? 6 : -40), name + ": eigene Datei als " + ui::T (sy::engineNames()[(size_t) bau]) + " ueberlebt Sichern und Laden, Rest " + String (10 * std::log10 (e / s), 1) + " dB, " + String ((int) mb.getSize() / 1024) + " kB"); if (bau != sy::eGrains) pruefe (std::abs (abw) < 12, name + ": Datei in G2, gespielt auf G3: " + String (hz, 1) + " Hz (" + String (abw, 1) + " Cent)");
      } f.deleteFile(); String x; auto m = grund(); const auto kaputt = juce::File::createTempFile (".wav"); kaputt.replaceWithText ("kein Audio"); pruefe (! kern (*m).ladeDatei (0, kaputt, x) && x.isNotEmpty(), name + ": kaputte Datei wird mit Hinweis abgelehnt"); kaputt.deleteFile(); }
    // Kabel: LFO auf Filter hörbar, Lösen räumt auf
    { auto m = grund(); auto& k = kern (*m); k.setze (sy::flt (0, sy::fCut), 400); const bool neu = k.stecke (sy::sLfo1, sy::flt (0, sy::fCut), 0.4f), doppelt = k.stecke (sy::sLfo1, sy::flt (0, sy::fCut)); const auto z = k.kabel(); Lauf l (*m); an (l, 36); l.rechne (2, true); double lo = 99, hi = -99; for (int i = 4; i < 38; ++i) { const double r = rmsDb (l.aufnahme, (size_t) i * 2400, (size_t) (i + 1) * 2400); lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); } k.loese (z.empty() ? 0 : z[0].platz); pruefe (neu && doppelt && z.size() == 1 && hi - lo > 1.5 && k.kabel().empty(), name + ": Kabel LFO 1 auf Filter bewegt den Pegel um " + String (hi - lo, 1) + " dB, Loesen raeumt auf"); int n = 0; for (int i = 1; i < 20; ++i) if (k.stecke (sy::sMacro1 + i % 8, sy::osc (i % 3, sy::oPos + i / 8))) ++n; pruefe ((int) k.kabel().size() == juce::jmin (16, n), name + ": mehr als 16 Kabel werden abgelehnt"); }
}
#endif

static void messungen (const String& name, const Machen& machen)
{
   #if MR_MIT_SOG
    if (name == "SOG")
    {
        auto m = machen(); setze (*m, "zyklus", 8); Lauf l (*m); l.nurBass = true; l.rechne (4, true); const double viertel = 60.0 / 130 * 48000; double zu = 0, auf = 0; for (int i = 4; i < 8; ++i) { zu += rmsDb (l.aufnahme, (size_t) (i * viertel + 400), (size_t) (i * viertel + 650)); auf += rmsDb (l.aufnahme, (size_t) (i * viertel + viertel * 0.75), (size_t) ((i + 1) * viertel - 100)); }
        pruefe (auf / 4 - zu / 4 > 30, "SOG: Bass ist auf der Kick " + String (auf / 4 - zu / 4, 1) + " dB leiser als vor der naechsten"); std::cout << "       Rechenlast " << String (l.last / l.sekunden * 100, 2) << " %" << std::endl;
        auto n = machen(); setze (*n, "ausloeser", 2); setze (*n, "schwelle", -20); Lauf k (*n); k.nurBass = true; k.rechne (4); const int hits = static_cast<sog::Prozessor&> (*n).ausgeloest.load(); pruefe (hits == 9 || hits == 8, "SOG: Kick-Erkennung zaehlt " + String (hits) + " von 9 Schlaegen in 4 s");
        auto o = machen(); setze (*o, "ausloeser", 1); Lauf q (*o); q.nurBass = true; for (int i = 0; i < 6; ++i) { q.midi.addEvent (juce::MidiMessage::noteOn (1, 36, 0.8f), 10); q.rechne (0.4); } pruefe (static_cast<sog::Prozessor&> (*o).ausgeloest.load() == 6, "SOG: jede MIDI-Note loest einmal aus");
        auto tief = machen(); setze (*tief, "tiefe", 0); Lauf t (*tief); t.nurBass = true; t.rechne (1, true); double abw = 0; Musik ref; std::vector<float> a (256), b (256), c (256); size_t pos = 0; while (pos + 256 <= t.aufnahme.size()) { ref.rechne (a.data(), b.data(), c.data(), 256, 48000, 130); for (int i = 0; i < 256; ++i) abw = juce::jmax (abw, (double) std::abs (b[(size_t) i] - t.aufnahme[pos + (size_t) i])); pos += 256; } pruefe (abw < 1e-6, "SOG: mit Tiefe 0 unveraendertes Signal, Abweichung " + String (abw, 9));
    }
   #endif
   #if MR_MIT_KANTE
    if (name == "KANTE")
    {
        for (int os : { 0, 3, 6 }) for (int filter : { 0, 1 }) { auto m = machen(); setze (*m, "os", (float) os); setze (*m, "filter", (float) filter); setze (*m, "eingang", 9); setze (*m, "decke", -1); Lauf l (*m); l.rechne (0.4); pumpen (5); l.spitze = 0; l.last = l.sekunden = 0; l.rechne (os == 6 ? 1.5 : 3); auto& k = static_cast<kante::Prozessor&> (*m); pruefe (k.spitze.load() <= -0.9f && k.spitze.load() > -2.5f, "KANTE: " + String (1 << os) + "x " + (filter ? "linear" : "schnell") + " haelt die Decke, " + String (k.spitze.load(), 2) + " dBTP, Latenz " + String (m->getLatencySamples()) + " Samples, Rechenlast " + String (l.last / l.sekunden * 100, 1) + " %"); }
        // Null-Test: neutral eingestellt muss das Original zeitversetzt herauskommen
        auto m = machen(); setze (*m, "schwelle", 0); setze (*m, "form", 0); setze (*m, "limiter", 0); setze (*m, "os", 3); setze (*m, "filter", 1); Lauf l (*m); l.nurBass = true; pumpen (5); l.rechne (1.2, true); const int lat = m->getLatencySamples(); Musik ref; std::vector<float> soll, a (256), b (256), c (256); while (soll.size() < l.aufnahme.size()) { ref.rechne (a.data(), b.data(), c.data(), 256, 48000, 130); for (int i = 0; i < 256; ++i) soll.push_back (b[(size_t) i]); }
        double s = 0, e = 0; for (size_t i = 4800; i < soll.size(); ++i) { const double d = l.aufnahme[i] - soll[i - (size_t) lat]; e += d * d; s += (double) soll[i] * soll[i]; } pruefe (10 * std::log10 (e / s) < -65, "KANTE: neutral eingestellt bleibt nur ein Rest von " + String (10 * std::log10 (e / s), 1) + " dB (lineare Filter)");
        auto g = machen(); setze (*g, "eingang", 10); setze (*g, "gleich", 1); Lauf q (*g); pumpen (5); q.rechne (4, true); auto r = machen(); setze (*r, "umgehen", 1); Lauf o (*r); pumpen (5); o.rechne (4, true); const double diff = rmsDb (q.aufnahme, 96000, 190000) - rmsDb (o.aufnahme, 96000, 190000); pruefe (std::abs (diff) < 2.5, "KANTE: Gleich laut haelt den Pegel beim Hineinfahren um 10 dB auf " + String (diff, 1) + " dB genau");
    }
   #endif
   #if MR_MIT_LOT
    if (name == "LOT")
    {
        auto sinus = [&] (ui::Maschine& m, double hz, bool nurL = false) { m.setRateAndBufferSizeDetails (48000, 480); m.prepareToPlay (48000, 480); juce::AudioBuffer<float> b (2, 480); juce::MidiBuffer mi; double pl = 0, pr = 0, ph = 0; for (int k = 0; k < 60; ++k) { for (int i = 0; i < 480; ++i) { const float v = 0.25f * (float) std::sin (ph); ph += juce::MathConstants<double>::twoPi * hz / 48000; b.setSample (0, i, v); b.setSample (1, i, nurL ? 0.0f : v); } m.processBlock (b, mi); if (k >= 40) for (int i = 0; i < 480; ++i) { pl += b.getSample (0, i) * b.getSample (0, i); pr += b.getSample (1, i) * b.getSample (1, i); } } return std::pair<double, double> (10 * std::log10 (pl / 9600 / 0.03125 + 1e-14), 10 * std::log10 (pr / 9600 / 0.03125 + 1e-14)); };
        { auto m = machen(); setze (*m, "an3", 1); setze (*m, "fr3", 1000); setze (*m, "gn3", 6); const auto a = sinus (*m, 1000); pruefe (std::abs (a.first - 6) < 0.05, "LOT: Glocke +6 dB bei 1 kHz gemessen " + String (a.first, 2) + " dB"); }
        { auto m = machen(); setze (*m, "an1", 1); setze (*m, "fr1", 200); setze (*m, "st1", 7); const auto a = sinus (*m, 100), b = sinus (*m, 200); pruefe (a.first < -90 && std::abs (b.first + 3) < 0.1, "LOT: Tiefschnitt 96 dB/Okt eine Oktave tiefer " + String (a.first, 1) + " dB, an der Ecke " + String (b.first, 2) + " dB"); }
        { auto m = machen(); setze (*m, "an3", 1); setze (*m, "fr3", 1000); setze (*m, "gn3", -12); setze (*m, "ka3", 1); const auto a = sinus (*m, 1000); pruefe (std::abs (a.first + 12) < 0.05 && std::abs (a.second) < 0.01, "LOT: nur links wirkt nur links (" + String (a.first, 2) + " / " + String (a.second, 2) + " dB)"); setze (*m, "ka3", 4); const auto b = sinus (*m, 1000); pruefe (std::abs (b.first) < 0.01, "LOT: Seitenband laesst Mono unberuehrt (" + String (b.first, 3) + " dB)"); }
        { auto m = machen(); Lauf l (*m); l.nurBass = true; auto& q = static_cast<lot::Prozessor&> (*m); lot::Ohr o (q); o.hoere(); for (int i = 0; i < 60; ++i) { l.rechne (0.05); o.hoere(); } const auto t = o.ton.result(); pruefe (t.valid && t.note == 28 && std::abs (t.cents) < 6, "LOT: Bass 41,2 Hz erkannt als " + String (t.hz, 2) + " Hz, " + String (t.cents, 1) + " Cent"); }
        { auto m = machen(); for (int i = 1; i <= 8; ++i) setze (*m, ("an" + String (i)).toRawUTF8(), 1); setze (*m, "st1", 7); setze (*m, "st8", 7); Lauf l (*m); l.rechne (3); std::cout << "       Rechenlast mit acht Baendern " << String (l.last / l.sekunden * 100, 2) << " %" << std::endl; }
    }
   #endif
   #if MR_MIT_WALZE
    if (name == "WALZE")
    {
        auto m = machen(); auto& w = static_cast<walze::Prozessor&> (*m); setze (*m, "takte", 1); w.pruefeEinstellung(); const int je = (int) w.holeStand().noten.size(); Lauf l (*m); l.rechne (32 * 60.0 / 130 - 0.02); pruefe (w.gespielt == je * 4, "WALZE: vier Durchlaeufe mit je " + String (je) + " Noten, gespielt " + String (w.gespielt.load()) + ", am MIDI-Ausgang " + String (l.noten) + ", Pegel " + String (juce::Decibels::gainToDecibels (l.spitze), 1) + " dB"); pruefe (l.noten == je * 4 && l.spitze > 0.05, "WALZE: Klang und MIDI kommen beide an");
        l.kopf.laeuft = false; l.rechne (0.5); pruefe (w.offen() == 0, "WALZE: nach dem Stopp haengt keine Note"); l.aufnahme.clear(); l.rechne (0.5); l.rechne (0.1, true); pruefe (rmsDb (l.aufnahme, 0, l.aufnahme.size()) < -70, "WALZE: danach Stille"); std::cout << "       Rechenlast " << String (l.last / l.sekunden * 100, 2) << " %" << std::endl;
        // Zeitgenauigkeit: jede Note höchstens einen Sample daneben, bei wechselnden Puffern und Swing
        auto t = machen(); setze (*t, "swing", 0.62f); setze (*t, "ausgabe", 1); auto& tw = static_cast<walze::Prozessor&> (*t); tw.pruefeEinstellung(); double groesster = 0; int anzahl = 0; Kopf kopf; t->setPlayHead (&kopf); t->setRateAndBufferSizeDetails (48000, 512); t->prepareToPlay (48000, 512); juce::Random z (4); juce::int64 pos = 0; const auto noten = tw.holeStand().noten; const double bps = 130.0 / 60 / 48000;
        while (pos < 48000 * 14) { const int n = 16 + z.nextInt (490); juce::AudioBuffer<float> b (2, n); juce::MidiBuffer mi; kopf.ppq = (double) pos * bps; t->processBlock (b, mi); for (const auto e : mi) if (e.getMessage().isNoteOn()) { const double b0 = std::fmod ((double) (pos + e.samplePosition) * bps, 8.0); double d = 9; for (auto& q : noten) { double x = std::abs (mr::swungPosition (q.start, 62) - b0); x = juce::jmin (x, 8 - x); d = juce::jmin (d, x); } groesster = juce::jmax (groesster, d / bps); ++anzahl; } pos += n; } t->setPlayHead (nullptr);
        pruefe (groesster <= 1.01 && anzahl > 20, "WALZE: " + String (anzahl) + " Noten mit Swing, groesste Abweichung " + String (groesster, 2) + " Samples");
        // Nacharbeit überlebt Sichern, Laden und Rückgängig
        auto a = machen(); auto& aw = static_cast<walze::Prozessor&> (*a); auto s = aw.holeStand(); s.eigen = true; s.noten.resize (3); s.noten[0].pitch = 47; s.noten[1].glide = true; aw.aendere (s); juce::MemoryBlock mb; a->getStateInformation (mb); auto c = machen(); c->setStateInformation (mb.getData(), (int) mb.getSize()); const auto cs = static_cast<walze::Prozessor&> (*c).holeStand(); pruefe (cs.eigen && cs.noten.size() == 3 && cs.noten[0].pitch == 47 && cs.noten[1].glide, "WALZE: nachgearbeitete Noten ueberleben Sichern und Laden");
        a->undo.beginNewTransaction(); setze (*a, "dichte", 0.9f); pumpen (150); const bool weg = ! aw.holeStand().eigen; a->undo.undo(); pumpen (150); const auto zs = aw.holeStand(); pruefe (weg && zs.eigen && zs.noten.size() == 3, "WALZE: Rueckgaengig holt die Nacharbeit zurueck");
        const auto f = juce::File::createTempFile (".mid"); aw.schreibeMidi (f); juce::FileInputStream in (f); juce::MidiFile mf; pruefe (mf.readFrom (in) && mf.getNumTracks() == 1 && mf.getTrack (0)->getNumEvents() >= 6, "WALZE: MIDI-Datei lesbar, \"" + aw.dateiName() + "\""); f.deleteFile();
    }
   #endif
   #if MR_MIT_HALLE || MR_MIT_STROM
    if (name == "HALLE" || name == "STROM") synthMessungen (name, machen);
   #endif
    juce::ignoreUnused (name, machen);
}

static void bilderVon (const String& name, const Machen& machen, const juce::File& ordner, float skala)
{
    auto m = machen(); Lauf l (*m); juce::String z;
   #if MR_MIT_SOG
    if (name == "SOG") { m->waehleWerk (2); setze (*m, "verzug", 3.2f); l.nurBass = true; foto (name, *m, ordner, skala, "", l); auto n = machen(); n->waehleWerk (4); setze (*n, "ausloeser", 2); Lauf k (*n); k.nurBass = true; foto (name, *n, ordner, skala, "_2", k); return; }
   #endif
   #if MR_MIT_KANTE
    if (name == "KANTE") { m->waehleWerk (11); l.rechne (2.5); foto (name, *m, ordner, skala, "", l); auto n = machen(); n->waehleWerk (4); Lauf k (*n); k.rechne (2.5); foto (name, *n, ordner, skala, "_2", k); return; }
   #endif
   #if MR_MIT_LOT
    if (name == "LOT") { m->waehleWerk (0); setze (*m, "an1", 1); l.rechne (2.5); foto (name, *m, ordner, skala, "", l); auto n = machen(); n->waehleWerk (10); setze (*n, "halten", 1); Lauf k (*n); k.rechne (2.5); foto (name, *n, ordner, skala, "_2", k); return; }
   #endif
   #if MR_MIT_WALZE
    if (name == "WALZE") { m->waehleWerk (0); foto (name, *m, ordner, skala, "", l); auto n = machen(); n->waehleWerk (11); Lauf k (*n); foto (name, *n, ordner, skala, "_2", k); return; }
   #endif
   #if MR_MIT_STROM
    if (name == "STROM") { auto dreiklang = [] (Lauf& k, int g) { for (int t : { 0, 7, 12 }) k.midi.addEvent (juce::MidiMessage::noteOn (1, g + t, 0.8f), 0); }; dreiklang (l, 45); foto (name, *m, ordner, skala, "", l); for (auto& [nr, zus] : std::initializer_list<std::pair<int, const char*>> { { 7, "_2" }, { 40, "_3" } }) { auto n = machen(); n->waehleWerk (nr); Lauf k (*n); dreiklang (k, 40); foto (name, *n, ordner, skala, zus, k, [nr = nr] (juce::Component& c) { if (nr == 7) static_cast<strom::Fenster&> (c).zeigeKabel (true); }); } return; }
   #endif
    l.rechne (2); foto (name, *m, ordner, skala, z, l);
}
