// Gemeinsamer Unterbau von HALLE und STROM: Synth-Engine, Presets, eigene Audiodateien, Klaviatur
#pragma once
#include "../ui/Geraet.h"
#include "../core/mr/pitch.h"
#include "../core/mr/presets.h"
#include "../core/mr/synth.h"

namespace klangwerk
{
using namespace ui;
namespace sy = mr::sy;

inline Bauplan plan()
{
    Bauplan b; const auto& alle = sy::defs();
    for (int i = 0; i < (int) alle.size(); ++i)
    {
        using K = mr::ParamDef; const auto& d = alle[(size_t) i]; const char *id = d.id.c_str(), *n = d.name.c_str();
        if (d.kind == K::choice) { juce::StringArray t; for (auto* c : d.choices) t.add (T (c)); b.wahl (id, n, t, (int) d.def); }
        else if (d.kind == K::integer)
        {
            const bool ziel = i >= sy::slotBase && i < sy::globBase; const String e = T (d.unit.c_str());
            b.ganz (id, n, (int) d.lo, (int) d.hi, (int) d.def, [ziel, e] (int v) { return ziel ? (v < 0 ? String ("-") : T (sy::defs()[(size_t) juce::jlimit (0, sy::total - 1, v)].name.c_str())) : zahlText ((float) v, e); });
        }
        else b.zahl (id, n, d.lo, d.hi, d.def, d.unit.c_str(), d.kind == K::logarithmic ? Lauf::log : d.kind == K::cubic ? Lauf::kubisch : Lauf::gerade);
    }
    return b;
}

using Kurve = std::vector<mr::CurveNode>;
using Reihenfolge = std::array<int, sy::numFx>;

class Prozessor : public Maschine, private juce::Timer
{
public:
    Prozessor (const char* n, char bank) : Maschine (BusesProperties().withOutput ("Ausgang", juce::AudioChannelSet::stereo(), true), n, plan()), welche (bank)
    {
        for (auto& d : sy::defs()) { p.push_back (zeiger (d.id.c_str())); param.push_back (zustand.getParameter (T (d.id.c_str()))); }
        formate.registerBasicFormats(); zusatzGrund(); startTimerHz (30);
    }
    ~Prozessor() override { stopTimer(); }

    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 4.0; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void prepareToPlay (double sr, int) override { const juce::ScopedLock l (quellenSchloss); fs = sr; for (int i = 0; i < sy::total; ++i) engine.setParam (i, W (i)); engine.setFxOrder (entpackt (fxFolge.load())); engine.prepare (sr); engine.reset(); }
    void releaseResources() override {}
    void reset() override { panik = true; }

    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals nd; const int n = b.getNumSamples(); b.clear(); tasten.processNextMidiBuffer (midi, 0, juce::jmax (1, n), true); if (n == 0 || b.getNumChannels() < 2) return;
        takt.lies (getPlayHead()); laeuft.store (takt.laeuft); if (isNonRealtime()) quellenLaden(); if (panik.exchange (false)) { engine.reset(); }
        for (int i = 0; i < sy::total; ++i) engine.setParam (i, W (i)); if (const auto f = fxFolge.load(); f != fxAlt) { fxAlt = f; engine.setFxOrder (entpackt (f)); }
        float *l = b.getWritePointer (0), *r = b.getWritePointer (1); int pos = 0; mr::Transport t { takt.bpm, takt.ppq, takt.laeuft }; const double bps = takt.bpm / (60.0 * fs);
        auto bis = [&] (int wo) { if (wo > pos) { engine.render (l + pos, r + pos, wo - pos, t); t.ppq += (wo - pos) * bps; pos = wo; } };
        for (const auto m : midi)
        {
            bis (juce::jlimit (0, n, m.samplePosition)); const auto x = m.getMessage();
            if (x.isNoteOn()) engine.noteOn (x.getNoteNumber(), x.getFloatVelocity()); else if (x.isNoteOff()) engine.noteOff (x.getNoteNumber());
            else if (x.isPitchWheel()) engine.pitchBend ((float) (x.getPitchWheelValue() - 8192) / 8192.0f); else if (x.isAllNotesOff() || x.isAllSoundOff()) engine.allNotesOff();
            else if (x.isControllerOfType (1)) engine.modWheel ((float) x.getControllerValue() / 127.0f); else if (x.isSustainPedalOn()) engine.sustainPedal (true); else if (x.isSustainPedalOff()) engine.sustainPedal (false);
            else if (x.isChannelPressure()) engine.pressure ((float) x.getChannelPressureValue() / 127.0f); else if (x.isAftertouch()) engine.pressure ((float) x.getAfterTouchValue() / 127.0f);
        }
        bis (n); midi.clear(); stimmen.store (engine.activeVoices()); float s = 0; for (int i = 0; i < n; ++i) s = juce::jmax (s, std::abs (l[i]), std::abs (r[i])); spitze.store (juce::jmax (s, spitze.load() * std::exp (-(float) n / (0.35f * (float) fs)))); for (int i = 0; i < n; ++i) ring.push (0.5f * (l[i] + r[i]));
    }

