// Gerätespezifische Messungen und Bilder des Prüfstands
using Machen = std::function<std::unique_ptr<ui::Maschine>()>;
static double rmsDb (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += (double) v[i] * v[i]; return 10 * std::log10 (s / (double) (b - a) + 1e-14); }
static void setze (ui::Maschine& m, const char* id, float w) { auto* p = m.zustand.getParameter (id); jassert (p != nullptr); p->setValueNotifyingHost (p->convertTo0to1 (w)); }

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
    l.rechne (2); foto (name, *m, ordner, skala, z, l);
}
