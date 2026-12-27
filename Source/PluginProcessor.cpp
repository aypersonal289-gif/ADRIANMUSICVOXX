#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using namespace amv;

VoxProcessor::VoxProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    exportFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                       .getChildFile ("ADRIANMUSICVOX");
    startTimerHz (30);
}

VoxProcessor::~VoxProcessor() { stopTimer(); }

juce::AudioProcessorValueTreeState::ParameterLayout VoxProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = [&layout] (const char* id, const String& name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
            NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("%")));
    };
    auto toggle = [&layout] (const char* id, const String& name)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, false));
    };

    StringArray repeatNames;
    for (int r : repeatChoices)
        repeatNames.add (String (r));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::repeats, 1 }, "Repeats", repeatNames, 2));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::rate, 1 }, "Rate", rateNames, 5));
    percent (ID::fadeIn, "Fade In", 50.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::pan, 1 }, "Pan",
        NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));

    // -60..+6 dB con 0 dB situado en las 3 en punto (5/6 del recorrido).
    const float skew = (float) (std::log (5.0 / 6.0) / std::log (60.0 / 66.0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::output, 1 }, "Output",
        NormalisableRange<float> (-60.0f, 6.0f, 0.0f, skew), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    toggle  (ID::chorusOn, "Chorus On");
    percent (ID::chorusDepth, "Chorus Depth", 50.0f);
    percent (ID::chorusMix, "Chorus Mix", 50.0f);
    toggle  (ID::phoneOn, "Phone On");
    percent (ID::phoneTone, "Phone Tone", 50.0f);
    percent (ID::phoneMix, "Phone Mix", 61.1f);
    toggle  (ID::backverbOn, "Backverb On");
    percent (ID::backverbSize, "Backverb Size", 72.2f);
    percent (ID::backverbMix, "Backverb Mix", 72.2f);
    return layout;
}

bool VoxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

void VoxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock sl (modelLock);

    // Una grabacion en curso se cierra antes de cambiar el buffer.
    if (captureState.load() == captureRecording)
        captureState.store (captureFinished);
    finishCaptureIfReady();

    currentRate = sampleRate;
    captureBuffer.setSize (2, (int) std::ceil (maxCaptureSeconds * sampleRate), false, true, false);
    scratch.setSize (3, juce::jmax (32, samplesPerBlock), false, true, false);
    engine.prepare (sampleRate, juce::jmax (32, samplesPerBlock));
    command.store (cmdNone);
    playMode.store (0);

    resampled.reset();
    rebuildClip();
}

void VoxProcessor::releaseResources()
{
    if (captureState.load() == captureRecording)
        captureState.store (captureFinished);
    engine.reset();
    playMode.store (0);
}

EngineSettings VoxProcessor::currentSettings() const
{
    EngineSettings s;
    s.repeats = repeatChoices[juce::jlimit (0, 6, (int) value (ID::repeats))];
    s.repeatSeconds = 60.0 / getBpm() * rateBeats[juce::jlimit (0, 6, (int) value (ID::rate))];
    s.microFadeSeconds = microFadeMs.load() * 0.001;
    s.fadeIn = value (ID::fadeIn) * 0.01f;
    s.pan = value (ID::pan) * 0.01f;
    s.outputDb = value (ID::output);
    s.chorusOn = value (ID::chorusOn) > 0.5f;
    s.chorusDepth = value (ID::chorusDepth) * 0.01f;
    s.chorusMix = value (ID::chorusMix) * 0.01f;
    s.phoneOn = value (ID::phoneOn) > 0.5f;
    s.phoneTone = value (ID::phoneTone) * 0.01f;
    s.phoneMix = value (ID::phoneMix) * 0.01f;
    s.backverbOn = value (ID::backverbOn) > 0.5f;
    s.backverbMix = value (ID::backverbMix) * 0.01f;
    return s;
}

void VoxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());

    for (int c = numIn; c < numOut; ++c)
    {
        if (numIn == 1) buffer.copyFrom (c, 0, buffer, 0, 0, numSamples);
        else            buffer.clear (c, 0, numSamples);
    }

    // Tempo del DAW (en Standalone se usa el editable).
    double bpm = 0.0;
    int num = 0, den = 0;
    if (wrapperType != wrapperType_Standalone)
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                if (auto t = pos->getBpm()) bpm = *t;
                if (auto ts = pos->getTimeSignature()) { num = ts->numerator; den = ts->denominator; }
            }
    hostBpm.store (bpm);
    hostNum.store (num);
    hostDen.store (den);

    // Captura de la entrada, antes de sobrescribir el buffer.
    int state = captureState.load();
    if (state == captureRequested)
    {
        captureChannels = juce::jlimit (1, 2, numIn);
        captureLength.store (0);
        captureState.compare_exchange_strong (state, captureRecording);
        state = captureState.load();
    }
    if (state == captureRecording && numIn > 0)
    {
        const int written = captureLength.load();
        const int n = juce::jmin (numSamples, captureBuffer.getNumSamples() - written);
        for (int c = 0; c < 2; ++c)
            captureBuffer.copyFrom (c, written, buffer, juce::jmin (c, captureChannels - 1), 0, n);
        captureLength.store (written + n);
        if (written + n >= captureBuffer.getNumSamples() || captureStop.load())
            captureState.compare_exchange_strong (state, captureFinished);
    }

    // Reproduccion.
    auto settings = currentSettings();
    if (numOut < 2)
        settings.pan = 0.0f;

    const Clip* clip = clips.acquire();
    const int cmd = command.exchange (cmdNone);
    if (cmd == cmdStop)
        engine.stop();
    else if ((cmd == cmdWord || cmd == cmdPreview) && clip != nullptr)
        engine.start (cmd == cmdWord ? StutterEngine::Mode::word : StutterEngine::Mode::preview, *clip, settings);

    const int chunkSize = scratch.getNumSamples();
    for (int offset = 0; offset < numSamples && chunkSize > 0; offset += chunkSize)
    {
        if (engine.getMode() == StutterEngine::Mode::idle)
            break;

        const int n = juce::jmin (chunkSize, numSamples - offset);
        float* l = scratch.getWritePointer (0);
        float* r = scratch.getWritePointer (1);
        float* gate = scratch.getWritePointer (2);
        engine.process (clip, settings, l, r, gate, n);

        for (int c = 0; c < numOut; ++c)
        {
            float* out = buffer.getWritePointer (c, offset);
            for (int i = 0; i < n; ++i)
            {
                const float wet = numOut < 2 ? 0.5f * (l[i] + r[i]) : (c == 0 ? l[i] : r[i]);
                out[i] += gate[i] * (wet - out[i]);
            }
        }
    }

    const int readPos = engine.getSourceReadPosition();
    playheadSeconds.store (readPos >= 0 ? readPos / getSampleRate() : -1.0);
    playMode.store ((int) engine.getMode());
    clips.release();
}

//==============================================================================
void VoxProcessor::toggleCapture()
{
    const int state = captureState.load();
    if (state == captureIdle)
    {
        if (captureBuffer.getNumSamples() == 0)
            return;
        command.store (cmdStop);
        captureStop.store (false);
        captureLength.store (0);
        stopRequestedAt = 0;
        captureState.store (captureRequested);
    }
    else if (state != captureFinished)
    {
        captureStop.store (true);
        stopRequestedAt = juce::Time::getMillisecondCounter();
    }
}

void VoxProcessor::playWord()
{
    if (isCapturing() || ! hasTake()) return;
    flushPendingWork();
    command.store (getPlayMode() == StutterEngine::Mode::word ? cmdStop : cmdWord);
}

void VoxProcessor::preview()
{
    if (isCapturing() || ! hasTake()) return;
    flushPendingWork();
    command.store (getPlayMode() == StutterEngine::Mode::preview ? cmdStop : cmdPreview);
}

void VoxProcessor::timerCallback()
{
    // Si el host no esta procesando audio, DETENER sigue funcionando.
    if (captureStop.load() && stopRequestedAt != 0
        && juce::Time::getMillisecondCounter() - stopRequestedAt > 500)
    {
        int s = captureRecording;
        captureState.compare_exchange_strong (s, captureFinished);
        s = captureRequested;
        captureState.compare_exchange_strong (s, captureIdle);
    }
    flushPendingWork();
}

void VoxProcessor::flushPendingWork()
{
    const juce::ScopedLock sl (modelLock);
    finishCaptureIfReady();
    if (original != nullptr && std::abs (value (ID::backverbSize) - builtSize) > 0.05f)
        rebuildClip();
}

void VoxProcessor::finishCaptureIfReady()
{
    if (captureState.load() != captureFinished)
        return;

    const int length = captureLength.load();
    if (length > (int) (0.02 * currentRate))
    {
        juce::AudioBuffer<float> take (captureChannels, length);
        for (int c = 0; c < captureChannels; ++c)
            take.copyFrom (c, 0, captureBuffer, c, 0, length);
        setTake (std::move (take), currentRate, true);
        markStateChanged();
    }
    captureStop.store (false);
    stopRequestedAt = 0;
    captureState.store (captureIdle);
}

void VoxProcessor::setTake (juce::AudioBuffer<float> audio, double sampleRate, bool detectWord)
{
    const juce::ScopedLock sl (modelLock);
    originalRate = sampleRate;
    if (detectWord)
    {
        const auto word = detectFirstWord (audio, sampleRate);
        selStart = word.start;
        selLength = word.length;
    }
    original = std::make_shared<const juce::AudioBuffer<float>> (std::move (audio));
    resampled.reset();
    takeAvailable.store (true);
    rebuildClip();
    ++takeRevision;
}

