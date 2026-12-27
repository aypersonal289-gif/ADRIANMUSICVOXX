#include "Controls.h"

namespace amv
{
using namespace theme;
namespace
{
constexpr float startAngle = -juce::MathConstants<float>::pi * 0.75f;
constexpr float endAngle = juce::MathConstants<float>::pi * 0.75f;
}

Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
            const juce::String& label, Style s)
    : param (*state.getParameter (paramID)),
      attachment (param, [this] (float) { repaint(); }),
      name (label), style (s)
{
    setTitle (label);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void Knob::setCentreAndRadius (juce::Point<int> c, int r)
{
    radius = r;
    const int w = style == Style::large ? 180 : 130;
    const int top = style == Style::large ? c.y - 98 : c.y - r - 14;
    const int bottom = style == Style::large ? c.y + r + 14 : c.y + 80;
    setBounds (c.x - w / 2, top, w, bottom - top);
}

juce::String Knob::valueText() const
{
    const float v = param.convertFrom0to1 (param.getValue());
    const auto id = param.getParameterID();
    if (id == "output")
        return v <= -59.95f ? juce::String ("-60 dB") : juce::String (v, 1) + " dB";
    if (id == "pan")
        return std::abs (v) < 0.5f ? juce::String ("C")
                                   : (v < 0 ? "L " : "R ") + juce::String (juce::roundToInt (std::abs (v)));
    return juce::String (juce::roundToInt (v)) + " %";
}

void Knob::paint (juce::Graphics& g)
{
    const bool large = style == Style::large;
    const juce::Point<float> c ((float) getWidth() * 0.5f,
                                large ? 98.0f : (float) radius + 14.0f);
    const float r = (float) radius;
    const float value = param.getValue();
    const float angle = startAngle + value * (endAngle - startAngle);
    const bool hot = dragging || isMouseOver();
    const bool glowing = large && param.getParameterID() == "output";

    // Reflejo bajo la perilla y cuerpo abombado.
    flare (g, { c.x, c.y + r + 3.0f }, r * 0.75f, 7.0f, 0.4f);
    const auto body = juce::Rectangle<float> (r * 2, r * 2).withCentre (c).reduced (6.0f);
    g.setGradientFill ({ juce::Colour (0xff122c48), c.x, body.getY(), juce::Colour (0xff01060d),
                         c.x, body.getBottom(), false });
    g.fillEllipse (body);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (body, 2.0f);

    juce::Path track, lit;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (large ? juce::Colour (0xffa8c6e6) : juce::Colour (0xff4f6f92));
    g.strokePath (track, juce::PathStrokeType (large ? 6.0f : 4.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    if (value > 0.001f)
    {
        lit.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
        glowStroke (g, lit, large ? cyan : neon, large ? 6.0f : 4.0f, glowing ? 18.0f : hot ? 14.0f : 8.0f);
    }

    juce::Path needle;
    needle.startNewSubPath (c.getPointOnCircumference (r - (large ? 26.0f : 22.0f), angle));
    needle.lineTo (c.getPointOnCircumference (r - 7.0f, angle));
    g.setColour (text);
    g.strokePath (needle, juce::PathStrokeType (large ? 6.0f : 5.0f, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    g.setColour (hot ? cyan : text);
    g.setFont (font (large ? Face::semiBold : Face::medium, large ? 24.0f : 21.0f, 0.05f));
    const auto label = hot ? valueText() : name;
    const float y = large ? 6.0f : c.y + r + 10.0f;
    g.drawText (label, juce::Rectangle<float> (0.0f, y, (float) getWidth(), 30.0f),
                juce::Justification::centred, false);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    dragging = true;
    dragProportion = param.getValue();
    lastDrag = 0.0f;
    attachment.beginGesture();
    repaint();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float travel = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    const float speed = e.mods.isShiftDown() ? 0.1f : 1.0f;
    dragProportion = juce::jlimit (0.0f, 1.0f, dragProportion + (travel - lastDrag) * speed / 250.0f);
    lastDrag = travel;
    attachment.setValueAsPartOfGesture (param.convertFrom0to1 (dragProportion));
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    attachment.endGesture();
    repaint();
}

void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    attachment.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue()));
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (dragging) return;
    const float step = wheel.deltaY * (e.mods.isShiftDown() ? 0.02f : 0.2f) * (wheel.isReversed ? -1.0f : 1.0f);
    attachment.setValueAsCompleteGesture (
        param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValue() + step)));
}

//==============================================================================
ToggleSwitch::ToggleSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                            const juce::String& label)
    : juce::Button (label), attachment (*state.getParameter (paramID), *this)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ToggleSwitch::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (5.0f);
    const bool on = getToggleState();
    juce::Path p;
    p.addRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? neon.withAlpha (0.85f) : juce::Colour (0xff15293f));
    g.fillPath (p);
    glowStroke (g, p, on || over ? cyan : juce::Colour (0xff5b7fa6), 1.6f, on ? 10.0f : 3.0f);
    const float d = r.getHeight() - (down ? 9.0f : 6.0f);
    const float x = on ? r.getRight() - d - 3.0f : r.getX() + 3.0f;
    g.setColour (theme::text);
    g.fillEllipse (x, r.getCentreY() - d * 0.5f, d, d);
}

//==============================================================================
ActionButton::ActionButton (const juce::String& label, Icon i, bool isPrimary)
    : juce::Button (label), icon (i), primary (isPrimary)
{
    setButtonText (label);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ActionButton::setActive (bool a)
{
    if (active != a) { active = a; repaint(); }
}

void ActionButton::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    juce::Button::mouseDown (e);
}

