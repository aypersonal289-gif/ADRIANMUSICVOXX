#include "Theme.h"
#include "BinaryData.h"

namespace amv::theme
{
static juce::Typeface::Ptr typeface (Face face)
{
    static const juce::Typeface::Ptr faces[] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowMedium_ttf, BinaryData::BarlowMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedBold_ttf,
                                                 BinaryData::BarlowCondensedBold_ttfSize) };
    return faces[(int) face];
}

juce::Font font (Face face, float height, float tracking)
{
    return juce::Font (juce::FontOptions (typeface (face)).withHeight (height)).withExtraKerningFactor (tracking);
}

void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour colour, float width, float glow, float strength)
{
    using Stroke = juce::PathStrokeType;
    for (int i = 6; i >= 1; --i)
    {
        g.setColour (colour.withMultipliedAlpha (0.045f * strength * (float) (7 - i) / 2.0f));
        g.strokePath (p, Stroke (width + glow * (float) i / 3.0f, Stroke::curved, Stroke::rounded));
    }
    g.setColour (colour);
    g.strokePath (p, Stroke (width, Stroke::curved, Stroke::rounded));
}

void glassPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius, float glow, juce::Colour edge)
{
    juce::Path p;
    p.addRoundedRectangle (r, radius);
    g.setGradientFill ({ panelTop, r.getCentreX(), r.getY(), panelBottom, r.getCentreX(), r.getBottom(), false });
    g.fillPath (p);
    g.setGradientFill ({ juce::Colours::white.withAlpha (0.05f), r.getX(), r.getY(),
                         juce::Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.45f, false });
    g.fillPath (p);
    glowStroke (g, p, edge, 1.8f, glow);
}

void flare (juce::Graphics& g, juce::Point<float> c, float halfWidth, float halfHeight, float alpha)
{
    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (1.0f, halfHeight / halfWidth, c.x, c.y));
    juce::ColourGradient grad (cyan.withAlpha (0.95f * alpha), c.x, c.y,
                               neon.withAlpha (0.0f), c.x + halfWidth, c.y, true);
    grad.addColour (0.25, neon.withAlpha (0.45f * alpha));
    g.setGradientFill (grad);
    g.fillEllipse (c.x - halfWidth, c.y - halfWidth, halfWidth * 2.0f, halfWidth * 2.0f);
}

LookAndFeel::LookAndFeel()
{
    setColour (juce::PopupMenu::textColourId, textSoft);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, border);
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::Label::textColourId, textSoft);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, panelBottom);
    setColour (juce::CaretComponent::caretColourId, cyan);
    setColour (juce::TextEditor::highlightColourId, border);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return typeface (Face::semiBold);
    return juce::LookAndFeel_V4::getTypefaceForFont (f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (3.0f);
    const bool hover = box.isMouseOver (true) || box.hasKeyboardFocus (true);
    glassPanel (g, r, 12.0f, down || hover ? 10.0f : 4.0f, down || hover ? neon : border);
    juce::Path chevron;
    const float x = r.getRight() - 24.0f, y = r.getCentreY();
    chevron.startNewSubPath (x - 7.0f, y - 4.0f);
    chevron.lineTo (x, y + 4.0f);
    chevron.lineTo (x + 7.0f, y - 4.0f);
    g.setColour (text);
    g.strokePath (chevron, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (30, 1, box.getWidth() - 70, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centred);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return font (Face::semiBold, juce::jmin (24.0f, (float) box.getHeight() * 0.55f));
}

juce::Font LookAndFeel::getPopupMenuFont() { return font (Face::semiBold, 18.0f); }

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (panelBottom);
    g.setColour (border);
    g.drawRect (0, 0, w, h, 1);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (3.0f);
    glassPanel (g, r, 10.0f, over ? 9.0f : 3.0f, down ? cyan : over ? neon : border);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int) { return font (Face::semiBold, 18.0f); }

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + (float) h * 0.5f;
    g.setColour (border.withAlpha (0.45f));
    g.fillRoundedRectangle ((float) x, cy - 3.0f, (float) w, 6.0f, 3.0f);
    g.setColour (neon);
    g.fillRoundedRectangle ((float) x, cy - 3.0f, pos - (float) x, 6.0f, 3.0f);
    g.setColour (text);
    g.fillEllipse (pos - 8.0f, cy - 8.0f, 16.0f, 16.0f);
}
}