void VoxProcessor::rebuildClip()
{
    if (original == nullptr)
    {
        clips.publish (nullptr);
        return;
    }
    if (resampled == nullptr)
        resampled = std::abs (originalRate - currentRate) < 0.5
            ? original
            : std::make_shared<const juce::AudioBuffer<float>> (resample (*original, originalRate, currentRate));

    const int total = resampled->getNumSamples();
    auto clip = std::make_unique<Clip>();
    clip->audio = resampled;
    clip->selStart = juce::jlimit (0, juce::jmax (0, total - 1), (int) std::llround (selStart * currentRate));
    clip->selLength = juce::jlimit (0, total - clip->selStart, (int) std::llround (selLength * currentRate));
    builtSize = value (ID::backverbSize);
    clip->swell = std::make_shared<const juce::AudioBuffer<float>> (
        makeReverseSwell (*resampled, clip->selStart, clip->selLength, builtSize * 0.01f, currentRate));
    clips.publish (std::move (clip));
}

double VoxProcessor::getTakeSeconds() const
{
    if (captureState.load() == captureRecording)
        return captureLength.load() / currentRate;
    const juce::ScopedLock sl (modelLock);
    return original != nullptr ? original->getNumSamples() / originalRate : 0.0;
}

void VoxProcessor::getSelection (double& start, double& length) const
{
    const juce::ScopedLock sl (modelLock);
    start = selStart;
    length = selLength;
}

void VoxProcessor::setSelection (double start, double length)
{
    const juce::ScopedLock sl (modelLock);
    if (original == nullptr) return;
    const double total = original->getNumSamples() / originalRate;
    const double minimum = juce::jmin (0.02, total);
    selLength = juce::jlimit (minimum, total, length);
    selStart = juce::jlimit (0.0, total - selLength, start);
    rebuildClip();
    markStateChanged();
}

double VoxProcessor::getWaveform (std::vector<juce::Range<float>>& columns, int numColumns) const
{
    columns.assign ((size_t) juce::jmax (0, numColumns), {});
    const juce::ScopedLock sl (modelLock);

    const bool recording = captureState.load() == captureRecording;
    const juce::AudioBuffer<float>* source = recording ? &captureBuffer : original.get();
    if (source == nullptr || numColumns <= 0)
        return 0.0;

    const double sr = recording ? currentRate : originalRate;
    const int length = recording ? captureLength.load() : source->getNumSamples();
    // Grabando se muestra la escala completa de 12 s.
    const int span = recording ? captureBuffer.getNumSamples() : length;

    for (int x = 0; x < numColumns; ++x)
    {
        const int a = (int) ((juce::int64) x * span / numColumns);
        const int b = juce::jmin (length, juce::jmax (a + 1, (int) ((juce::int64) (x + 1) * span / numColumns)));
        if (a >= b) continue;
        auto range = source->findMinMax (0, a, b - a);
        if (source->getNumChannels() > 1)
            range = range.getUnionWith (source->findMinMax (1, a, b - a));
        columns[(size_t) x] = range;
    }
    return span / sr;
}

juce::AudioBuffer<float> VoxProcessor::renderStutter()
{
    flushPendingWork();
    const juce::ScopedLock sl (modelLock);
    const Clip* clip = clips.peek(); // estable mientras se mantiene modelLock
    if (clip == nullptr)
        return {};

    const auto settings = currentSettings();
    StutterEngine offline;
    offline.prepare (currentRate, 512);
    offline.start (StutterEngine::Mode::preview, *clip, settings);

    const int total = (int) offline.getTotalLength();
    juce::AudioBuffer<float> out (2, total);
    float gate[512];
    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = juce::jmin (512, total - pos);
        offline.process (clip, settings, out.getWritePointer (0, pos), out.getWritePointer (1, pos), gate, n);
    }
    return out;
}

juce::File VoxProcessor::exportStutter()
{
    const auto audio = renderStutter();
    const auto folder = getExportFolder();
    if (audio.getNumSamples() == 0 || folder.createDirectory().failed())
        return {};

    const auto file = folder.getNonexistentChildFile (
        "AMVox_" + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S"), ".wav", false);

    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr)
        return {};
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                                   .withSampleRate (currentRate)
                                                   .withNumChannels (2)
                                                   .withBitsPerSample (24));
    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()))
        return {};
    return file;
}

//==============================================================================
void VoxProcessor::getTimeSig (int& num, int& den) const noexcept
{
    num = hostNum.load();
    den = hostDen.load();
    if (num <= 0 || den <= 0)
    {
        num = userNum.load();
        den = userDen.load();
    }
}

