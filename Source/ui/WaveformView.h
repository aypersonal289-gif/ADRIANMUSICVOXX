#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace amv
{
/** Onda real de la toma, rejilla de tempo y selector de palabra. */
class WaveformView final : public juce::Component
{
public:
    explicit WaveformView (VoxProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override { dirty = true; }
    void refresh();   // llamado por el temporizador del editor
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { drag = Drag::none; }
    void mouseMove (const juce::MouseEvent&) override;

private:
    enum class Drag { none, move, left, right, create };
    juce::Rectangle<float> waveArea() const;
    juce::Rectangle<float> selectionBounds() const;
    float timeToX (double) const;
    double xToTime (float) const;
    Drag hitTest (float x) const;

    VoxProcessor& processor;
    std::vector<juce::Range<float>> columns;
    double duration = 0.0, selStart = 0.0, selLength = 0.3, playhead = -1.0, bpm = 120.0;
    double grabOffset = 0.0, anchor = 0.0;
    int beatsPerBar = 4, beatUnit = 4;
    juce::uint32 revision = 0;
    bool dirty = true, recording = false;
    Drag drag = Drag::none;
};
}
