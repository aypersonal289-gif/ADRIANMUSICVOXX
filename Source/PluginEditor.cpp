#include "PluginEditor.h"

using namespace amv;
using namespace amv::theme;

namespace
{
void label (juce::Graphics& g, const juce::String& t, Face face, float height, float tracking,
            juce::Rectangle<float> r, juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (font (face, height, tracking));
    g.drawText (t, r, j, false);
}

/** Linea de luz horizontal que se desvanece. */
void lightLine (juce::Graphics& g, float x1, float x2, float y)
{
    juce::ColourGradient grad (cyan, x1 + 40.0f, y, neon.withAlpha (0.1f), x2, y, false);
    grad.addColour (0.45, neon.withAlpha (0.55f));
    grad.addColour (0.8, cyan.withAlpha (0.9f));
    g.setGradientFill (grad);
    g.fillRect (x1, y - 1.2f, x2 - x1, 2.4f);
    flare (g, { x1 + 90.0f, y }, 120.0f, 8.0f, 0.8f);
    flare (g, { x1 + (x2 - x1) * 0.8f, y }, 130.0f, 8.0f, 0.7f);
}
}

void VoxBackground::paint (juce::Graphics& g)
{
    g.fillAll (background);

    // Marco exterior.
    juce::Path frame;
    frame.addRoundedRectangle (52.0f, 11.0f, 1204.0f, 1173.0f, 84.0f);
    g.setGradientFill ({ juce::Colour (0xff08182b), 654.0f, 11.0f, juce::Colour (0xff030c18), 654.0f, 1184.0f, false });
    g.fillPath (frame);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (frame);
        for (float x : { 52.0f, 1256.0f })
            flare (g, { x, 640.0f }, 560.0f, 560.0f, 0.10f);
    }
    glowStroke (g, frame, border, 2.0f, 22.0f, 1.4f);

    // Destellos laterales.
    for (float x : { 54.0f, 1254.0f })
    {
        flare (g, { x, 110.0f }, 14.0f, 90.0f, 0.9f);
        flare (g, { x, 340.0f }, 9.0f, 70.0f, 0.8f);
        flare (g, { x, 1035.0f }, 24.0f, 120.0f, 1.0f);
    }
    flare (g, { 170.0f, 14.0f }, 110.0f, 7.0f, 0.8f);

    // Curva de luz superior derecha.
    juce::Path swoosh;
    swoosh.startNewSubPath (630.0f, 11.0f);
    swoosh.cubicTo (700.0f, 20.0f, 760.0f, 100.0f, 852.0f, 108.0f);
    g.setGradientFill ({ cyan, 690.0f, 30.0f, neon.withAlpha (0.0f), 855.0f, 110.0f, false });
    g.strokePath (swoosh, juce::PathStrokeType (3.0f));
    g.setColour (neon.withAlpha (0.14f));
    g.strokePath (swoosh, juce::PathStrokeType (11.0f));
    flare (g, { 668.0f, 17.0f }, 90.0f, 9.0f, 0.9f);

    // Franja inferior con pestana trapezoidal.
    juce::Path strip;
    strip.startNewSubPath (54.0f, 1035.0f);
    strip.cubicTo (60.0f, 1075.0f, 90.0f, 1094.0f, 140.0f, 1094.0f);
    strip.lineTo (1168.0f, 1094.0f);
    strip.cubicTo (1218.0f, 1094.0f, 1248.0f, 1075.0f, 1254.0f, 1035.0f);
    glowStroke (g, strip, neon, 2.6f, 18.0f, 1.3f);

    juce::Path tab;
    tab.startNewSubPath (300.0f, 1183.0f);
    tab.cubicTo (400.0f, 1178.0f, 405.0f, 1095.0f, 490.0f, 1094.0f);
    tab.lineTo (818.0f, 1094.0f);
    tab.cubicTo (903.0f, 1095.0f, 908.0f, 1178.0f, 1008.0f, 1183.0f);
    g.setGradientFill ({ juce::Colour (0xff0b2440), 654.0f, 1094.0f, juce::Colour (0xff040e1c), 654.0f, 1183.0f, false });
    g.fillPath (tab);
    glowStroke (g, tab, border, 1.8f, 10.0f);
    flare (g, { 654.0f, 1094.0f }, 210.0f, 17.0f, 1.0f);
    flare (g, { 130.0f, 1092.0f }, 100.0f, 13.0f, 0.9f);
    flare (g, { 1178.0f, 1092.0f }, 100.0f, 13.0f, 0.9f);

    // Logo: tres barras decrecientes y un punto.
    juce::Path logo;
    logo.addRoundedRectangle (164.0f, 61.0f, 10.0f, 71.0f, 5.0f);
    logo.addRoundedRectangle (180.0f, 73.0f, 10.0f, 47.0f, 5.0f);
    logo.addRoundedRectangle (196.0f, 84.0f, 9.0f, 25.0f, 4.5f);
    logo.addEllipse (209.0f, 92.0f, 9.0f, 9.0f);
    flare (g, { 185.0f, 97.0f }, 66.0f, 66.0f, 0.35f);
    glowStroke (g, logo, cyan.withAlpha (0.8f), 1.0f, 12.0f, 1.8f);
    g.setColour (juce::Colour (0xffa8fbff));
    g.fillPath (logo);

    // Titulo metalico, ajustado al ancho de la referencia.
    juce::GlyphArrangement title;
    title.addLineOfText (font (Face::condensedBold, 58.0f), "ADRIANMUSICVOX", 0.0f, 0.0f);
    juce::Path outline;
    title.createPath (outline);
    const auto b = outline.getBounds();
    outline.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getY())
                                .scaled (394.0f / b.getWidth(), 41.0f / b.getHeight())
                                .translated (261.0f, 66.0f));
    juce::ColourGradient metal (juce::Colours::white, 261.0f, 66.0f, juce::Colour (0xffe8f4ff), 261.0f, 107.0f, false);
    metal.addColour (0.52, juce::Colour (0xfff4faff));
    metal.addColour (0.62, juce::Colour (0xff98b4d2));
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillPath (outline, juce::AffineTransform::translation (0.0f, 3.0f));
    g.setGradientFill (metal);
    g.fillPath (outline);

    g.setColour (textSoft);
    label (g, "VOCAL STUTTERS, FASTER.", Face::medium, 21.0f, 0.2f, { 261.0f, 113.0f, 430.0f, 26.0f });
    label (g, "BPM", Face::semiBold, 17.0f, 0.04f, { 862.0f, 63.0f, 100.0f, 22.0f }, juce::Justification::centred);
    label (g, "TIME SIG", Face::semiBold, 17.0f, 0.04f, { 1004.0f, 63.0f, 110.0f, 22.0f }, juce::Justification::centred);

    g.setColour (text);
    label (g, "SOURCE", Face::semiBold, 22.0f, 0.03f, { 125.0f, 165.0f, 100.0f, 30.0f });
    glassPanel (g, { 226.0f, 161.0f, 323.0f, 39.0f }, 18.0f, 4.0f);

    // Panel de la onda.
    glassPanel (g, { 103.0f, 215.0f, 1102.0f, 249.0f }, 32.0f, 16.0f, neon);
    flare (g, { 800.0f, 215.0f }, 130.0f, 9.0f, 0.9f);
    flare (g, { 335.0f, 464.0f }, 80.0f, 7.0f, 0.8f);

    g.setColour (text);
    label (g, "STUTTER", Face::semiBold, 27.0f, 0.03f, { 119.0f, 588.0f, 130.0f, 32.0f });
    lightLine (g, 240.0f, 1205.0f, 603.0f);
    g.setColour (text);
    label (g, "REPEATS", Face::semiBold, 24.0f, 0.04f, { 135.0f, 637.0f, 183.0f, 30.0f }, juce::Justification::centred);
    label (g, "RATE", Face::semiBold, 24.0f, 0.04f, { 353.0f, 637.0f, 175.0f, 30.0f }, juce::Justification::centred);
    g.setColour (border);
    g.fillRect (562.0f, 638.0f, 2.0f, 118.0f);

    g.setColour (text);
    label (g, "EFFECTS", Face::semiBold, 25.0f, 0.03f, { 119.0f, 778.0f, 130.0f, 32.0f });
    lightLine (g, 236.0f, 1205.0f, 797.0f);

    const char* names[] = { "CHORUS", "PHONE", "BACKVERB" };
    const float xs[] = { 108.0f, 483.0f, 847.0f };
    const float widths[] = { 357.0f, 346.0f, 356.0f };
    for (int i = 0; i < 3; ++i)
    {
        glassPanel (g, { xs[i], 823.0f, widths[i], 224.0f }, 26.0f, 8.0f);
        flare (g, { xs[i] + widths[i] * 0.5f, 1047.0f }, 110.0f, 6.0f, 0.6f);
        g.setColour (text);
        label (g, names[i], Face::semiBold, 27.0f, 0.03f, { xs[i] + 35.0f, 841.0f, 200.0f, 32.0f });
    }

    g.setColour (neon.brighter (0.3f));
    label (g, "v" JucePlugin_VersionString, Face::medium, 15.0f, 0.04f, { 109.0f, 1116.0f, 90.0f, 20.0f });
    g.setColour (textSoft);
    label (g, "AUDIO MOVES DIFFERENT HERE.", Face::medium, 17.0f, 0.2f,
           { 454.0f, 1113.0f, 400.0f, 24.0f }, juce::Justification::centred);
}

