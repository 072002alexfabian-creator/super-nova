#pragma once
#include "Processor.h"

struct Theme
{
    const char* name;
    juce::uint32 swatch, bg, panel, screen, accent, wave, ghost, text, knob;
};

// Los seis temas salen de la paleta elegida; acentos y texto se oscurecen para que se lean.
inline const std::array<Theme, 6> themes {{
    { "Salvia", 0xff97b3ae, 0xff97b3ae, 0xfff0eeea, 0xffd2e0d3, 0xffb56656, 0xff3f665f, 0xff97b3ae, 0xff263633, 0xfff0eeea },
    { "Menta",  0xffd2e0d3, 0xffd2e0d3, 0xfff0eeea, 0xffffffff, 0xff55807a, 0xff3f665f, 0xffb9cdbc, 0xff28372f, 0xffd2e0d3 },
    { "Rubor",  0xfff0ddd6, 0xfff0ddd6, 0xfff0eeea, 0xfffffaf8, 0xffc0705f, 0xff55807a, 0xffe3beb3, 0xff432f2b, 0xfff0ddd6 },
    { "Coral",  0xfff2c3b9, 0xfff2c3b9, 0xfff0ddd6, 0xfff0eeea, 0xffa9503f, 0xff8e4638, 0xffe5a89b, 0xff432822, 0xfff2c3b9 },
    { "Arena",  0xffd6cbbf, 0xffd6cbbf, 0xfff0eeea, 0xfff9f7f4, 0xff7d6450, 0xff55706b, 0xffc4b5a5, 0xff38302a, 0xffd6cbbf },
    { "Perla",  0xfff0eeea, 0xfff0eeea, 0xfffaf9f7, 0xffffffff, 0xff5f8780, 0xffb56656, 0xffd6cbbf, 0xff2f3433, 0xfff0eeea },
}};

class Look : public juce::LookAndFeel_V4
{
public:
    Look() { apply (themes[0]); }
    void apply (const Theme&);
    const Theme& theme() const { return *current; }

    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (13.0f, juce::Font::bold); }

private:
    const Theme* current = &themes[0];
};

class ClipperEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ClipperEditor (ClipperProcessor&);
    ~ClipperEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<SA> attachment;
    };
    struct Toggle { juce::TextButton button; std::unique_ptr<BA> attachment; };

    void timerCallback() override;
    void setTheme (int);

    ClipperProcessor& proc;
    Look look;
    std::array<Knob, 9> knobs;      // drive, softness, ceiling, output, link, transient, sustain, attack, release
    std::array<Toggle, 4> toggles;  // drums, match, delta, bypass
    juce::ComboBox mode, os;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, osAtt;
    juce::TextButton resetButton { "RESET MAX" };
    std::array<juce::TextButton, 6> swatches;
    juce::TooltipWindow tooltips { this };
    int themeIndex = -1;
    juce::Slider speed { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };

    std::array<ScopePoint, 420> history {};
    float shownIn = 0, shownOut = 0, shownTp = 0, shownClip = 0;
};