    float W (int i) const { return p[(size_t) i]->load (std::memory_order_relaxed); }
    juce::RangedAudioParameter& P (int i) const { return *param[(size_t) i]; }
    void setze (int i, float real) { auto& q = P (i); q.setValueNotifyingHost (q.convertTo0to1 (real)); }
    static String id (int i) { return T (sy::defs()[(size_t) i].id.c_str()); }
    static String nameVon (int i) { return T (sy::defs()[(size_t) i].name.c_str()); }

    //---- Presets ----
    int werkZahl() const override { return (int) mr::bank::of (welche).size(); }
    String werkName (int i) const override { return T (mr::bank::of (welche)[(size_t) i].name); }
    String werkGruppe (int i) const override { return T (mr::bank::of (welche)[(size_t) i].category); }
    void werkLaden (int i) override { const auto v = mr::bank::load (welche, i); zusatzGrund(); for (size_t m = 0; m < makroNamen.size(); ++m) makroNamen[m] = T (v.macroNames[m].c_str()); for (int k = 0; k < sy::total; ++k) if (W (k) != v.v[(size_t) k]) setze (k, v.v[(size_t) k]); quellenLaden(); }

    //---- Kabel ----
    struct Kabel { int platz, quelle, ziel; float betrag; };
    std::vector<Kabel> kabel() const { std::vector<Kabel> k; for (int i = 0; i < sy::numSlots; ++i) { const int q = (int) W (sy::slot (i, sy::mSrc)), z = (int) W (sy::slot (i, sy::mDst)); if (q > 0 && z >= 0) k.push_back ({ i, q, z, W (sy::slot (i, sy::mAmt)) }); } return k; }
    bool stecke (int quelle, int ziel, float betrag = 0.25f)
    {
        if (quelle <= 0 || ziel < 0 || ! sy::defs()[(size_t) ziel].modulatable()) return false; for (auto& k : kabel()) if (k.quelle == quelle && k.ziel == ziel) return true;
        for (int i = 0; i < sy::numSlots; ++i) if ((int) W (sy::slot (i, sy::mSrc)) == 0 || (int) W (sy::slot (i, sy::mDst)) < 0) { undo.beginNewTransaction(); setze (sy::slot (i, sy::mAmt), betrag); setze (sy::slot (i, sy::mDst), (float) ziel); setze (sy::slot (i, sy::mSrc), (float) quelle); return true; } return false;
    }
    void loese (int platz) { undo.beginNewTransaction(); setze (sy::slot (platz, sy::mSrc), 0); setze (sy::slot (platz, sy::mDst), -1); setze (sy::slot (platz, sy::mAmt), 0); }

