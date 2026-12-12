#include "Editor.h"

using C = juce::Colour;
namespace col
{
const C green (0xff77e077), yellow (0xfffbf99a), blue (0xff7fbfff), panel (0xffa9d3fd), cream (0xfffcfbc8),
        dark (0xff14212e), wave (0xff17692a), ghost (0xffa9cf8f), knob (0xff3c4656), on (0xff86e086);
}

static constexpr int perPage = 16;
static const juce::Rectangle<int> screenArea (24, 76, 912, 236), loopArea (24, 326, 190, 120);

DrumsLook::DrumsLook()
{
    setColour (juce::Slider::textBoxTextColourId, col::dark);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::dark);
    setColour (juce::TextButton::buttonColourId, col::panel);
    setColour (juce::TextButton::textColourOffId, col::dark);
}

void DrumsLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float a0, float a1, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const juce::PathStrokeType stroke (juce::jmax (3.0f, r * 0.09f));
    juce::Path back, value;
    back.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0, a0, a1, true);
    value.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0, a0, angle, true);
    g.setColour (col::dark.withAlpha (0.16f)); g.strokePath (back, stroke);
    g.setColour (col::wave);                   g.strokePath (value, stroke);

    const float body = r * 0.72f;
    juce::Path foot;
    foot.addEllipse (c.x - body, c.y - body + 3, body * 2, body * 2);
    juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 8, { 0, 3 }).drawForPath (g, foot);
    auto disc = [&] (float radius, C top, C bottom)
    {
        g.setGradientFill ({ top, c.x - radius * 0.4f, c.y - radius, bottom, c.x + radius * 0.4f, c.y + radius, false });
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2, radius * 2);
    };
    disc (body, col::knob.brighter (0.8f), col::knob.darker (0.6f));
    disc (body * 0.86f, col::knob.darker (0.2f), col::knob.brighter (0.3f));
    disc (body * 0.73f, col::knob.brighter (0.45f), col::knob.darker (0.2f));
    g.setColour (juce::Colours::white);
    g.drawLine ({ c.getPointOnCircumference (body * 0.3f, angle), c.getPointOnCircumference (body * 0.86f, angle) },
                juce::jmax (2.5f, r * 0.1f));
}

void DrumsLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.5f, 2.5f);
    if (! down) { g.setColour (col::dark.withAlpha (0.25f)); g.fillRoundedRectangle (r.translated (0, 2), 6); }
    const C fill = down ? col::on : (over ? col::panel.brighter (0.3f) : col::panel.brighter (0.1f));
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6);
    g.setColour (col::dark.withAlpha (0.25f));
    g.drawRoundedRectangle (r, 6, 1);
}

DrumsEditor::DrumsEditor (DrumsProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    const char* ids[]   = { "clean", "punch", "low", "air", "sens", "output" };
    const char* names[] = { "CLEAN", "PUNCH", "LOW", "AIR", "SENSITIVITY", "OUTPUT" };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        auto* par = proc.apvts.getParameter (ids[i]);
        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
        addAndMakeVisible (k.label);
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
        const auto unit = " " + par->getLabel();
        k.slider.textFromValueFunction = [unit] (double v) { return juce::String (v, 1) + unit; };
        k.slider.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
        k.slider.sendLookAndFeelChange();
        k.slider.updateText();
        k.slider.onValueChange = [this] { changedAt = juce::Time::getMillisecondCounter(); };
    }

    for (auto* b : { &openButton, &playClone, &playOriginal, &stopButton, &folderButton, &previous, &next })
        addAndMakeVisible (*b);

    openButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Elige un audio", juce::File(), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              { if (fc.getResult().existsAsFile()) { page = 0; proc.load (fc.getResult()); } });
    };
    playClone.onClick    = [this] { proc.playLoop (false); };
    playOriginal.onClick = [this] { proc.playLoop (true); };
    stopButton.onClick   = [this] { proc.stop(); };
    folderButton.onClick = [this] { auto f = proc.exportFolder(); f.createDirectory(); f.startAsProcess(); };
    previous.onClick     = [this] { page = juce::jmax (0, page - 1); repaint(); };
    next.onClick         = [this]
    {
        proc.withResult ([this] (const engine::Result& r)
        { if ((page + 1) * perPage < (int) r.hits.size()) ++page; });
        repaint();
    };

    setSize (960, 660);
    startTimerHz (15);
}

DrumsEditor::~DrumsEditor() { setLookAndFeel (nullptr); }

void DrumsEditor::timerCallback()
{
    // Al soltar una perilla se vuelve a clonar con los ajustes nuevos.
    if (changedAt != 0 && juce::Time::getMillisecondCounter() - changedAt > 350 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
    {
        changedAt = 0;
        proc.reprocess();
    }
    if (proc.getVersion() != seenVersion) { seenVersion = proc.getVersion(); repaint(); }
}

bool DrumsEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() > 0 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;mp3;flac;ogg;wma;m4a");
}

void DrumsEditor::filesDropped (const juce::StringArray& files, int, int)
{
    hovering = false;
    page = 0;
    proc.load (juce::File (files[0]));
    repaint();
}

juce::Rectangle<int> DrumsEditor::tileBounds (int i) const
{
    return { 226 + (i % 8) * 89, 326 + (i / 8) * 62, 85, 58 };
}