//==============================================================================
VoxEditor::VoxEditor (VoxProcessor& p)
    : AudioProcessorEditor (p), processor (p), waveform (p),
      fadeIn (p.apvts, ID::fadeIn, "FADE IN", Knob::Style::large),
      pan (p.apvts, ID::pan, "PAN", Knob::Style::large),
      output (p.apvts, ID::output, "OUTPUT", Knob::Style::large),
      chorusDepth (p.apvts, ID::chorusDepth, "DEPTH", Knob::Style::small),
      chorusMix (p.apvts, ID::chorusMix, "MIX", Knob::Style::small),
      phoneTone (p.apvts, ID::phoneTone, "TONE", Knob::Style::small),
      phoneMix (p.apvts, ID::phoneMix, "MIX", Knob::Style::small),
      bvSize (p.apvts, ID::backverbSize, "SIZE", Knob::Style::small),
      bvMix (p.apvts, ID::backverbMix, "MIX", Knob::Style::small),
      chorusOn (p.apvts, ID::chorusOn, "Chorus"),
      phoneOn (p.apvts, ID::phoneOn, "Phone"),
      bvOn (p.apvts, ID::backverbOn, "Backverb"),
      settings (p, [this] (float s) { setSize (juce::roundToInt (baseWidth * s), juce::roundToInt (baseHeight * s)); })
{
    setLookAndFeel (&look);
    addAndMakeVisible (canvas);
    canvas.addAndMakeVisible (backdrop);
    for (auto* c : std::initializer_list<juce::Component*> {
             &waveform, &gear, &bpmBox, &sigBox, &capture, &playWord, &previewButton, &dragButton,
             &repeats, &rate, &fadeIn, &pan, &output, &chorusDepth, &chorusMix, &phoneTone, &phoneMix,
             &bvSize, &bvMix, &chorusOn, &phoneOn, &bvOn })
        canvas.addAndMakeVisible (c);
    canvas.addChildComponent (bpmEditor);
    canvas.addChildComponent (settings);

    // Posiciones en el lienzo base 1307 x 1203.
    canvas.setBounds (0, 0, baseWidth, baseHeight);
    backdrop.setBounds (canvas.getLocalBounds());
    settings.setBounds (canvas.getLocalBounds());
    bpmBox.setBounds (859, 88, 118, 56);
    sigBox.setBounds (1004, 88, 120, 56);
    bpmEditor.setBounds (864, 93, 108, 46);
    gear.setBounds (1158, 91, 48, 48);
    waveform.setBounds (103, 215, 1102, 249);
    capture.setBounds (110, 485, 280, 79);
    playWord.setBounds (395, 485, 265, 79);
    previewButton.setBounds (665, 485, 261, 79);
    dragButton.setBounds (930, 485, 274, 79);
    repeats.setBounds (132, 673, 189, 61);
    rate.setBounds (350, 673, 181, 61);
    fadeIn.setCentreAndRadius ({ 678, 709 }, 50);
    pan.setCentreAndRadius ({ 891, 709 }, 50);
    output.setCentreAndRadius ({ 1103, 709 }, 50);
    Knob* small[] = { &chorusDepth, &chorusMix, &phoneTone, &phoneMix, &bvSize, &bvMix };
    const int xs[] = { 212, 361, 580, 729, 948, 1101 };
    for (int i = 0; i < 6; ++i)
        small[i]->setCentreAndRadius ({ xs[i], 943 }, 40);
    chorusOn.setBounds (372, 838, 71, 40);
    phoneOn.setBounds (734, 838, 71, 40);
    bvOn.setBounds (1109, 838, 71, 40);

    auto attach = [&p] (juce::ComboBox& box, const char* id)
    {
        auto* param = p.apvts.getParameter (id);
        box.addItemList (param->getAllValueStrings(), 1);
        return std::make_unique<juce::ComboBoxParameterAttachment> (*param, box);
    };
    repeatsAttachment = attach (repeats, ID::repeats);
    rateAttachment = attach (rate, ID::rate);
    repeats.setTitle ("Repeats");
    rate.setTitle ("Rate");

    capture.onClick = [this] { processor.toggleCapture(); };
    playWord.onClick = [this] { processor.playWord(); };
    previewButton.onClick = [this] { processor.preview(); };
    dragButton.onDragStart = [this] { startDrag(); };
    dragButton.onClick = [this]
    {
        if (! dragButton.wasDragged())
            showMessage ("DRAG THIS BUTTON ONTO A TRACK");
    };
    gear.onClick = [this] { settings.open(); };

    bpmBox.onDragStart = [this] { dragStartBpm = processor.getBpm(); };
    bpmBox.onDrag = [this] (float d) { processor.setUserBpm (std::round (dragStartBpm + d * 0.25f)); };
    bpmBox.onDoubleClick = [this] { editBpm(); };
    sigBox.onClick = [this] { chooseTimeSig(); };

    bpmEditor.setJustification (juce::Justification::centred);
    bpmEditor.setFont (font (Face::semiBold, 23.0f));
    bpmEditor.setInputRestrictions (6, "0123456789.");
    bpmEditor.onReturnKey = [this]
    {
        if (bpmEditor.getText().getDoubleValue() > 0.0)
            processor.setUserBpm (bpmEditor.getText().getDoubleValue());
        bpmEditor.setVisible (false);
    };
    bpmEditor.onEscapeKey = [this] { bpmEditor.setVisible (false); };
    bpmEditor.onFocusLost = [this] { bpmEditor.setVisible (false); };

    const float scale = processor.getUiScale();
    setResizable (true, true);
    setResizeLimits (523, 481, 1961, 1805);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (juce::roundToInt (baseWidth * scale), juce::roundToInt (baseHeight * scale));

    timerCallback();
    startTimerHz (30);
}