    //---- Effektkette, gezeichnete LFOs, Makronamen ----
    static juce::uint64 gepackt (const Reihenfolge& o) { juce::uint64 v = 0; for (int i = 0; i < sy::numFx; ++i) v |= (juce::uint64) o[(size_t) i] << (4 * i); return v; }
    static Reihenfolge entpackt (juce::uint64 v) { Reihenfolge o; for (int i = 0; i < sy::numFx; ++i) o[(size_t) i] = (int) ((v >> (4 * i)) & 15); return o; }
    static bool gueltig (const Reihenfolge& o) { std::array<bool, sy::numFx> da {}; for (int x : o) { if (x < 0 || x >= sy::numFx || da[(size_t) x]) return false; da[(size_t) x] = true; } return o.back() == sy::numFx - 1; }
    Reihenfolge fxReihenfolge() const { return entpackt (fxFolge.load()); }
    void setzeFx (const Reihenfolge& o) { if (gueltig (o)) { fxFolge = gepackt (o); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); } }
    void setzeKurve (int i, const Kurve& k) { if (k.size() >= 2 && k.size() <= 48) { const juce::ScopedLock l (quellenSchloss); kurven[(size_t) i] = k; engine.setDrawnLfo (i, k); ++kurvenStand; } }
    Kurve kurve (int i) const { const juce::ScopedLock l (quellenSchloss); return kurven[(size_t) i]; }

    //---- Blick für die Anzeigen ----
    /** Reglerstellung 0..1 samt allem, was gerade daran zieht. */
    float liveNorm (int i) const { float n = P (i).getValue(); for (auto& k : kabel()) if (k.ziel == i) n += k.betrag * engine.displaySource (k.quelle); return juce::jlimit (0.0f, 1.0f, n); }
    float live (int i) const { return sy::defs()[(size_t) i].toReal (liveNorm (i)); }
    std::shared_ptr<const mr::AudioData> audioVon (int o) const { const juce::ScopedLock l (quellenSchloss); return engine.userAudio (o); }
    std::shared_ptr<const mr::PartialModel> modellVon (int o) const { const juce::ScopedLock l (quellenSchloss); return engine.userModel (o); }

    //---- eigene Audiodateien ----
    String dateiMuster() const { return formate.getWildcardForAllFormats(); }
    bool ladeDatei (int osc, const juce::File& f, String& fehler)
    {
        std::unique_ptr<juce::AudioFormatReader> r (formate.createReaderFor (f)); if (r == nullptr || r->lengthInSamples < 64 || r->sampleRate < 1000) { fehler = T ("Diese Datei kann ich nicht lesen. WAV, AIFF und FLAC gehen immer."); return false; }
        const int n = (int) juce::jmin<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * maxSekunden)); juce::AudioBuffer<float> b (juce::jlimit (1, 2, (int) r->numChannels), n); if (! r->read (&b, 0, n, 0, true, b.getNumChannels() > 1)) { fehler = T ("Die Datei bricht beim Lesen ab."); return false; }
        setzeAudio (osc, b, r->sampleRate, 0, f.getFileNameWithoutExtension()); const int typ = (int) W (sy::osc (osc, sy::oEngine));
        if (typ == sy::ePartials) setze (sy::osc (osc, sy::oSource), (float) mr::spectra::names().size()); else if (typ == sy::eGrains) setze (sy::osc (osc, sy::oSource), (float) sy::textureNames().size()); else setze (sy::osc (osc, sy::oEngine), (float) sy::eSample);
        quellenLaden(); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); return true;
    }
    void setzeAudio (int osc, const juce::AudioBuffer<float>& b, double rate, double basis, const String& name)
    {
        auto a = std::make_shared<mr::AudioData>(); a->rate = rate; a->baseHz = basis; a->name = name.toStdString(); a->l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples()); if (b.getNumChannels() > 1) a->r.assign (b.getReadPointer (1), b.getReadPointer (1) + b.getNumSamples()); else a->r = a->l;
        juce::MemoryBlock m; { std::unique_ptr<juce::OutputStream> o = std::make_unique<juce::MemoryOutputStream> (m, false); juce::FlacAudioFormat flac; if (auto w = flac.createWriterFor (o, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (b.getNumChannels()).withBitsPerSample (16).withQualityOptionIndex (5))) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        const juce::ScopedLock l (quellenSchloss); engine.setUserAudio (osc, a); auto& s = ton[(size_t) osc]; s.text = juce::Base64::toBase64 (m.getData(), m.getSize()); s.name = name; s.basis = engine.userAudio (osc) ? engine.userAudio (osc)->baseHz : basis; ++audioStand;
    }
    void vergissAudio (int osc) { const juce::ScopedLock l (quellenSchloss); if (ton[(size_t) osc].text.isEmpty()) return; engine.setUserAudio (osc, nullptr); ton[(size_t) osc] = {}; ++audioStand; }
    String audioName (int osc) const { return tonVon (osc).name; }

    void zusatzSchreiben (juce::ValueTree& t) override
    {
        String f; for (int x : fxReihenfolge()) f << x << " "; t.setProperty ("fx", f.trim(), nullptr); for (int i = 0; i < sy::numMacro; ++i) t.setProperty ("makro" + String (i + 1), makroNamen[(size_t) i].text(), nullptr);
        for (int i = 0; i < sy::numLfo; ++i) { String s; for (auto& k : kurve (i)) s << String (k.x, 5) << "," << String (k.y, 5) << "," << String (k.bend, 4) << ";"; t.setProperty ("kurve" + String (i + 1), s, nullptr); }
        for (int i = 0; i < sy::numOsc; ++i) if (const auto k = tonVon (i); k.text.isNotEmpty()) { const String n (i + 1); t.setProperty ("ton" + n, k.text, nullptr); t.setProperty ("tonname" + n, k.name, nullptr); t.setProperty ("tonbasis" + n, k.basis, nullptr); }
    }
    void zusatzLesen (const juce::ValueTree& t) override
    {
        zusatzGrund(); if (t.hasProperty ("fx")) { const auto z = juce::StringArray::fromTokens (t.getProperty ("fx").toString(), " ", ""); Reihenfolge o {}; if (z.size() == sy::numFx) { for (int i = 0; i < sy::numFx; ++i) o[(size_t) i] = z[i].getIntValue(); if (gueltig (o)) fxFolge = gepackt (o); } }
        for (int i = 0; i < sy::numMacro; ++i) makroNamen[(size_t) i] = t.getProperty ("makro" + String (i + 1)).toString().substring (0, 24);
        for (int i = 0; i < sy::numLfo; ++i) { Kurve k; for (auto& s : juce::StringArray::fromTokens (t.getProperty ("kurve" + String (i + 1)).toString(), ";", "")) { const auto v = juce::StringArray::fromTokens (s, ",", ""); if (v.size() == 3) k.push_back ({ juce::jlimit (0.0f, 1.0f, v[0].getFloatValue()), juce::jlimit (0.0f, 1.0f, v[1].getFloatValue()), juce::jlimit (-1.0f, 1.0f, v[2].getFloatValue()) }); } if (k.size() >= 2) setzeKurve (i, k); }
        for (int i = 0; i < sy::numOsc; ++i)
        {
            const String n (i + 1); juce::MemoryOutputStream roh; if (! t.hasProperty ("ton" + n) || ! juce::Base64::convertFromBase64 (roh, t.getProperty ("ton" + n).toString())) continue;
            juce::FlacAudioFormat flac; std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (roh.getData(), roh.getDataSize(), true), true)); if (r == nullptr || r->lengthInSamples < 64 || r->numChannels < 1 || r->lengthInSamples > (juce::int64) (r->sampleRate * (maxSekunden + 1))) continue;
            juce::AudioBuffer<float> b (juce::jlimit (1, 2, (int) r->numChannels), (int) r->lengthInSamples); if (r->read (&b, 0, b.getNumSamples(), 0, true, b.getNumChannels() > 1)) setzeAudio (i, b, r->sampleRate, (double) t.getProperty ("tonbasis" + n, 0.0), t.getProperty ("tonname" + n).toString());
        }
        quellenLaden();
    }

    /** Lädt Wellentische und Klangmodelle nach, wenn sich die Auswahl geändert hat. Nicht für den Audio-Thread im Echtzeitbetrieb. */
    void quellenLaden() { const juce::ScopedLock l (quellenSchloss); for (int o = 0; o < sy::numOsc; ++o) engine.loadSource (o, (int) W (sy::osc (o, sy::oEngine)), (int) W (sy::osc (o, sy::oSource))); }

    static constexpr double maxSekunden = 20.0;
    const char welche; mr::SynthEngine engine; juce::MidiKeyboardState tasten; std::array<ui::Text, sy::numMacro> makroNamen; std::atomic<int> kurvenStand { 0 }, audioStand { 0 }, stimmen { 0 }; std::atomic<float> spitze { 0 }; std::atomic<bool> laeuft { false }; mr::ScopeRing<float, 12> ring;

