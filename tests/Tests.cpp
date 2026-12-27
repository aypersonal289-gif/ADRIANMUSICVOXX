// Pruebas del motor y del procesador. Uso: AmvTests [captura.png]
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <cstdlib>
#include <new>

// Cuenta reservas de memoria hechas mientras se ejecuta el hilo de "audio".
static thread_local bool watchAllocations = false;
static std::atomic<int> allocations { 0 };
void* operator new (std::size_t n)
{
    if (watchAllocations) ++allocations;
    if (auto* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept              { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

using namespace amv;
static int failures = 0;
#define CHECK(cond, what) do { if (! (cond)) { ++failures; std::printf ("  FALLO: %s (linea %d)\n", what, __LINE__); } } while (0)

/** Voz sintetica: rafagas armonicas separadas por silencios. */
static juce::AudioBuffer<float> makeVoice (double sr, double seconds)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    b.clear();
    juce::Random random (7);
    for (double start = 0.25, i = 0; start < seconds - 0.5; start += 0.6, ++i)
        for (int n = 0; n < (int) (0.3 * sr); ++n)
        {
            const double t = n / sr;
            const double env = juce::jmin (1.0, t / 0.008) * juce::jmin (1.0, (0.3 - t) / 0.05);
            double v = 0.0;
            for (int h = 1; h < 12; ++h)
                v += std::sin (juce::MathConstants<double>::twoPi * (140.0 + 9 * i) * h * t) / h;
            const float s = (float) (0.3 * env * v) + (random.nextFloat() - 0.5f) * 0.002f;
            b.setSample (0, (int) (start * sr) + n, s);
            b.setSample (1, (int) (start * sr) + n, s);
        }
    return b;
}

static void setParam (VoxProcessor& p, const char* id, float realValue)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (realValue));
}

static void run (VoxProcessor& p, juce::AudioBuffer<float>& block)
{
    juce::MidiBuffer midi;
    watchAllocations = true;
    p.processBlock (block, midi);
    watchAllocations = false;
}

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int n = 0; n < b.getNumSamples(); ++n)
            if (! std::isfinite (b.getSample (c, n)) || std::abs (b.getSample (c, n)) > 8.0f)
                return false;
    return true;
}

