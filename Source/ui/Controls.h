#pragma once
#include "Theme.h"

namespace amv
{
/** Perilla ligada a un parametro. Doble clic restablece; Shift = ajuste fino. */
class Knob final : public juce::Component
{
public:
    enum class Style { large, small };
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& name, Style);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void setCentreAndRadius (juce::Point<int> centre, int radius);

private:
    juce::String valueText() const;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    juce::String name;
    Style style;
    int radius = 40;
    float dragProportion = 0.0f, lastDrag = 0.0f;
    bool dragging = false;
};

class ToggleSwitch final : public juce::Button
{
public:
    ToggleSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& name);
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::ButtonParameterAttachment attachment;
};

/** Los cuatro botones principales, con estados hover, pulsado, activo y deshabilitado. */
class ActionButton final : public juce::Button
{
public:
    enum class Icon { record, play, download };
    ActionButton (const juce::String& label, Icon, bool primary);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void setActive (bool);
    bool wasDragged() const noexcept { return dragStarted; }
    std::function<void()> onDragStart;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    Icon icon;
    bool primary, active = false, dragStarted = false;
};

class GearButton final : public juce::Button
{
public:
    GearButton() : juce::Button ("Settings") { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** Caja de BPM / compas. Editable solo cuando el DAW no aporta el dato. */
class ValueBox final : public juce::Component
{
public:
    void set (const juce::String& text, bool editable);
    std::function<void()> onClick, onDoubleClick;
    std::function<void (float)> onDrag; // unidades desde el inicio del arrastre
    std::function<void()> onDragStart;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
private:
    juce::String value;
    bool canEdit = false;
};
}
