#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace amv
{
/** Funciones de preparacion de audio. No se llaman desde el hilo de audio. */

struct WordRange { double start = 0.0, length = 0.3; bool found = false; }; // segundos

/** Primera palabra por transitorios y silencios; 300 ms si no hay ninguna. */
WordRange detectFirstWord (const juce::AudioBuffer<float>& audio, double sampleRate);

/** Reverb invertida que crece hacia la entrada de la palabra. size: 0..1 */
juce::AudioBuffer<float> makeReverseSwell (const juce::AudioBuffer<float>& audio,
                                           int start, int length, float size, double sampleRate);

juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& in, double fromRate, double toRate);
}