void ActionButton::mouseDrag (const juce::MouseEvent& e)
{
    juce::Button::mouseDrag (e);
    if (onDragStart && isEnabled() && ! dragStarted && e.getDistanceFromDragStart() > 6)
    {
        dragStarted = true;
        onDragStart();
    }
}

void ActionButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (8.0f);
    if (down) r = r.reduced (1.5f);
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    juce::Path p;
    p.addRoundedRectangle (r, 13.0f);

    juce::Colour ink = theme::text;
    if (primary)
    {
        auto top = juce::Colour (0xff7ff6ff), bottom = juce::Colour (0xff17d4ff);
        if (active)    { top = juce::Colours::white; bottom = cyan; }
        else if (down) { top = top.darker (0.25f); bottom = bottom.darker (0.25f); }
        else if (over) { top = top.brighter (0.4f); bottom = bottom.brighter (0.2f); }
        g.setGradientFill ({ top.withMultipliedAlpha (alpha), r.getX(), r.getY(),
                             bottom.withMultipliedAlpha (alpha), r.getRight(), r.getBottom(), false });
        g.fillPath (p);
        glowStroke (g, p, cyan.withMultipliedAlpha (alpha), 2.0f, over || active ? 18.0f : 12.0f, 1.6f);
        ink = juce::Colour (0xff04182b);
    }
    else
    {
        glassPanel (g, r, 13.0f, isEnabled() && (over || active) ? 14.0f : 3.0f,
                    (active || down ? cyan : over ? neon : border).withMultipliedAlpha (alpha));
        if (active || down)
        {
            g.setColour (neon.withAlpha (0.22f));
            g.fillPath (p);
        }
    }

    const auto f = font (Face::semiBold, 25.0f, 0.02f);
    const float textWidth = juce::GlyphArrangement::getStringWidth (f, getButtonText());
    const float iconWidth = 20.0f, gap = 13.0f;
    float x = r.getCentreX() - (iconWidth + gap + textWidth) * 0.5f;
    const float cy = r.getCentreY();
    g.setColour (ink.withMultipliedAlpha (alpha));
    juce::Path shape;
    if (icon == Icon::record)
    {
        if (active) shape.addRoundedRectangle (x + 1.0f, cy - 9.0f, 18.0f, 18.0f, 3.0f);
        else        shape.addEllipse (x, cy - 10.0f, 20.0f, 20.0f);
        g.fillPath (shape);
    }
    else if (icon == Icon::play)
    {
        if (active) { shape.addRoundedRectangle (x + 1.0f, cy - 9.0f, 18.0f, 18.0f, 3.0f); }
        else        shape.addTriangle (x + 1.0f, cy - 11.0f, x + 20.0f, cy, x + 1.0f, cy + 11.0f);
        g.fillPath (shape);
    }
    else
    {
        shape.startNewSubPath (x + 10.0f, cy - 12.0f); shape.lineTo (x + 10.0f, cy + 4.0f);
        shape.startNewSubPath (x + 3.0f, cy - 3.0f);   shape.lineTo (x + 10.0f, cy + 4.0f);
        shape.lineTo (x + 17.0f, cy - 3.0f);
        shape.startNewSubPath (x + 1.0f, cy + 12.0f);  shape.lineTo (x + 19.0f, cy + 12.0f);
        g.strokePath (shape, juce::PathStrokeType (3.0f));
    }
    g.setFont (f);
    g.drawText (getButtonText(), juce::Rectangle<float> (x + iconWidth + gap, r.getY(), textWidth + 6.0f, r.getHeight()),
                juce::Justification::centredLeft, false);
}

//==============================================================================
void GearButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    juce::Path gear;
    constexpr int teeth = 8;
    for (int i = 0; i < teeth * 4; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * ((float) i - 0.5f) / (float) (teeth * 4);
        const float r = (i % 4 < 2) ? 19.0f : 14.0f;
        const auto pt = c.getPointOnCircumference (r, a);
        if (i == 0) gear.startNewSubPath (pt);
        else        gear.lineTo (pt);
    }
    gear.closeSubPath();
    gear.addEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f);
    gear.setUsingNonZeroWinding (false);
    const auto colour = down ? theme::text : over ? cyan : juce::Colour (0xff9feaff);
    glowStroke (g, gear, colour.withAlpha (0.7f), 1.0f, over ? 9.0f : 5.0f);
    g.setColour (colour);
    g.fillPath (gear);
}

//==============================================================================
void ValueBox::set (const juce::String& t, bool editable)
{
    if (t != value || editable != canEdit)
    {
        value = t;
        canEdit = editable;
        setMouseCursor (editable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ValueBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (5.0f);
    const bool hot = canEdit && isMouseOver();
    glassPanel (g, r, 11.0f, hot ? 9.0f : 3.0f, hot ? neon : border);
    g.setColour (text);
    g.setFont (font (Face::semiBold, 23.0f));
    g.drawText (value, r, juce::Justification::centred, false);
}

void ValueBox::mouseDown (const juce::MouseEvent&)          { if (canEdit && onDragStart) onDragStart(); }
void ValueBox::mouseDrag (const juce::MouseEvent& e)        { if (canEdit && onDrag) onDrag ((float) -e.getDistanceFromDragStartY()); }
void ValueBox::mouseUp (const juce::MouseEvent& e)          { if (canEdit && onClick && ! e.mouseWasDraggedSinceMouseDown()) onClick(); }
void ValueBox::mouseDoubleClick (const juce::MouseEvent&)   { if (canEdit && onDoubleClick) onDoubleClick(); }
}
