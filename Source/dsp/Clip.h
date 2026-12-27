#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>

namespace amv
{
/** Datos inmutables que lee el hilo de audio: toma, seleccion y backverb. */
struct Clip
{
    std::shared_ptr<const juce::AudioBuffer<float>> audio; // a la frecuencia actual
    std::shared_ptr<const juce::AudioBuffer<float>> swell; // reverb invertida
    int selStart = 0;
    int selLength = 0;
};
}
