// Einstieg für jedes Plugin-Format. CMake bestimmt, welche Maschine hier gebaut wird.
#include MR_DATEI

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MR_KLASSE(); }
