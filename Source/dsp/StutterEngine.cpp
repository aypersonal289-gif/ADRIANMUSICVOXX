#include "StutterEngine.h"
#include <cmath>

namespace amv
{
void StutterEngine::prepare (double sampleRate, int maxBlockSize)
{
    rate = sampleRate;
    releaseLength = juce::jmax (1, (int) (0.004 * rate));

    const auto delaySize = (size_t) (0.05 * rate) + 8;
    for (auto& d : delayLine)
        d.assign (delaySize, 0.0f);

    const juce::dsp::ProcessSpec spec { rate, (juce::uint32) juce::jmax (1, maxBlockSize), 2 };
    for (auto* f : { &highPass1, &highPass2, &lowPass1, &lowPass2 })
        f->prepare (spec);
    highPass1.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highPass2.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowPass1.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    lowPass2.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    for (auto* v : { &fade, &panL, &panR, &gain, &chorusDepth, &chorusMix,
                     &phoneTone, &phoneMix, &backverbMix })
        v->reset (rate, 0.02);

    reset();
}

void StutterEngine::reset()
{
    mode = Mode::idle;
    position = 0;
    releasing = false;
    readPosition = -1;
    for (auto& d : delayLine)
        std::fill (d.begin(), d.end(), 0.0f);
    delayWrite = 0;
    lfoPhase = 0.0;
    lastTone = -1.0f;
    for (auto* f : { &highPass1, &highPass2, &lowPass1, &lowPass2 })
        f->reset();
}

void StutterEngine::setTargets (const EngineSettings& s, bool immediate)
{
    const float theta = (juce::jlimit (-1.0f, 1.0f, s.pan) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    const float root2 = juce::MathConstants<float>::sqrt2; // centro = ganancia unidad

    auto set = [immediate] (juce::SmoothedValue<float>& v, float target)
    {
        if (immediate) v.setCurrentAndTargetValue (target);
        else           v.setTargetValue (target);
    };

    set (fade, s.fadeIn);
    set (panL, root2 * std::cos (theta));
    set (panR, root2 * std::sin (theta));
    set (gain, juce::Decibels::decibelsToGain (s.outputDb, -60.0f));
    set (chorusDepth, s.chorusDepth);
    set (chorusMix, s.chorusOn ? s.chorusMix : 0.0f);
    set (phoneTone, s.phoneTone);
    set (phoneMix, s.phoneOn ? s.phoneMix : 0.0f);
    set (backverbMix, s.backverbOn ? s.backverbMix : 0.0f);
}

void StutterEngine::start (Mode newMode, const Clip& clip, const EngineSettings& s)
{
    reset();
    mode = newMode;
    setTargets (s, true);
    fadeSamples = juce::jmax (1, (int) std::round (s.microFadeSeconds * rate));
    repeats = juce::jmax (1, s.repeats);
    repeatLength = juce::jmax (1.0, s.repeatSeconds * rate);
    attackDone = 0;

    if (mode == Mode::word)
    {
        useBackverb = false;
        swellLength = 0;
        stutterLength = clip.selLength;
        sourceLength = totalLength = stutterLength;
    }
    else
    {
        useBackverb = s.backverbOn && clip.swell != nullptr;
        swellLength = useBackverb ? clip.swell->getNumSamples() : 0;
        stutterLength = (juce::int64) std::llround (repeatLength * repeats);
        sourceLength = swellLength + stutterLength;
        const bool hasTail = s.chorusOn || s.phoneOn;
        totalLength = sourceLength + (hasTail ? (juce::int64) (0.06 * rate) : 0);
    }
}

void StutterEngine::stop()
{
    if (mode != Mode::idle && ! releasing)
    {
        releasing = true;
        releaseLeft = releaseLength;
    }
}

float StutterEngine::microFade (juce::int64 index, juce::int64 length) const
{
    const auto f = juce::jmin ((juce::int64) fadeSamples, length / 2);
    if (f <= 0)
        return 1.0f;
    const auto edge = juce::jmin (index, length - 1 - index);
    if (edge >= f)
        return 1.0f;
    const float x = (float) edge / (float) f;
    return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * x);
}

float StutterEngine::sourceSample (const Clip& clip, int channel, juce::int64 pos)
{
    const auto& audio = *clip.audio;
    const int c = juce::jmin (channel, audio.getNumChannels() - 1);
    const int available = juce::jmax (0, juce::jmin (clip.selLength, audio.getNumSamples() - clip.selStart));

    juce::int64 index = pos, segment = available;

    if (mode == Mode::preview)
    {
        // Limites redondeados a muestra: no se acumula deriva en tresillos.
        auto rep = (juce::int64) ((double) pos / repeatLength);
        auto begin = (juce::int64) std::llround ((double) rep * repeatLength);
        if (begin > pos)
            begin = (juce::int64) std::llround ((double) --rep * repeatLength);
        auto end = (juce::int64) std::llround ((double) (rep + 1) * repeatLength);
        if (pos >= end)
        {
            begin = end;
            end = (juce::int64) std::llround ((double) (++rep + 1) * repeatLength);
        }
        index = pos - begin;
        segment = juce::jmin (end - begin, (juce::int64) available);
    }

    if (index >= segment)
        return 0.0f;

    if (channel == 0)
        readPosition = clip.selStart + (int) index;

    return audio.getSample (c, clip.selStart + (int) index) * microFade (index, segment);
}

void StutterEngine::process (const Clip* clip, const EngineSettings& s,
                             float* left, float* right, float* gate, int numSamples)
{
    setTargets (s, false);
    const bool valid = clip != nullptr && clip->audio != nullptr && clip->audio->getNumSamples() > 0;
    if (! valid)
        mode = Mode::idle;

    const int delaySize = (int) delayLine[0].size();

    for (int n = 0; n < numSamples; ++n)
    {
        if (mode == Mode::idle)
        {
            left[n] = right[n] = gate[n] = 0.0f;
            continue;
        }

        float l = 0.0f, r = 0.0f;
        readPosition = -1;

        if (mode == Mode::word)
        {
            if (position < sourceLength)
            {
                l = sourceSample (*clip, 0, position);
                r = sourceSample (*clip, 1, position);
            }
        }
        else
        {
            const float bv = backverbMix.getNextValue();
            const float fd = fade.getNextValue();

            if (position < swellLength)
            {
                if (clip->swell != nullptr && position < clip->swell->getNumSamples())
                {
                    l = clip->swell->getSample (0, (int) position) * bv;
                    r = clip->swell->getSample (1, (int) position) * bv;
                }
            }
            else if (position < sourceLength)
            {
                l = sourceSample (*clip, 0, position - swellLength);
                r = sourceSample (*clip, 1, position - swellLength);
            }

            // PHONE: pasabanda de 24 dB/oct con saturacion suave.
            const float tone = phoneTone.getNextValue();
            if (std::abs (tone - lastTone) > 0.001f)
            {
                lastTone = tone;
                const float centre = 700.0f * std::pow (4.0f, tone);
                const float limit = (float) (rate * 0.45);
                highPass1.setCutoffFrequency (centre / 2.2f);
                highPass2.setCutoffFrequency (centre / 2.2f);
                lowPass1.setCutoffFrequency (juce::jmin (limit, centre * 2.2f));
                lowPass2.setCutoffFrequency (juce::jmin (limit, centre * 2.2f));
            }
            auto phone = [this] (int ch, float x)
            {
                x = highPass2.processSample (ch, highPass1.processSample (ch, x));
                x = lowPass2.processSample (ch, lowPass1.processSample (ch, x));
                return std::tanh (2.5f * x) * 0.6f;
            };
            const float pm = phoneMix.getNextValue();
            const float pl = phone (0, l), pr = phone (1, r);
            l += pm * (pl - l);
            r += pm * (pr - r);

            // CHORUS: retardo modulado, LFO desfasado 90 grados entre canales.
            const float depth = chorusDepth.getNextValue();
            const float cm = chorusMix.getNextValue();
            delayLine[0][(size_t) delayWrite] = l;
            delayLine[1][(size_t) delayWrite] = r;
            float wet[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const double mod = std::sin (lfoPhase + ch * juce::MathConstants<double>::halfPi);
                const double delay = (0.015 + 0.007 * depth * mod) * rate;
                double readAt = delayWrite - delay;
                if (readAt < 0.0) readAt += delaySize;
                const int i0 = (int) readAt % delaySize;
                const int i1 = (i0 + 1) % delaySize;
                const float frac = (float) (readAt - std::floor (readAt));
                wet[ch] = delayLine[(size_t) ch][(size_t) i0] * (1.0f - frac)
                        + delayLine[(size_t) ch][(size_t) i1] * frac;
            }
            delayWrite = (delayWrite + 1) % delaySize;
            lfoPhase += juce::MathConstants<double>::twoPi * 0.9 / rate;
            if (lfoPhase > juce::MathConstants<double>::twoPi)
                lfoPhase -= juce::MathConstants<double>::twoPi;
            l = l * (1.0f - 0.4f * cm) + wet[0] * 0.8f * cm;
            r = r * (1.0f - 0.4f * cm) + wet[1] * 0.8f * cm;

            // FADE IN a lo largo del stutter (la backverb ya crece por si sola).
            if (position >= swellLength)
            {
                const float progress = juce::jlimit (0.0f, 1.0f,
                    (float) (position - swellLength) / (float) juce::jmax ((juce::int64) 1, stutterLength - 1));
                const float g = 1.0f - fd * (1.0f - progress);
                l *= g;
                r *= g;
            }
            else
            {
                l *= 1.0f - fd;
                r *= 1.0f - fd;
            }

            const float out = gain.getNextValue();
            l *= panL.getNextValue() * out;
            r *= panR.getNextValue() * out;
        }

        // Transicion entrada <-> reproduccion.
        float g = 1.0f;
        if (attackDone < releaseLength)
            g = (float) attackDone++ / (float) releaseLength;
        if (releasing)
            g *= (float) releaseLeft / (float) releaseLength;
        else if (position >= totalLength - releaseLength)
            g *= (float) juce::jmax ((juce::int64) 0, totalLength - position) / (float) releaseLength;

        float outputRamp = 1.0f; // la cola de efectos tambien termina en cero
        if (mode == Mode::preview && totalLength > sourceLength && position > totalLength - releaseLength)
            outputRamp = (float) juce::jmax ((juce::int64) 0, totalLength - position) / (float) releaseLength;

        left[n] = l * outputRamp;
        right[n] = r * outputRamp;
        gate[n] = g;

        ++position;
        if (releasing && --releaseLeft <= 0)
            mode = Mode::idle;
        if (position >= totalLength)
            mode = Mode::idle;
    }

    if (mode == Mode::idle)
        readPosition = -1;
}
}