static void testRate (double sr, int blockSize)
{
    std::printf ("%.1f kHz, bloque %d\n", sr / 1000.0, blockSize);
    VoxProcessor p;
    p.setRateAndBufferSizeDetails (sr, blockSize);
    p.prepareToPlay (sr, blockSize);
    juce::AudioBuffer<float> block (2, blockSize);

    // Sin reproduccion la entrada pasa intacta.
    for (int i = 0; i < blockSize; ++i) { block.setSample (0, i, 0.25f); block.setSample (1, i, -0.25f); }
    run (p, block);
    CHECK (block.getSample (0, blockSize - 1) == 0.25f && block.getSample (1, 0) == -0.25f, "paso directo");

    // CAPTURE por el hilo de audio hasta el limite de 12 s.
    const auto voice = makeVoice (sr, 13.0);
    p.toggleCapture();
    for (int pos = 0; pos + blockSize <= voice.getNumSamples(); pos += blockSize)
    {
        for (int c = 0; c < 2; ++c) block.copyFrom (c, 0, voice, c, pos, blockSize);
        run (p, block);
    }
    p.flushPendingWork();
    CHECK (std::abs (p.getTakeSeconds() - 12.0) < 0.001, "captura limitada a 12 s");

    double start = 0, length = 0;
    p.getSelection (start, length);
    CHECK (std::abs (start - 0.25) < 0.02 && std::abs (length - 0.3) < 0.04, "deteccion de la primera palabra");
    std::printf ("  palabra: inicio %.3f s, duracion %.0f ms\n", start, length * 1000.0);

    // Duracion exacta del stutter: 4 x 1/32 a 120 BPM = 250 ms.
    auto out = p.renderStutter();
    CHECK (std::abs (out.getNumSamples() - 0.25 * sr) <= 1.0, "duracion 4 x 62,5 ms");
    CHECK (finite (out) && out.getMagnitude (0, out.getNumSamples()) > 0.01f, "render audible");
    const int rep = (int) std::llround (0.0625 * sr);
    CHECK (std::abs (out.getSample (0, 0)) < 1.0e-4f && std::abs (out.getSample (0, rep)) < 1.0e-3f
           && std::abs (out.getSample (0, out.getNumSamples() - 1)) < 1.0e-3f, "microfundidos en los cortes");
    CHECK (out.getRMSLevel (0, 3 * rep, rep) > out.getRMSLevel (0, 0, rep) * 1.2f, "fade in creciente");

    // Tiempo real == exportacion (fuera de las rampas de entrada y salida).
    p.preview();
    juce::AudioBuffer<float> live (2, out.getNumSamples());
    for (int pos = 0; pos < live.getNumSamples(); pos += blockSize)
    {
        block.clear();
        run (p, block);
        const int n = juce::jmin (blockSize, live.getNumSamples() - pos);
        for (int c = 0; c < 2; ++c) live.copyFrom (c, pos, block, c, 0, n);
    }
    float error = 0;
    const int ramp = (int) (0.005 * sr);
    for (int i = ramp; i < live.getNumSamples() - ramp; ++i)
        error = juce::jmax (error, std::abs (live.getSample (0, i) - out.getSample (0, i)));
    CHECK (error < 1.0e-6f, "preview igual que el render");

    // PAN extremo silencia el canal contrario.
    setParam (p, ID::pan, 100.0f);
    auto panned = p.renderStutter();
    CHECK (panned.getMagnitude (0, 0, panned.getNumSamples()) < 1.0e-4f, "pan a la derecha");
    setParam (p, ID::pan, 0.0f);

    // Tresillos y todas las opciones de REPEATS / RATE.
    for (int r = 0; r < 7; ++r)
        for (int q = 0; q < 7; ++q)
        {
            setParam (p, ID::repeats, (float) r);
            setParam (p, ID::rate, (float) q);
            const double expected = repeatChoices[r] * 0.5 * rateBeats[q] * sr;
            CHECK (std::abs (p.renderStutter().getNumSamples() - expected) <= 1.0, "duracion repeats x rate");
        }
    setParam (p, ID::repeats, 2); setParam (p, ID::rate, 5);

    // Todos los efectos.
    for (auto* id : { ID::chorusOn, ID::phoneOn, ID::backverbOn })
        setParam (p, id, 1.0f);
    auto fx = p.renderStutter();
    const double swell = (0.2 + 1.8 * 0.722) * sr;
    CHECK (std::abs (fx.getNumSamples() - (swell + 0.25 * sr + 0.06 * sr)) < 0.01 * sr, "backverb antecede a la palabra");
    CHECK (finite (fx), "efectos estables");
    const int q = (int) (swell / 4);
    CHECK (fx.getRMSLevel (0, 3 * q, q) > fx.getRMSLevel (0, 0, q), "la reverb invertida crece");

    // Automatizacion y cambios de seleccion durante la reproduccion.
    p.preview();
    juce::Random random (3);
    for (int i = 0; i < (int) (3 * sr / blockSize); ++i)
    {
        for (auto* param : p.getParameters())
            if (random.nextInt (8) == 0) param->setValue (random.nextFloat());
        if (i % 16 == 0) { p.setSelection (random.nextDouble() * 11.0, random.nextDouble() * 0.5); p.preview(); }
        block.clear();
        run (p, block);
        if (! finite (block)) { CHECK (false, "salida no finita con automatizacion"); break; }
    }
    p.playWord();
    block.clear();
    run (p, block);

    // Estado: parametros, ajustes y audio.
    p.setSelection (0.85, 0.2);
    p.setUserBpm (97.0); p.setUserTimeSig (6, 8); p.setMicroFadeMs (5.0f);
    for (auto* id : { ID::chorusOn, ID::phoneOn })  setParam (p, id, 1.0f);
    const auto before = p.renderStutter();
    juce::MemoryBlock state;
    p.getStateInformation (state);
    VoxProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());
    restored.setRateAndBufferSizeDetails (sr, blockSize);
    restored.prepareToPlay (sr, blockSize);
    const auto after = restored.renderStutter();
    bool same = before.getNumSamples() == after.getNumSamples();
    for (int i = 0; same && i < before.getNumSamples(); ++i)
        same = std::abs (before.getSample (0, i) - after.getSample (0, i)) < 1.0e-6f;
    CHECK (same, "el estado recupera el mismo sonido");
    CHECK (restored.getBpm() == 97.0 && restored.getMicroFadeMs() == 5.0f, "ajustes recuperados");

    // Cambio de frecuencia con una toma cargada.
    restored.prepareToPlay (48000.0, blockSize);
    CHECK (finite (restored.renderStutter()) && std::abs (restored.getTakeSeconds() - 12.0) < 0.01, "remuestreo");

    // Datos de estado danados: no debe fallar.
    restored.setStateInformation ("basura de prueba", 16);
    restored.setStateInformation (state.getData(), (int) state.getSize() / 2);

    // WAV de 24 bits.
    restored.setExportFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("amv_test"));
    restored.setStateInformation (state.getData(), (int) state.getSize());
    restored.setExportFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("amv_test"));
    const auto file = restored.exportStutter();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    CHECK (reader != nullptr && reader->bitsPerSample == 24 && reader->sampleRate == 48000.0, "WAV 24 bits");
    file.deleteFile();
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double rates[] = { 44100, 48000, 88200, 96000, 176400, 192000 };
    const int blocks[] = { 64, 512, 32, 1024, 256, 2048 };
    for (int i = 0; i < 6; ++i)
        testRate (rates[i], blocks[i]);

    // Mono y detector sin voz.
    {
        juce::AudioBuffer<float> silence (1, 48000);
        silence.clear();
        const auto w = detectFirstWord (silence, 48000.0);
        CHECK (! w.found && std::abs (w.length - 0.3) < 1.0e-9, "300 ms sin palabra");
    }
    CHECK (allocations.load() == 0, "processBlock no reserva memoria");
    std::printf ("reservas en processBlock: %d\n", allocations.load());

    if (argc > 1) // captura de la interfaz a tamano base
    {
        juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone);
        VoxProcessor p;
        p.prepareToPlay (48000, 512);
        const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        auto snapshot = [&p] (const juce::File& f)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            ed->setSize (VoxEditor::baseWidth, VoxEditor::baseHeight);
            static_cast<VoxEditor*> (ed.get())->refresh();
            const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            f.deleteFile();
            juce::FileOutputStream stream (f);
            juce::PNGImageFormat().writeImageToStream (image, stream);
        };
        snapshot (out.getSiblingFile ("empty.png"));
        p.setTake (makeVoice (48000, 12.0), 48000, true);
        p.setUiScale (1.0f);
        snapshot (out);
    }

    std::printf (failures == 0 ? "TODAS LAS PRUEBAS PASAN\n" : "%d FALLOS\n", failures);
    return failures == 0 ? 0 : 1;
}
