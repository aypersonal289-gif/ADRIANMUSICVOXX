#pragma once
#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/SettingsPanel.h"
#include "ui/WaveformView.h"

/** Fondo estatico: marco, paneles, titulos y luces. Se guarda en cache. */
class VoxBackground final : public juce::Component
{
public:
    VoxBackground() { setInterceptsMouseClicks (false, false); setBufferedToImage (true); setOpaque (true); }
    void paint (juce::Graphics&) override;
};

class VoxEditor final : public juce::AudioProcessorEditor,
                        public juce::DragAndDropContainer,
                        private juce::Timer
{
public:
    static constexpr int baseWidth = 1307, baseHeight = 1203;
    explicit VoxEditor (VoxProcessor&);
    ~VoxEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (amv::theme::background); }
    void refresh() { timerCallback(); }

private:
    struct Canvas final : juce::Component
    {
        explicit Canvas (VoxEditor& e) : owner (e) {}
        void paintOverChildren (juce::Graphics& g) override { owner.paintStatus (g); }
        VoxEditor& owner;
    };

    void timerCallback() override;
    void paintStatus (juce::Graphics&);
    void showMessage (const juce::String&);
    void startDrag();
    void editBpm();
    void chooseTimeSig();

    VoxProcessor& processor;
    amv::theme::LookAndFeel look;
    Canvas canvas { *this };
    VoxBackground backdrop;
    amv::WaveformView waveform;
    amv::GearButton gear;
    amv::ValueBox bpmBox, sigBox;
    amv::ActionButton capture { "CAPTURE", amv::ActionButton::Icon::record, true },
                      playWord { "PLAY WORD", amv::ActionButton::Icon::play, false },
                      previewButton { "PREVIEW", amv::ActionButton::Icon::play, false },
                      dragButton { "DRAG TO DAW", amv::ActionButton::Icon::download, false };
    juce::ComboBox repeats, rate;
    std::unique_ptr<juce::ComboBoxParameterAttachment> repeatsAttachment, rateAttachment;
    amv::Knob fadeIn, pan, output, chorusDepth, chorusMix, phoneTone, phoneMix, bvSize, bvMix;
    amv::ToggleSwitch chorusOn, phoneOn, bvOn;
    juce::TextEditor bpmEditor;
    amv::SettingsPanel settings;
    juce::String pillText, message;
    juce::uint32 messageUntil = 0;
    double dragStartBpm = 120.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxEditor)
};