void VoxProcessor::markStateChanged()
{
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void VoxProcessor::setUserBpm (double v)        { userBpm.store (juce::jlimit (20.0, 300.0, v)); markStateChanged(); }
void VoxProcessor::setMicroFadeMs (float v)     { microFadeMs.store (juce::jlimit (0.5f, 20.0f, v)); markStateChanged(); }
void VoxProcessor::setUiScale (float v)         { uiScale.store (juce::jlimit (0.4f, 1.5f, v)); }

void VoxProcessor::setUserTimeSig (int num, int den)
{
    userNum.store (juce::jlimit (1, 32, num));
    userDen.store (juce::jlimit (1, 32, den));
    markStateChanged();
}

juce::File VoxProcessor::getExportFolder() const
{
    const juce::ScopedLock sl (modelLock);
    return exportFolder;
}

void VoxProcessor::setExportFolder (const juce::File& f)
{
    const juce::ScopedLock sl (modelLock);
    exportFolder = f;
    markStateChanged();
}

//==============================================================================
namespace { constexpr int stateMagic = 0x31564d41; } // "AMV1"

void VoxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = apvts.copyState();
    const juce::ScopedLock sl (modelLock);
    tree.setProperty ("bpm", userBpm.load(), nullptr);
    tree.setProperty ("sigNum", userNum.load(), nullptr);
    tree.setProperty ("sigDen", userDen.load(), nullptr);
    tree.setProperty ("microFadeMs", microFadeMs.load(), nullptr);
    tree.setProperty ("uiScale", uiScale.load(), nullptr);
    tree.setProperty ("exportFolder", exportFolder.getFullPathName(), nullptr);
    tree.setProperty ("selStart", selStart, nullptr);
    tree.setProperty ("selLength", selLength, nullptr);

    juce::MemoryOutputStream out (destData, false);
    out.writeInt (stateMagic);
    out.writeString (tree.toXmlString());
    out.writeBool (original != nullptr);
    if (original != nullptr)
    {
        out.writeInt (original->getNumChannels());
        out.writeInt (original->getNumSamples());
        out.writeDouble (originalRate);
        juce::GZIPCompressorOutputStream zip (out, 1);
        for (int c = 0; c < original->getNumChannels(); ++c)
            zip.write (original->getReadPointer (c), sizeof (float) * (size_t) original->getNumSamples());
    }
}

void VoxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes < 8)
        return;
    juce::MemoryInputStream in (data, (size_t) sizeInBytes, false);
    if (in.readInt() != stateMagic)
        return;
    const auto xml = juce::parseXML (in.readString());
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    const auto tree = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (tree);

    const juce::ScopedLock sl (modelLock);
    command.store (cmdStop);
    userBpm.store (juce::jlimit (20.0, 300.0, (double) tree.getProperty ("bpm", 120.0)));
    userNum.store (juce::jlimit (1, 32, (int) tree.getProperty ("sigNum", 4)));
    userDen.store (juce::jlimit (1, 32, (int) tree.getProperty ("sigDen", 4)));
    microFadeMs.store (juce::jlimit (0.5f, 20.0f, (float) tree.getProperty ("microFadeMs", 3.0f)));
    uiScale.store (juce::jlimit (0.4f, 1.5f, (float) tree.getProperty ("uiScale", 0.65f)));
    const juce::String folder = tree.getProperty ("exportFolder", {}).toString();
    if (juce::File::isAbsolutePath (folder))
        exportFolder = juce::File (folder);
    selStart = tree.getProperty ("selStart", 0.0);
    selLength = tree.getProperty ("selLength", 0.3);

    bool loaded = false;
    if (in.readBool())
    {
        const int channels = in.readInt();
        const int samples = in.readInt();
        const double sr = in.readDouble();
        // Se rechazan datos danados antes de reservar memoria.
        if (channels >= 1 && channels <= 2 && sr >= 8000.0 && sr <= 768000.0
            && samples > 0 && samples <= (int) std::ceil (maxCaptureSeconds * sr) + 1)
        {
            juce::AudioBuffer<float> take (channels, samples);
            juce::GZIPDecompressorInputStream zip (in);
            const int bytes = (int) sizeof (float) * samples;
            loaded = true;
            for (int c = 0; c < channels; ++c)
                loaded = loaded && zip.read (take.getWritePointer (c), bytes) == bytes;
            if (loaded)
                setTake (std::move (take), sr, false);
        }
    }
    if (! loaded)
    {
        original.reset();
        resampled.reset();
        takeAvailable.store (false);
        rebuildClip();
        ++takeRevision;
    }
}

juce::AudioProcessorEditor* VoxProcessor::createEditor() { return new VoxEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoxProcessor(); }
