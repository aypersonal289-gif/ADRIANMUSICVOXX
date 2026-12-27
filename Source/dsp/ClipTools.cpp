#include "ClipTools.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace amv
{
WordRange detectFirstWord (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    const int total = audio.getNumSamples();
    const int channels = audio.getNumChannels();
    const int hop = juce::jmax (1, (int) std::round (sampleRate * 0.005));
    const int frames = total / hop;

    WordRange fallback;
    fallback.length = juce::jmin (0.3, total / sampleRate);
    if (frames < 4 || channels == 0)
        return fallback;

    std::vector<float> env ((size_t) frames, 0.0f);
    for (int f = 0; f < frames; ++f)
    {
        float energy = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            const float rms = audio.getRMSLevel (c, f * hop, hop);
            energy = juce::jmax (energy, rms);
        }
        env[(size_t) f] = energy;
    }

    auto sorted = env;
    std::sort (sorted.begin(), sorted.end());
    const float peak = sorted.back();
    const float floorLevel = sorted[sorted.size() / 10];
    // Umbral: por encima del ruido de fondo, sin superar el 25 % del pico.
    const float threshold = juce::jmax (0.004f, juce::jmin (peak * 0.25f,
                                        juce::jmax (floorLevel * 3.0f, peak * 0.05f)));
    if (peak < threshold)
        return fallback;

    const int minOnset = 4;    // 20 ms sostenidos (ignora chasquidos)
    const int silence = 16;    // 80 ms de silencio cierran la palabra
    const int minWord = 16;    // antes de 80 ms no se corta por transitorio
    const int maxWord = 400;   // 2 s como limite

    int onset = -1;
    for (int f = 0, run = 0; f < frames; ++f)
    {
        run = env[(size_t) f] > threshold ? run + 1 : 0;
        if (run >= minOnset) { onset = f - run + 1; break; }
    }
    if (onset < 0)
        return fallback;

    int end = juce::jmin (frames, onset + maxWord);
    float wordPeak = 0.0f, valley = 1.0e9f;
    for (int f = onset, quiet = 0; f < juce::jmin (frames, onset + maxWord); ++f)
    {
        const float v = env[(size_t) f];
        quiet = v < threshold * 0.7f ? quiet + 1 : 0;
        if (quiet >= silence) { end = f - quiet + 1; break; }

        wordPeak = juce::jmax (wordPeak, v);
        if (f - onset >= minWord)
        {
            // Nuevo transitorio: valle profundo seguido de una subida brusca.
            if (v < wordPeak * 0.3f)
                valley = juce::jmin (valley, v);
            else if (valley < 1.0e8f && v > juce::jmax (threshold, valley * 3.0f) && v > wordPeak * 0.5f)
            {
                end = f;
                break;
            }
        }
    }

    const int first = juce::jmax (0, onset * hop - hop); // 5 ms de margen
    const int last = juce::jmin (total, end * hop);
    WordRange r;
    r.start = first / sampleRate;
    r.length = juce::jmax (0.02, (last - first) / sampleRate);
    r.found = true;
    return r;
}

juce::AudioBuffer<float> makeReverseSwell (const juce::AudioBuffer<float>& audio,
                                           int start, int length, float size, double sampleRate)
{
    const int channels = audio.getNumChannels();
    start = juce::jlimit (0, juce::jmax (0, audio.getNumSamples() - 1), start);
    length = juce::jlimit (0, audio.getNumSamples() - start, length);
    const int tail = (int) std::round ((0.2 + 1.8 * juce::jlimit (0.0f, 1.0f, size)) * sampleRate);

    juce::AudioBuffer<float> work (2, length + tail);
    work.clear();
    if (length == 0 || channels == 0)
        return juce::AudioBuffer<float> (2, 0);

    float wordPeak = 0.0f;
    for (int c = 0; c < 2; ++c)
    {
        const int src = juce::jmin (c, channels - 1);
        work.copyFrom (c, 0, audio, src, start, length);
        wordPeak = juce::jmax (wordPeak, work.getMagnitude (c, 0, length));
        work.reverse (c, 0, length);
    }

    juce::Reverb reverb;
    reverb.setSampleRate (sampleRate);
    juce::Reverb::Parameters p;
    p.roomSize = 0.45f + 0.5f * size;
    p.damping = 0.35f;
    p.wetLevel = 1.0f;
    p.dryLevel = 0.0f;
    p.width = 1.0f;
    reverb.setParameters (p);
    reverb.processStereo (work.getWritePointer (0), work.getWritePointer (1), work.getNumSamples());

    // La cola posterior a la palabra invertida, dada la vuelta, es la subida previa.
    juce::AudioBuffer<float> swell (2, tail);
    for (int c = 0; c < 2; ++c)
    {
        swell.copyFrom (c, 0, work, c, length, tail);
        swell.reverse (c, 0, tail);
    }

    const float peak = swell.getMagnitude (0, tail);
    if (peak > 1.0e-6f)
        swell.applyGain (0.8f * wordPeak / peak);

    const int fadeIn = juce::jmin (tail / 4, (int) (0.02 * sampleRate));
    const int fadeOut = juce::jmin (tail / 4, (int) (0.003 * sampleRate));
    swell.applyGainRamp (0, fadeIn, 0.0f, 1.0f);
    swell.applyGainRamp (tail - fadeOut, fadeOut, 1.0f, 0.0f);
    return swell;
}

juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& in, double fromRate, double toRate)
{
    if (std::abs (fromRate - toRate) < 0.5 || in.getNumSamples() == 0)
        return in;

    const double ratio = fromRate / toRate;
    const int outLength = (int) std::floor (in.getNumSamples() / ratio);
    juce::AudioBuffer<float> out (in.getNumChannels(), outLength);

    for (int c = 0; c < in.getNumChannels(); ++c)
    {
        juce::WindowedSincInterpolator interpolator;
        const int latency = (int) std::round (juce::WindowedSincInterpolator::getBaseLatency() / ratio);
        std::vector<float> temp ((size_t) (outLength + latency), 0.0f);
        std::vector<float> padded ((size_t) (in.getNumSamples() + 1024), 0.0f);
        std::copy (in.getReadPointer (c), in.getReadPointer (c) + in.getNumSamples(), padded.begin());
        interpolator.process (ratio, padded.data(), temp.data(), outLength + latency,
                              (int) padded.size(), 0);
        out.copyFrom (c, 0, temp.data() + latency, outLength);
    }
    return out;
}
}