VoxEditor::~VoxEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VoxEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / baseWidth, (float) getHeight() / baseHeight);
    canvas.setTransform (juce::AffineTransform::scale (scale));
    processor.setUiScale (scale);
}

void VoxEditor::timerCallback()
{
    const bool capturing = processor.isCapturing();
    const bool ready = processor.hasTake() && ! capturing;
    capture.setActive (capturing);
    playWord.setEnabled (ready);
    previewButton.setEnabled (ready);
    dragButton.setEnabled (ready);
    playWord.setActive (processor.getPlayMode() == StutterEngine::Mode::word);
    previewButton.setActive (processor.getPlayMode() == StutterEngine::Mode::preview);

    const bool hostTempo = processor.hasHostTempo();
    int num = 4, den = 4;
    processor.getTimeSig (num, den);
    const double bpm = processor.getBpm();
    bpmBox.set (std::abs (bpm - std::round (bpm)) < 0.005 ? juce::String (juce::roundToInt (bpm))
                                                           : juce::String (bpm, 2), ! hostTempo);
    sigBox.set (juce::String (num) + "/" + juce::String (den), ! hostTempo);

    double start = 0.0, length = 0.3;
    processor.getSelection (start, length);
    const auto pill = juce::String (processor.getTakeSeconds(), 1) + " s TAKE  |  WORD "
                      + juce::String (juce::roundToInt (length * 1000.0)) + " ms";
    waveform.refresh();

    const bool expired = message.isNotEmpty() && juce::Time::getMillisecondCounter() > messageUntil;
    if (expired) message.clear();
    if (pill != pillText || expired)
    {
        pillText = pill;
        canvas.repaint (226, 160, 900, 42);
    }
}

