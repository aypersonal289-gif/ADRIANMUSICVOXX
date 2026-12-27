#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace amv
{
/** Ajustes: tamano de interfaz, microfundidos y carpeta de exportacion. */
class SettingsPanel final : public juce::Component
{
public:
    SettingsPanel (VoxProcessor&, std::function<void (float)> applyScale);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void open();

private:
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (660, 430); }

    VoxProcessor& processor;
    std::function<void (float)> applyScale;
    juce::ComboBox size;
    juce::Slider fade;
    juce::Label folder;
    juce::TextButton choose { "CHOOSE..." }, close { "CLOSE" };
    std::unique_ptr<juce::FileChooser> chooser;
};
}