private:
    void zusatzGrund()
    {
        fxFolge = gepackt (mr::SynthEngine::defaultOrder()); for (auto& m : makroNamen) m = String(); static const Kurve anfang { { 0.0f, 0.5f, 0.0f }, { 0.25f, 1.0f, 0.0f }, { 0.5f, 0.3f, 0.0f }, { 0.75f, 0.8f, 0.0f }, { 1.0f, 0.5f, 0.0f } }; for (int i = 0; i < sy::numLfo; ++i) setzeKurve (i, anfang); for (int i = 0; i < sy::numOsc; ++i) vergissAudio (i);
    }
    void timerCallback() override { quellenLaden(); }
    struct Ton { String text, name; double basis = 0; };
    Ton tonVon (int osc) const { const juce::ScopedLock l (quellenSchloss); return ton[(size_t) osc]; }
    std::vector<std::atomic<float>*> p; std::vector<juce::RangedAudioParameter*> param; double fs = 48000; Takt takt; std::atomic<bool> panik { false }; std::atomic<juce::uint64> fxFolge { 0 }; juce::uint64 fxAlt = 0; juce::CriticalSection quellenSchloss; std::array<Kurve, sy::numLfo> kurven; std::array<Ton, sy::numOsc> ton; juce::AudioFormatManager formate;
};