void VoxEditor::paintStatus (juce::Graphics& g)
{
    if (settings.isVisible())
        return;
    g.setColour (text);
    label (g, pillText, Face::semiBold, 17.0f, 0.02f, { 250.0f, 162.0f, 296.0f, 37.0f });
    if (message.isNotEmpty())
    {
        g.setColour (cyan);
        label (g, message, Face::semiBold, 18.0f, 0.06f, { 570.0f, 162.0f, 620.0f, 37.0f },
               juce::Justification::centredRight);
    }
}

void VoxEditor::showMessage (const juce::String& m)
{
    message = m;
    messageUntil = juce::Time::getMillisecondCounter() + 3500;
    canvas.repaint (226, 160, 980, 42);
}

void VoxEditor::startDrag()
{
    const auto file = processor.exportStutter();
    if (! file.existsAsFile())
    {
        showMessage ("EXPORT FAILED - CHECK THE FOLDER IN SETTINGS");
        return;
    }
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, &dragButton);
}

void VoxEditor::editBpm()
{
    bpmEditor.setText (juce::String (processor.getBpm()), false);
    bpmEditor.setVisible (true);
    bpmEditor.toFront (true);
    bpmEditor.grabKeyboardFocus();
    bpmEditor.selectAll();
}

void VoxEditor::chooseTimeSig()
{
    static const std::pair<int, int> sigs[] = { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 8 }, { 7, 8 }, { 12, 8 } };
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    for (int i = 0; i < 7; ++i)
        menu.addItem (i + 1, juce::String (sigs[i].first) + "/" + juce::String (sigs[i].second));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sigBox),
        [safe = juce::Component::SafePointer<VoxEditor> (this)] (int result)
        {
            if (safe != nullptr && result > 0)
                safe->processor.setUserTimeSig (sigs[result - 1].first, sigs[result - 1].second);
        });
}
