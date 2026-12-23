// Fadenprobe: Ein Nebenfaden spielt den Host, der Hauptfaden bedient die Oberfläche.
// pluginval ruft bei Audio Units prepareToPlay, processBlock und das Laden des Zustands aus einem Nebenfaden auf, genau das passiert hier.
#include <thread>

static void faeden (const String& name, const Machen& machen, double sekunden)
{
    auto m = machen(); Kopf kopf; m->setPlayHead (&kopf);
    std::unique_ptr<juce::AudioProcessorEditor> e (m->createEditorAndMakeActive()); e->setTopLeftPosition (0, 0); e->addToDesktop (juce::ComponentPeer::windowHasTitleBar); e->setVisible (true);
    std::atomic<bool> ende { false }, kaputt { false }; std::atomic<int> bloecke { 0 }, runden { 0 }; juce::String absturz, befund;

    std::thread host ([&]
    {
        juce::Random z (11); const int kanaele = juce::jmax (2, m->getTotalNumInputChannels(), m->getTotalNumOutputChannels());
        try
        {
            while (! ende)
                for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int bl : { 64, 512, 1024 })
                {
                    if (ende) break;
                    m->releaseResources(); m->setRateAndBufferSizeDetails (sr, bl); m->prepareToPlay (sr, bl); ++runden;
                    juce::AudioBuffer<float> b (kanaele, bl); juce::MidiBuffer midi;
                    for (int i = 0; i < 10 && ! ende; ++i)
                    {
                        for (int k = 0; k < 6; ++k) { auto* p = m->getParameters()[z.nextInt (m->getParameters().size())]; p->setValueNotifyingHost (z.nextFloat()); }
                        for (int c = 0; c < kanaele; ++c) for (int x = 0; x < bl; ++x) b.setSample (c, x, z.nextFloat() - 0.5f);
                        midi.clear(); if (m->acceptsMidi()) midi.addEvent (i % 2 ? juce::MidiMessage::noteOff (1, 40 + i / 2) : juce::MidiMessage::noteOn (1, 40 + i / 2, 0.8f), z.nextInt (bl));
                        { const juce::ScopedLock l (m->getCallbackLock()); m->processBlock (b, midi); }
                        for (int c = 0; c < m->getMainBusNumOutputChannels(); ++c) for (int x = 0; x < bl; ++x) if (! std::isfinite (b.getSample (c, x)) && ! kaputt.exchange (true)) { befund << sr << " Hz, Block " << bl << ", Runde " << i << ", Sample " << x << ":"; for (auto* p : m->getParameters()) if (auto* q = dynamic_cast<juce::RangedAudioParameter*> (p); q != nullptr && std::abs (q->getValue() - q->getDefaultValue()) > 1e-6f) befund << " " << q->getParameterID() << "=" << q->convertFrom0to1 (q->getValue()); }
                        kopf.ppq += bl / sr * kopf.bpm / 60; ++bloecke;
                    }
                    if (z.nextInt (3) == 0) { juce::MemoryBlock s; m->getStateInformation (s); m->setStateInformation (s.getData(), (int) s.getSize()); }
                }
        }
        catch (const std::exception& x) { absturz = x.what(); }
    });

    juce::Random z (23); const auto stop = juce::Time::getMillisecondCounter() + (juce::uint32) (sekunden * 1000); int gewaehlt = 0;
    while (juce::Time::getMillisecondCounter() < stop) { pumpen (40); if (m->werkZahl() > 0 && ++gewaehlt % 4 == 0) m->waehleWerk (z.nextInt (m->werkZahl())); }
    ende = true; host.join(); pumpen (60); m->editorBeingDeleted (e.get()); e.reset(); m->setPlayHead (nullptr);
    pruefe (absturz.isEmpty() && ! kaputt, name + ": Host im Nebenfaden, " + String (runden.load()) + " Neustarts und " + String (bloecke.load()) + " Bloecke neben der Oberflaeche" + (absturz.isEmpty() ? String() : ", Absturz: " + absturz)); if (befund.isNotEmpty()) std::cout << "       erster ungueltiger Wert: " << befund << std::endl;
}
