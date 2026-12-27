#pragma once
#include "Clip.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

namespace amv
{
struct EngineSettings
{
    int repeats = 4;
    double repeatSeconds = 0.0625;
    double microFadeSeconds = 0.003;
    float fadeIn = 0.5f;        // 0..1
    float pan = 0.0f;           // -1..1
    float outputDb = 0.0f;      // -60..+6
    bool chorusOn = false, phoneOn = false, backverbOn = false;
    float chorusDepth = 0.5f, chorusMix = 0.5f;
    float phoneTone = 0.5f, phoneMix = 0.61f;
    float backverbMix = 0.72f;
};

/** Motor de reproduccion. El mismo codigo sirve en tiempo real y al exportar.
    Solo prepare() reserva memoria. */
class StutterEngine
{
public:
    enum class Mode { idle, word, preview };

    void prepare (double sampleRate, int maxBlockSize);
    void start (Mode mode, const Clip& clip, const EngineSettings& s);
    void stop();                       // liberacion corta, sin clics
    void reset();

    /** Escribe (sustituye) `numSamples` muestras en left/right. `gate` recibe la
        cantidad 0..1 que debe ocupar esta salida frente a la entrada. */
    void process (const Clip* clip, const EngineSettings& s,
                  float* left, float* right, float* gate, int numSamples);

    Mode getMode() const noexcept          { return mode; }
    juce::int64 getPosition() const noexcept { return position; }
    juce::int64 getTotalLength() const noexcept { return totalLength; }
    /** Posicion de lectura dentro de la toma (para el cursor), o -1. */
    int getSourceReadPosition() const noexcept { return readPosition; }

private:
    void setTargets (const EngineSettings& s, bool immediate);
    float sourceSample (const Clip& clip, int channel, juce::int64 pos);
    float microFade (juce::int64 index, juce::int64 length) const;

    double rate = 44100.0;
    Mode mode = Mode::idle;
    juce::int64 position = 0, sourceLength = 0, totalLength = 0, swellLength = 0, stutterLength = 0;
    double repeatLength = 0.0;
    int repeats = 4, fadeSamples = 132, readPosition = -1;
    int releaseLeft = 0, releaseLength = 1, attackDone = 0;
    bool useBackverb = false, releasing = false;

    juce::SmoothedValue<float> fade, panL, panR, gain, chorusDepth, chorusMix,
                               phoneTone, phoneMix, backverbMix;

    // Chorus
    std::array<std::vector<float>, 2> delayLine;
    int delayWrite = 0;
    double lfoPhase = 0.0;

    // Phone
    juce::dsp::StateVariableTPTFilter<float> highPass1, highPass2, lowPass1, lowPass2;
    float lastTone = -1.0f;
};
}