//==============================================================================
/** Klaviatur zum Anspielen. Je weiter unten auf der Taste, desto kräftiger der Anschlag. */
class Klaviatur : public Anzeige
{
public:
    Klaviatur (juce::MidiKeyboardState& s, Colour a, int von, int bis) : Anzeige (30), st (s), akz (a), lo (von), hi (bis) {}
    ~Klaviatur() override { aus(); }
    void auffrischen() override { std::array<bool, 128> d {}; for (int n = lo; n <= hi; ++n) d[(size_t) n] = st.isNoteOnForChannels (0xffff, n); if (d != an) { an = d; repaint(); } }
    void paint (Graphics& g) override
    {
        g.setColour (farbe::schwarz); g.fillRoundedRectangle (getLocalBounds().toFloat(), 3);
        for (int s = 0; s < 2; ++s) for (int n = lo; n <= hi; ++n)
        {
            const bool schwarz = juce::MidiMessage::isMidiNoteBlack (n); if (schwarz != (s == 1)) continue; const auto r = taste (n).reduced (0.75f, 0); const bool d = an[(size_t) n];
            if (d) g.setColour (akz); else g.setGradientFill (schwarz ? juce::ColourGradient (Colour (0xff3a4145), 0, 0, Colour (0xff14181a), 0, r.getBottom(), false) : juce::ColourGradient (Colour (0xffc9cfcb), 0, 0, Colour (0xffeef1ee), 0, r.getBottom(), false));
            juce::Path p; p.addRoundedRectangle (r.getX(), r.getY() + 1, r.getWidth(), r.getHeight() - 2, 2.5f, 2.5f, false, false, true, true); g.fillPath (p); if (! schwarz && n % 12 == 0) { g.setColour (d ? farbe::auf (akz) : farbe::tinteLeise); g.setFont (schrift (11, halbfett)); g.drawText ("C" + String (n / 12 - 2), r.toNearestInt().removeFromBottom (15), juce::Justification::centred); }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { spiele (e.position); }
    void mouseDrag (const juce::MouseEvent& e) override { spiele (e.position); }
    void mouseUp (const juce::MouseEvent&) override { aus(); }
private:
    static int weisse (int n) { static const int w[] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }; return n / 12 * 7 + w[n % 12]; }
    Rectangle<float> taste (int n) const { const int a = weisse (lo), z = weisse (hi) - a + 1; const float w = (float) getWidth() / (float) z, x = w * (float) (weisse (n) - a); return juce::MidiMessage::isMidiNoteBlack (n) ? Rectangle<float> (x + w * 0.68f, 0, w * 0.64f, (float) getHeight() * 0.62f) : Rectangle<float> (x, 0, w, (float) getHeight()); }
    int bei (juce::Point<float> p) const { for (int s = 1; s >= 0; --s) for (int n = lo; n <= hi; ++n) if (juce::MidiMessage::isMidiNoteBlack (n) == (s == 1) && taste (n).contains (p)) return n; return -1; }
    void spiele (juce::Point<float> p) { const int n = bei (p); if (n == gedrueckt) return; aus(); if (n >= 0) { gedrueckt = n; const auto r = taste (n); st.noteOn (1, n, juce::jlimit (0.25f, 1.0f, 0.3f + 0.75f * p.y / r.getHeight())); } }
    void aus() { if (gedrueckt >= 0) st.noteOff (1, gedrueckt, 0); gedrueckt = -1; }
    juce::MidiKeyboardState& st; Colour akz; int lo, hi, gedrueckt = -1; std::array<bool, 128> an {};
};
} // namespace klangwerk
