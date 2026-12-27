#include "SettingsPanel.h"

namespace amv
{
using namespace theme;
namespace { constexpr int scales[] = { 50, 65, 75, 100, 125, 150 }; }

SettingsPanel::SettingsPanel (VoxProcessor& p, std::function<void (float)> apply)
    : processor (p), applyScale (std::move (apply))
{
    for (int s : scales)
        size.addItem (juce::String (s) + " %", s);
    size.onChange = [this] { if (size.getSelectedId() > 0) applyScale ((float) size.getSelectedId() / 100.0f); };

    fade.setSliderStyle (juce::Slider::LinearHorizontal);
    fade.setRange (0.5, 20.0, 0.1);
    fade.setTextBoxStyle (juce::Slider::TextBoxRight, true, 90, 30);
    fade.setTextValueSuffix (" ms");
    fade.setDoubleClickReturnValue (true, 3.0);
    fade.onValueChange = [this] { processor.setMicroFadeMs ((float) fade.getValue()); };

    folder.setMinimumHorizontalScale (0.6f);
    folder.setFont (font (Face::medium, 18.0f));

    choose.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Export folder", processor.getExportFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [safe = juce::Component::SafePointer<SettingsPanel> (this)] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (safe != nullptr && f != juce::File())
                {
                    safe->processor.setExportFolder (f);
                    safe->folder.setText (f.getFullPathName(), juce::dontSendNotification);
                }
            });
    };
    close.onClick = [this] { setVisible (false); };

    for (auto* c : std::initializer_list<juce::Component*> { &size, &fade, &folder, &choose, &close })
        addAndMakeVisible (c);
    setWantsKeyboardFocus (true);
}

void SettingsPanel::open()
{
    const int percent = juce::roundToInt (processor.getUiScale() * 100.0f);
    size.setSelectedId (percent, juce::dontSendNotification);
    if (size.getSelectedId() == 0)
        size.setText (juce::String (percent) + " %", juce::dontSendNotification);
    fade.setValue (processor.getMicroFadeMs(), juce::dontSendNotification);
    folder.setText (processor.getExportFolder().getFullPathName(), juce::dontSendNotification);
    setVisible (true);
    toFront (true);
}

void SettingsPanel::paint (juce::Graphics& g)
{
    g.fillAll (background.withAlpha (0.82f));
    const auto c = card();
    glassPanel (g, c.toFloat(), 28.0f, 16.0f, neon);
    g.setColour (text);
    g.setFont (font (Face::condensedBold, 36.0f, 0.04f));
    g.drawText ("SETTINGS", c.getX() + 40, c.getY() + 24, 300, 44, juce::Justification::centredLeft);
    g.setColour (textSoft);
    g.setFont (font (Face::semiBold, 18.0f, 0.08f));
    const char* labels[] = { "INTERFACE SIZE", "MICROFADE LENGTH", "EXPORT FOLDER" };
    for (int i = 0; i < 3; ++i)
        g.drawText (labels[i], c.getX() + 40, c.getY() + 92 + i * 88, 400, 24, juce::Justification::centredLeft);
}

void SettingsPanel::resized()
{
    const auto c = card();
    const int x = c.getX() + 40, w = c.getWidth() - 80;
    size.setBounds (x - 3, c.getY() + 118, 220, 46);
    fade.setBounds (x, c.getY() + 208, w, 40);
    folder.setBounds (x, c.getY() + 296, w - 160, 40);
    choose.setBounds (x + w - 150, c.getY() + 294, 150, 44);
    close.setBounds (x + w - 150, c.getBottom() - 66, 150, 44);
}

void SettingsPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! card().contains (e.getPosition()))
        setVisible (false);
}
}
