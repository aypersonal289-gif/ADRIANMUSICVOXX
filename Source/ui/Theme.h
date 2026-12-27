#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace amv::theme
{
inline const juce::Colour background { 0xff020a14 }, panelTop { 0xff0a1d33 }, panelBottom { 0xff06111f },
    neon { 0xff22cfff }, cyan { 0xff5ff3ff }, border { 0xff2b7fc4 }, text { 0xffffffff },
    textSoft { 0xffcfe6ff };

enum class Face { medium, semiBold, condensedBold };
juce::Font font (Face, float height, float tracking = 0.0f);

/** Trazo con halo luminoso. */
void glowStroke (juce::Graphics&, const juce::Path&, juce::Colour, float width, float glow, float strength = 1.0f);
/** Panel de cristal: degradado, reflejo superior y borde neon. */
void glassPanel (juce::Graphics&, juce::Rectangle<float>, float radius, float glow, juce::Colour edge = border);
/** Destello horizontal alargado. */
void flare (juce::Graphics&, juce::Point<float> centre, float halfWidth, float halfHeight, float alpha = 1.0f);

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};
}