int DrumsEditor::tileAt (juce::Point<int> pos) const
{
    int found = -2;
    proc.withResult ([&] (const engine::Result& r)
    {
        if (loopArea.contains (pos)) found = -1;
        for (int i = 0; i < perPage && page * perPage + i < (int) r.hits.size(); ++i)
            if (tileBounds (i).contains (pos)) found = page * perPage + i;
    });
    return found;
}

void DrumsEditor::mouseDown (const juce::MouseEvent& e) { pressed = tileAt (e.getPosition()); dragged = false; }

void DrumsEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed == -2 || dragged || e.getDistanceFromDragStart() < 6 || proc.isBusy()) return;
    dragged = true;
    const auto f = pressed == -1 ? proc.exportLoop() : proc.exportHit (pressed);
    if (f.existsAsFile())
        performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void DrumsEditor::mouseUp (const juce::MouseEvent&)
{
    if (! dragged && pressed == -1) proc.playLoop (false);
    if (! dragged && pressed >= 0)  proc.playHit (pressed);
    pressed = -2;
}

static void card (juce::Graphics& g, juce::Rectangle<int> r, C fill = col::panel)
{
    g.setColour (col::dark.withAlpha (0.18f));
    g.fillRoundedRectangle (r.toFloat().translated (0, 3), 10);
    g.setColour (fill);
    g.fillRoundedRectangle (r.toFloat(), 10);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawRoundedRectangle (r.toFloat().reduced (0.6f), 9.5f, 1);
}

static void drawWave (juce::Graphics& g, const juce::AudioBuffer<float>& b, juce::Rectangle<float> area, C colour)
{
    g.setColour (colour);
    const int columns = (int) area.getWidth(), n = b.getNumSamples();
    for (int x = 0; x < columns; ++x)
    {
        const int from = (int) ((juce::int64) x * n / columns), to = (int) ((juce::int64) (x + 1) * n / columns);
        const auto range = juce::FloatVectorOperations::findMinAndMax (b.getReadPointer (0) + from, juce::jmax (1, to - from));
        const float half = area.getHeight() * 0.48f, mid = area.getCentreY();
        g.fillRect (area.getX() + (float) x, mid - range.getEnd() * half, 1.0f,
                    juce::jmax (1.0f, (range.getEnd() - range.getStart()) * half));
    }
}

void DrumsEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::yellow);
    g.setColour (col::green); g.fillRect (0, 0, getWidth(), 62);
    g.setColour (col::blue);  g.fillRect (0, 460, getWidth(), getHeight() - 460);

    g.setColour (col::dark);
    g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)).withExtraKerningFactor (0.14f));
    g.drawText ("BAGGI DRUMS", 24, 10, 340, 40, juce::Justification::centredLeft);
    g.setColour (col::wave); g.fillRect (26, 50, 46, 4);

    card (g, screenArea);
    const auto screen = screenArea.reduced (10);
    g.setColour (hovering ? col::cream.brighter (0.6f) : col::cream);
    g.fillRoundedRectangle (screen.toFloat(), 6);

    bool loaded = false;
    proc.withResult ([&] (const engine::Result& r)
    {
        loaded = true;
        const auto area = screen.toFloat().reduced (6);
        drawWave (g, r.original, area, col::ghost);
        drawWave (g, r.loop, area, col::wave);
        g.setColour (col::dark.withAlpha (0.45f));
        for (const auto& h : r.hits)
            g.fillRect (area.getX() + area.getWidth() * (float) h.start / (float) r.loop.getNumSamples(),
                        area.getY(), 1.0f, area.getHeight());

        card (g, loopArea, col::green);
        g.setColour (col::dark);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText ("LOOP CLONADO", loopArea.withTrimmedBottom (44), juce::Justification::centred);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("arrastra a la playlist", loopArea.withTrimmedTop (60), juce::Justification::centred);

        for (int i = 0; i < perPage && page * perPage + i < (int) r.hits.size(); ++i)
        {
            const int index = page * perPage + i;
            const auto& h = r.hits[(size_t) index];
            const auto t = tileBounds (i);
            card (g, t, col::cream);
            drawWave (g, h.audio, t.toFloat().reduced (5).withTrimmedTop (16), col::wave);
            g.setColour (col::dark);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (juce::String (engine::typeName (h.type)) + " " + juce::String (index + 1),
                        t.withHeight (20), juce::Justification::centred);
        }
    });

    g.setColour (col::dark);
    if (! loaded || proc.isBusy() || hovering)
    {
        g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
        g.drawText (proc.isBusy() ? "CLONANDO..." : (hovering ? "SUELTA EL AUDIO" : "ARRASTRA AQUI TU AUDIO DE BATERIA"),
                    screen, juce::Justification::centred);
    }
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (proc.getStatus(), 380, 14, 200, 34, juce::Justification::centredLeft);

    card (g, { 24, 474, 912, 168 });
}

void DrumsEditor::resized()
{
    openButton.setBounds (800, 14, 140, 34);
    folderButton.setBounds (650, 14, 140, 34);
    playClone.setBounds (36, 484, 130, 34);
    playOriginal.setBounds (36, 524, 130, 34);
    stopButton.setBounds (36, 564, 130, 34);
    previous.setBounds (36, 604, 62, 30);
    next.setBounds (104, 604, 62, 30);
    for (int i = 0; i < 6; ++i)
    {
        const int x = 192 + i * 123;
        knobs[(size_t) i].label.setBounds (x, 486, 110, 18);
        knobs[(size_t) i].slider.setBounds (x, 506, 110, 124);
    }
}
