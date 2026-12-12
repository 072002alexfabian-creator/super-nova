#pragma once
#include "Plugin.h"

class DrumsLook : public juce::LookAndFeel_V4
{
public:
    DrumsLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class DrumsEditor : public juce::AudioProcessorEditor,
                    public juce::FileDragAndDropTarget,
                    public juce::DragAndDropContainer,
                    private juce::Timer
{
public:
    explicit DrumsEditor (DrumsProcessor&);
    ~DrumsEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { hovering = true;  repaint(); }
    void fileDragExit (const juce::StringArray&) override            { hovering = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;
    int tileAt (juce::Point<int>) const; // -1 loop, >= 0 golpe, -2 nada
    juce::Rectangle<int> tileBounds (int visibleIndex) const;

    DrumsProcessor& proc;
    DrumsLook look;
    std::array<Knob, 6> knobs;
    juce::TextButton openButton { "CARGAR AUDIO" }, playClone { "PLAY CLON" }, playOriginal { "PLAY ORIGINAL" },
                     stopButton { "STOP" }, folderButton { "ABRIR CARPETA" }, previous { "<" }, next { ">" };
    std::unique_ptr<juce::FileChooser> chooser;
    int page = 0, seenVersion = -1, pressed = -2;
    bool hovering = false, dragged = false;
    juce::uint32 changedAt = 0;
};
