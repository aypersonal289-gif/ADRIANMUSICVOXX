#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/ClipTools.h"
#include "dsp/StutterEngine.h"

namespace amv
{
namespace ID
{
inline constexpr auto repeats = "repeats", rate = "rate", fadeIn = "fadeIn", pan = "pan", output = "output",
    chorusOn = "chorusOn", chorusDepth = "chorusDepth", chorusMix = "chorusMix",
    phoneOn = "phoneOn", phoneTone = "phoneTone", phoneMix = "phoneMix",
    backverbOn = "backverbOn", backverbSize = "backverbSize", backverbMix = "backverbMix";
}

inline constexpr int repeatChoices[] = { 2, 3, 4, 6, 8, 12, 16 };
inline const juce::StringArray rateNames { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };
/** Duracion de cada RATE medida en negras. */
inline constexpr double rateBeats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
inline constexpr double maxCaptureSeconds = 12.0;

/** Entrega de Clips al hilo de audio sin bloqueos ni liberaciones en el. */
class ClipExchange
{
public:
    void publish (std::unique_ptr<const Clip> clip)   // hilo no-audio, serializado por el llamador
    {
        const Clip* raw = clip.get();
        if (clip != nullptr) owned.push_back (std::move (clip));
        current.store (raw);
        const Clip* busy = inUse.load();
        owned.erase (std::remove_if (owned.begin(), owned.end(),
                        [=] (const auto& c) { return c.get() != raw && c.get() != busy; }),
                     owned.end());
    }
    const Clip* acquire() noexcept                     // hilo de audio
    {
        const Clip* p = current.load();
        for (;;)
        {
            inUse.store (p);
            const Clip* q = current.load();
            if (q == p) return p;
            p = q;
        }
    }
    void release() noexcept { inUse.store (nullptr); }
    const Clip* peek() const noexcept { return current.load(); }

private:
    std::atomic<const Clip*> current { nullptr }, inUse { nullptr };
    std::vector<std::unique_ptr<const Clip>> owned;
};
}

class VoxProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    enum CaptureState { captureIdle, captureRequested, captureRecording, captureFinished };
    enum Command { cmdNone, cmdWord, cmdPreview, cmdStop };

    VoxProcessor();
    ~VoxProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                       { return true; }
    const juce::String getName() const override           { return "ADRIANMUSICVOX"; }
    bool acceptsMidi() const override                     { return false; }
    bool producesMidi() const override                    { return false; }
    double getTailLengthSeconds() const override          { return 0.0; }
    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const juce::String getProgramName (int) override      { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //== Acciones de la interfaz =============================================
    void toggleCapture();
    void playWord();
    void preview();

    bool isCapturing() const noexcept  { const int s = captureState.load(); return s != captureIdle; }
    bool hasTake() const               { return takeAvailable.load(); }
    amv::StutterEngine::Mode getPlayMode() const noexcept { return (amv::StutterEngine::Mode) playMode.load(); }
    double getPlayheadSeconds() const noexcept { return playheadSeconds.load(); }

    double getTakeSeconds() const;
    void getSelection (double& start, double& length) const;
    void setSelection (double start, double length);
    /** Picos min/max para dibujar; devuelve la duracion representada en segundos. */
    double getWaveform (std::vector<juce::Range<float>>& columns, int numColumns) const;
    juce::uint32 getTakeRevision() const noexcept { return takeRevision.load(); }

    /** Instala una toma (captura, estado recuperado o pruebas). */
    void setTake (juce::AudioBuffer<float> audio, double sampleRate, bool detectWord);
    /** Aplica de inmediato cambios pendientes (captura terminada, backverb). */
    void flushPendingWork();

    juce::AudioBuffer<float> renderStutter();
    juce::File exportStutter();   // WAV de 24 bits; File() si falla

    //== Tempo y ajustes =====================================================
    bool hasHostTempo() const noexcept { return hostBpm.load() > 0.0; }
    double getBpm() const noexcept     { const double h = hostBpm.load(); return h > 0.0 ? h : userBpm.load(); }
    void getTimeSig (int& num, int& den) const noexcept;
    void setUserBpm (double);
    void setUserTimeSig (int num, int den);
    float getMicroFadeMs() const noexcept { return microFadeMs.load(); }
    void setMicroFadeMs (float);
    float getUiScale() const noexcept     { return uiScale.load(); }
    void setUiScale (float);
    juce::File getExportFolder() const;
    void setExportFolder (const juce::File&);

    amv::EngineSettings currentSettings() const;
    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void finishCaptureIfReady();
    void rebuildClip();            // requiere modelLock
    void markStateChanged();
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    // Modelo (hilos no-audio)
    juce::CriticalSection modelLock;
    std::shared_ptr<const juce::AudioBuffer<float>> original, resampled;
    double originalRate = 44100.0, currentRate = 44100.0;
    double selStart = 0.0, selLength = 0.3;
    juce::File exportFolder;
    amv::ClipExchange clips;
    float builtSize = -1.0f;
    juce::uint32 stopRequestedAt = 0;

    // Compartido con el hilo de audio
    std::atomic<int> captureState { captureIdle }, captureLength { 0 }, command { cmdNone }, playMode { 0 };
    std::atomic<bool> captureStop { false }, takeAvailable { false };
    std::atomic<juce::uint32> takeRevision { 0 };
    std::atomic<double> playheadSeconds { -1.0 }, hostBpm { 0.0 }, userBpm { 120.0 };
    std::atomic<int> hostNum { 0 }, hostDen { 0 }, userNum { 4 }, userDen { 4 };
    std::atomic<float> microFadeMs { 3.0f }, uiScale { 0.65f };

    // Hilo de audio
    juce::AudioBuffer<float> captureBuffer, scratch;
    int captureChannels = 2;
    amv::StutterEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxProcessor)
};
