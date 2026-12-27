#include "WaveformView.h"

namespace amv
{
using namespace theme;

WaveformView::WaveformView (VoxProcessor& p) : processor (p) { setTitle ("Waveform"); }

juce::Rectangle<float> WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().reduced (25.0f, 0.0f);
}

float WaveformView::timeToX (double t) const
{
    const auto a = waveArea();
    return duration > 0.0 ? a.getX() + (float) (t / duration) * a.getWidth() : a.getX();
}

double WaveformView::xToTime (float x) const
{
    const auto a = waveArea();
    return juce::jlimit (0.0, duration, (double) ((x - a.getX()) / a.getWidth()) * duration);
}

juce::Rectangle<float> WaveformView::selectionBounds() const
{
    const float x1 = timeToX (selStart);
    const float x2 = juce::jmax (x1 + 14.0f, timeToX (selStart + selLength));
    return { x1, 50.0f, x2 - x1, 148.0f };
}

void WaveformView::refresh()
{
    const bool nowRecording = processor.isCapturing();
    const auto rev = processor.getTakeRevision();
    double start = 0.0, length = 0.0;
    processor.getSelection (start, length);
    int num = 4, den = 4;
    processor.getTimeSig (num, den);
    const double head = processor.getPlayheadSeconds();
    const double tempo = processor.getBpm();

    if (nowRecording || nowRecording != recording || rev != revision)
        dirty = true;

    const bool changed = dirty || start != selStart || length != selLength || head != playhead
                         || tempo != bpm || num != beatsPerBar || den != beatUnit;
    recording = nowRecording;
    revision = rev;
    selStart = start; selLength = length; playhead = head; bpm = tempo;
    beatsPerBar = num; beatUnit = den;

    if (dirty)
    {
        duration = processor.getWaveform (columns, (int) waveArea().getWidth());
        dirty = false;
    }
    if (changed)
        repaint();
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto area = waveArea();
    const float mid = 125.0f, half = 84.0f;

    // Rejilla: marca larga por tiempo (mas brillante al inicio de compas) y 4 subdivisiones.
    const double beat = 60.0 / bpm * 4.0 / beatUnit;
    const double span = duration > 0.0 ? duration : maxCaptureSeconds;
    double step = beat;
    while (step / span * area.getWidth() < 24.0) step *= 2.0;
    const int perBar = juce::jmax (1, beatsPerBar);
    for (int i = 0; i * step / 4.0 <= span + 1.0e-6; ++i)
    {
        const float x = area.getX() + (float) (i * step / 4.0 / span) * area.getWidth();
        const bool major = i % 4 == 0;
        const bool bar = major && std::abs (std::remainder (i * step / 4.0, beat * perBar)) < 1.0e-6;
        g.setColour (cyan.withAlpha (bar ? 1.0f : major ? 0.65f : 0.4f));
        for (float y : { 25.0f, 215.0f })
        {
            if (major) g.fillRect (x - 1.0f, y, bar ? 3.0f : 2.0f, 13.0f);
            else       g.fillEllipse (x - 1.2f, y + 6.0f, 2.4f, 2.4f);
        }
    }

    g.setColour (neon.withAlpha (0.5f));
    g.fillRect (area.getX(), mid - 0.5f, area.getWidth(), 1.0f);

    if (duration > 0.0 && ! columns.empty())
    {
        float peak = 0.0f;
        for (const auto& c : columns)
            peak = juce::jmax (peak, std::abs (c.getStart()), std::abs (c.getEnd()));
        const float scale = half / juce::jmax (0.1f, peak); // normalizado solo para la vista
        juce::RectangleList<float> bars, glow;
        for (size_t i = 0; i < columns.size(); ++i)
        {
            const float top = mid - juce::jlimit (-half, half, columns[i].getEnd() * scale);
            const float bottom = mid - juce::jlimit (-half, half, columns[i].getStart() * scale);
            const float x = area.getX() + (float) i;
            bars.addWithoutMerging ({ x, top, 1.0f, juce::jmax (1.0f, bottom - top) });
        }
        g.setColour (juce::Colour (0xff14a9f5));
        g.fillRectList (bars);
    }
    else
    {
        g.setColour (textSoft.withAlpha (0.75f));
        g.setFont (font (Face::medium, 24.0f, 0.16f));
        g.drawText ("PRESS CAPTURE TO RECORD UP TO 12 SECONDS", getLocalBounds().withSizeKeepingCentre (900, 34)
                        .translated (0, -34), juce::Justification::centred, false);
    }

    if (duration > 0.0 && ! recording)
    {
        const auto s = selectionBounds();
        juce::Path box;
        box.addRoundedRectangle (s, 7.0f);
        g.setColour (cyan.withAlpha (0.22f));
        g.fillPath (box);
        glowStroke (g, box, juce::Colour (0xffbdf6ff), 1.6f, 10.0f);
        g.setColour (text);
        for (float x : { s.getX(), s.getRight() })
            g.fillRoundedRectangle (x - 2.5f, s.getCentreY() - 22.0f, 5.0f, 44.0f, 2.5f);
        g.drawEllipse (s.getRight() - 10.0f, s.getY() + 6.0f, 7.0f, 7.0f, 1.6f);
    }

    if (playhead >= 0.0 && duration > 0.0)
    {
        g.setColour (text);
        g.fillRect (timeToX (playhead) - 1.0f, 44.0f, 2.0f, 160.0f);
    }
}

WaveformView::Drag WaveformView::hitTest (float x) const
{
    const auto s = selectionBounds();
    const float grip = juce::jmin (10.0f, s.getWidth() * 0.3f);
    if (x >= s.getX() - 10.0f && x <= s.getX() + grip)         return Drag::left;
    if (x >= s.getRight() - grip && x <= s.getRight() + 10.0f) return Drag::right;
    if (s.getX() < x && x < s.getRight())                      return Drag::move;
    return Drag::create;
}

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitTest (e.position.x);
    setMouseCursor (h == Drag::left || h == Drag::right ? juce::MouseCursor::LeftRightResizeCursor
                    : h == Drag::move ? juce::MouseCursor::DraggingHandCursor
                                      : juce::MouseCursor::CrosshairCursor);
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    if (duration <= 0.0 || recording) return;
    drag = hitTest (e.position.x);
    const double t = xToTime (e.position.x);
    grabOffset = t - selStart;
    anchor = drag == Drag::left ? selStart + selLength : drag == Drag::right ? selStart : t;
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    const double t = xToTime (e.position.x);
    constexpr double minimum = 0.02;
    if (drag == Drag::move)
        processor.setSelection (t - grabOffset, selLength);
    else if (drag == Drag::left)
    {
        const double start = juce::jmin (t, anchor - minimum);
        processor.setSelection (start, anchor - start);
    }
    else if (drag == Drag::right)
        processor.setSelection (anchor, juce::jmax (minimum, t - anchor));
    else
        processor.setSelection (juce::jmin (anchor, t), std::abs (t - anchor));
    refresh();
}
}
