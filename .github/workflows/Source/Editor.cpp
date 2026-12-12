#include "Editor.h"

using C = juce::Colour;
static const C transientColour (0xfff2d45c), sustainColour (0xffb579d6);

void Look::apply (const Theme& t)
{
    current = &t;
    const C text (t.text), accent (t.accent);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::backgroundColourId, C (t.ghost));
    setColour (juce::Slider::thumbColourId, accent);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextButton::buttonColourId, C (t.panel));
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    if (&t == &themes[0]) // tricolor: botones activos en verde
    {
        setColour (juce::TextButton::buttonOnColourId, C (0xff86e086));
        setColour (juce::TextButton::textColourOnId, text);
    }
    setColour (juce::ComboBox::backgroundColourId, C (t.screen));
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::ComboBox::outlineColourId, text.withAlpha (0.25f));
    setColour (juce::PopupMenu::backgroundColourId, C (t.panel));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

static void circle (juce::Graphics& g, juce::Point<float> c, float r) { g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2); }

static void shade (juce::Graphics& g, juce::Point<float> c, float r, C top, C bottom)
{
    g.setGradientFill ({ top, c.x - r * 0.4f, c.y - r, bottom, c.x + r * 0.4f, c.y + r, false });
    circle (g, c, r);
}

// Perilla cilíndrica: base con profundidad, tapa de color y línea indicadora.
void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                             float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const C tint = s.getProperties().contains ("tint") ? C ((juce::uint32) (juce::int64) s.getProperties()["tint"])
                                                      : C (current->knob);
    const bool enabled = s.isEnabled();

    const float ring = r * 0.93f, width = juce::jmax (3.0f, r * 0.085f);
    const juce::PathStrokeType stroke (width, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    juce::Path back, val;
    back.addCentredArc (c.x, c.y, ring, ring, 0, a0, a1, true);
    g.setColour (C (current->text).withAlpha (0.16f));
    g.strokePath (back, stroke);
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0 && s.getMinimum() + s.getMaximum() < 0.001
                         && s.getMinimum() + s.getMaximum() > -0.001;
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    val.addCentredArc (c.x, c.y, ring, ring, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (C (current->accent).withAlpha (enabled ? 1.0f : 0.35f));
    g.strokePath (val, stroke);

    const float body = r * 0.73f, depth = r * 0.09f;
    const auto low = c.translated (0, depth);
    juce::Path foot;
    foot.addEllipse (low.x - body, low.y - body, body * 2, body * 2);
    juce::DropShadow (juce::Colours::black.withAlpha (0.45f), juce::roundToInt (r * 0.18f) + 2,
                      { 0, juce::roundToInt (r * 0.07f) + 1 }).drawForPath (g, foot);
    g.setColour (tint.darker (0.9f));
    circle (g, low, body);
    g.fillRect (c.x - body, c.y, body * 2, depth);
    shade (g, c, body, tint.brighter (0.7f), tint.darker (0.5f));
    shade (g, c, body * 0.88f, tint.darker (0.15f), tint.brighter (0.25f));
    shade (g, c, body * 0.74f, tint.brighter (0.5f), tint.darker (0.12f));

    const juce::Line<float> mark (c.getPointOnCircumference (body * 0.28f, angle), c.getPointOnCircumference (body * 0.88f, angle));
    const float mw = juce::jmax (2.5f, r * 0.09f);
    g.setColour (juce::Colours::white.withAlpha (enabled ? 0.95f : 0.5f));
    g.drawLine (mark, mw + 2.0f);
    g.setColour (tint.getPerceivedBrightness() < 0.4f ? juce::Colours::white : C (current->text));
    g.drawLine (mark, mw);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f, 2.5f);
    const bool pressed = down || b.getToggleState();
    if (! pressed)
    {
        g.setColour (C (current->text).withAlpha (0.25f));
        g.fillRoundedRectangle (r.translated (0, 2.0f), 6.0f);
    }
    const C fill = over ? colour.brighter (0.08f) : colour;
    g.setGradientFill ({ pressed ? fill.darker (0.15f) : fill.brighter (0.35f), 0, r.getY(), fill, 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (C (current->text).withAlpha (0.22f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

ClipperEditor::ClipperEditor (ClipperProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);

    const char* ids[numKnobs]   = { "drive", "softness", "ceiling", "output", "link", "transient", "sustain",
                                    "attack", "release", "clip", "sens", "drummix" };
    const char* names[numKnobs] = { "DRIVE", "SOFTNESS", "CEILING", "OUTPUT", "STEREO LINK", "TRANSIENT", "SUSTAIN",
                                    "ATTACK", "RELEASE", "CLIP", "SENSITIVITY", "MIX" };
    for (int i = 0; i < numKnobs; ++i)
    {
        auto& k = knobs[(size_t) i];
        auto* par = proc.apvts.getParameter (ids[i]);
        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 92, 17);
        addAndMakeVisible (k.label);
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<SA> (proc.apvts, ids[i], k.slider);
        const int decimals = (i == drive || i == ceiling || i == output || i == clip) ? 2 : 1;
        const auto unit = " " + par->getLabel();
        k.slider.textFromValueFunction = [decimals, unit] (double v) { return juce::String (v, decimals) + unit; };
        k.slider.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
        k.slider.updateText();
    }
    for (int i : { (int) transient, (int) attack })
        knobs[(size_t) i].slider.getProperties().set ("tint", (juce::int64) transientColour.getARGB());
    for (int i : { (int) sustain, (int) release })
        knobs[(size_t) i].slider.getProperties().set ("tint", (juce::int64) sustainColour.getARGB());

    const char* tIds[]   = { "drums", "match", "delta", "bypass", "cliplink", "strict" };
    const char* tNames[] = { "DRUM MODE", "MATCH", "DELTA", "BYPASS", "LINK", "STRICT" };
    for (size_t i = 0; i < toggles.size(); ++i)
    {
        auto& t = toggles[i];
        t.button.setButtonText (tNames[i]);
        t.button.setClickingTogglesState (true);
        addAndMakeVisible (t.button);
        t.attachment = std::make_unique<BA> (proc.apvts, tIds[i], t.button);
    }
    toggles[4].button.setTooltip ("Enlaza Clip con Ceiling");
    toggles[5].button.setTooltip ("Encendido: ninguna muestra pasa el Ceiling. Apagado: menos aliasing, pero puede haber picos por encima.");

    const char* modeNames[] = { "HARD", "SOFT", "ROUND" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = modes[(size_t) i];
        b.setButtonText (modeNames[i]);
        b.onClick = [this, i]
        {
            auto* m = proc.apvts.getParameter ("mode");
            m->beginChangeGesture();
            m->setValueNotifyingHost (m->convertTo0to1 ((float) i));
            m->endChangeGesture();
            refresh();
        };
        addAndMakeVisible (b);
    }

    os.addItemList ({ "Zero Latency", "Auto HQ", "Off", "2x", "4x", "8x", "16x" }, 1);
    addAndMakeVisible (os);
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "os", os);

    addAndMakeVisible (resetButton);
    resetButton.onClick = [this] { shownIn = shownOut = shownTp = shownClip = 0; };

    speed.setRange (0.25, 2.0, 0.05);
    speed.setValue (proc.scopeSpeed.load(), juce::dontSendNotification);
    speed.onValueChange = [this] { proc.scopeSpeed = (float) speed.getValue(); };
    addAndMakeVisible (speed);

    for (size_t i = 0; i < swatches.size(); ++i)
    {
        swatches[i].setTooltip (themes[i].name);
        swatches[i].setTitle (juce::String ("Tema ") + themes[i].name);
        swatches[i].setAlpha (0.0f); // el círculo se dibuja en paint
        swatches[i].onClick = [this, i] { setTheme ((int) i); };
        addAndMakeVisible (swatches[i]);
    }

    // Con el enlace activo, mover Clip mueve Ceiling.
    knobs[clip].slider.onValueChange = [this]
    {
        auto& s = knobs[clip].slider;
        if (value ("cliplink") > 0.5f && s.isMouseButtonDown())
            knobs[ceiling].slider.setValue (s.getValue(), juce::sendNotificationSync);
    };

    setSize (960, 660);
    setTheme (proc.apvts.state.getProperty ("theme", 0));
    refresh();
    startTimerHz (30);
}

ClipperEditor::~ClipperEditor() { setLookAndFeel (nullptr); }

void ClipperEditor::setTheme (int i)
{
    themeIndex = juce::jlimit (0, (int) themes.size() - 1, i);
    proc.apvts.state.setProperty ("theme", themeIndex, nullptr);
    look.apply (themes[(size_t) themeIndex]);
    sendLookAndFeelChange();
    repaint();
}

void ClipperEditor::refresh()
{
    const bool on = value ("drums") > 0.5f;
    for (int i : { (int) transient, (int) sustain, (int) attack, (int) release, (int) sens, (int) drummix })
    {
        knobs[(size_t) i].slider.setVisible (on);
        knobs[(size_t) i].label.setVisible (on);
    }
    toggles[0].button.setButtonText (on ? "DRUM MODE  ON" : "DRUM MODE  OFF");

    for (int i = 0; i < 3; ++i)
        modes[(size_t) i].setToggleState ((int) value ("mode") == i, juce::dontSendNotification);

    const bool linked = value ("cliplink") > 0.5f;
    toggles[4].button.setButtonText (linked ? "LINK ON" : "LINK OFF");
    if (linked && std::abs (value ("clip") - value ("ceiling")) > 0.005f)
        knobs[clip].slider.setValue (value ("ceiling"), juce::sendNotificationSync);
}

void ClipperEditor::timerCallback()
{
    const int saved = proc.apvts.state.getProperty ("theme", 0);
    if (saved != themeIndex) setTheme (saved);
    refresh();

    const auto rd = proc.scopeFifo.read (proc.scopeFifo.getNumReady());
    auto add = [this] (int start, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            std::move (history.begin() + 1, history.end(), history.begin());
            history.back() = proc.scopeData[(size_t) (start + i)];
        }
    };
    add (rd.startIndex1, rd.blockSize1);
    add (rd.startIndex2, rd.blockSize2);

    const float in = proc.inPeak.exchange (0), out = proc.outPeak.exchange (0);
    const float tp = proc.truePeak.exchange (0), gr = proc.maxClipDb.exchange (0);
    liveIn = juce::jmax (in, liveIn * 0.85f);
    liveOut = juce::jmax (out, liveOut * 0.85f);
    liveGr = juce::jmax (gr, liveGr * 0.85f);
    shownIn = juce::jmax (shownIn, in);
    shownOut = juce::jmax (shownOut, out);
    shownTp = juce::jmax (shownTp, tp);
    shownClip = juce::jmax (shownClip, gr);
    repaint();
}

static void card (juce::Graphics& g, juce::Rectangle<float> r, const Theme& t)
{
    g.setColour (C (t.text).withAlpha (0.18f));
    g.fillRoundedRectangle (r.translated (0, 3.0f), 10.0f);
    g.setGradientFill ({ C (t.panel).brighter (0.2f), 0, r.getY(), C (t.panel).darker (0.05f), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.6f), 9.5f, 1.0f);
}

void ClipperEditor::paint (juce::Graphics& g)
{
    const auto& t = look.theme();
    const C bg (t.bg), text (t.text), accent (t.accent);
    g.setGradientFill ({ bg.brighter (0.1f), 0, 0, bg.darker (0.08f), 0, (float) getHeight(), false });
    g.fillAll();
    if (themeIndex == 0) // franjas verde, amarilla y celeste
    {
        g.setColour (C (0xff77e077));
        g.fillRect (0, 0, getWidth(), 62);
        g.setColour (C (0xff7fbfff));
        g.fillRect (0, 411, getWidth(), getHeight() - 411);
    }

    g.setColour (text);
    g.setFont (juce::Font (juce::FontOptions (34.0f, juce::Font::bold)).withExtraKerningFactor (0.18f));
    g.drawText ("BAGGI", 24, 12, 220, 40, juce::Justification::centredLeft);
    g.setColour (accent);
    g.fillRect (26, 52, 46, 4);

    for (size_t i = 0; i < swatches.size(); ++i)
    {
        const auto r = swatches[i].getBounds().toFloat().reduced (5.0f);
        g.setColour (C (themes[i].bg));
        g.fillEllipse (r);
        if (i == 0)
        {
            juce::Graphics::ScopedSaveState state (g);
            juce::Path clipPath;
            clipPath.addEllipse (r);
            g.reduceClipRegion (clipPath);
            g.setColour (C (0xff77e077));
            g.fillRect (r.withHeight (r.getHeight() / 3.0f));
            g.setColour (C (0xff7fbfff));
            g.fillRect (r.withTrimmedTop (r.getHeight() * 2.0f / 3.0f));
        }
        const bool on = (int) i == themeIndex;
        g.setColour (on ? text : juce::Colours::white);
        g.drawEllipse (r.expanded (on ? 2.0f : 0.0f), on ? 2.5f : 1.5f);
    }

    const juce::Rectangle<float> driveCard (20, 68, 226, 336), screen (258, 68, 564, 336), meterCard (834, 68, 106, 336),
                                 ceilCard (20, 418, 226, 176), drumCard (258, 418, 564, 176), outCard (834, 418, 106, 226),
                                 bar (20, 606, 802, 38);
    for (auto r : { driveCard, screen, meterCard, ceilCard, drumCard, outCard, bar })
        card (g, r, t);

    // Pantalla: onda, con la curva en un recuadro.
    const auto sw = screen.reduced (10.0f);
    g.setColour (C (t.screen));
    g.fillRoundedRectangle (sw, 6.0f);
    const auto s = sw.withTrimmedBottom (46.0f).reduced (8.0f);
    const float ceilGain = juce::Decibels::decibelsToGain (value ("ceiling"));
    const float clipGain = juce::Decibels::decibelsToGain (value (value ("cliplink") > 0.5f ? "ceiling" : "clip"));
    const float mid = s.getCentreY(), half = s.getHeight() * 0.42f;
    auto yOf = [&] (float v) { return mid - juce::jlimit (-1.15f, 1.15f, v) * half; };
    g.setColour (text.withAlpha (0.1f));
    for (int i = 0; i <= 10; ++i)
        g.drawVerticalLine ((int) (s.getX() + s.getWidth() * (float) i / 10.0f), s.getY(), s.getBottom());
    for (float v : { -0.5f, 0.0f, 0.5f })
        g.drawHorizontalLine ((int) yOf (v), s.getX(), s.getRight());

    const float dx = s.getWidth() / (float) history.size();
    bool signal = false;
    for (size_t i = 0; i < history.size(); ++i)
    {
        const float x = s.getX() + dx * (float) i;
        const auto& h = history[i];
        signal = signal || h.preMax > 0.001f || h.preMin < -0.001f;
        g.setColour (C (t.ghost));
        g.fillRect (x, yOf (h.preMax), dx, juce::jmax (1.0f, yOf (h.preMin) - yOf (h.preMax)));
        g.setColour (accent);
        g.fillRect (x, yOf (h.postMax), dx, juce::jmax (1.0f, yOf (h.postMin) - yOf (h.postMax)));
    }
    const float dash[] = { 6.0f, 4.0f };
    g.setColour (text.withAlpha (0.7f));
    for (float v : { clipGain, -clipGain })
        g.drawDashedLine ({ s.getX(), yOf (v), s.getRight(), yOf (v) }, dash, 2, 1.2f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("PRE / POST", s.toNearestInt(), juce::Justification::topLeft);
    if (! signal)
    {
        g.setColour (text.withAlpha (0.35f));
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText ("SIN SEÑAL", s.withHeight (s.getHeight() * 0.8f).toNearestInt(), juce::Justification::centred);
    }

    // Curva de transferencia (incluye el Ceiling).
    const juce::Rectangle<float> cv (sw.getRight() - 112.0f, sw.getY() + 8.0f, 104.0f, 92.0f);
    g.setColour (C (t.panel).withAlpha (0.95f));
    g.fillRoundedRectangle (cv, 6.0f);
    g.setColour (text.withAlpha (0.2f));
    g.drawHorizontalLine ((int) cv.getCentreY(), cv.getX() + 6, cv.getRight() - 6);
    g.drawVerticalLine ((int) cv.getCentreX(), cv.getY() + 6, cv.getBottom() - 6);
    juce::Path path;
    for (int i = 0; i <= 100; ++i)
    {
        const float in = -1.6f + 3.2f * (float) i / 100.0f;
        const float out = juce::jlimit (-ceilGain, ceilGain,
                                        clipGain * dsp_core::shape (in / clipGain, value ("softness") * 0.01f, (int) value ("mode")));
        const juce::Point<float> pt (cv.getX() + 6 + (cv.getWidth() - 12) * (float) i / 100.0f, cv.getCentreY() - out * 36.0f);
        if (i == 0) path.startNewSubPath (pt); else path.lineTo (pt);
    }
    g.setColour (accent);
    g.strokePath (path, juce::PathStrokeType (2.5f));

    auto db = [] (float v) { return v < 1.0e-5f ? juce::String ("-inf") : juce::String (juce::Decibels::gainToDecibels (v), 1); };
    const juce::String titles[] = { "INPUT PEAK", "OUTPUT PEAK", "TRUE PEAK EST.", "CLIP MAX" };
    const juce::String values[] = { db (shownIn), db (shownOut), db (shownTp), juce::String (shownClip, 1) };
    for (int i = 0; i < 4; ++i)
    {
        const juce::Rectangle<int> cell ((int) sw.getX() + i * 136, (int) sw.getBottom() - 42, 136, 40);
        g.setColour (text);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (titles[i], cell.withHeight (14), juce::Justification::centred);
        g.setColour (accent);
        g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
        g.drawText (values[i], cell.withTrimmedTop (14), juce::Justification::centred);
    }

    // Medidores verticales.
    auto level = [] (float v) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (v, -48.0f) + 48.0f) / 54.0f); };
    const float fills[] = { level (liveIn), level (liveOut), juce::jlimit (0.0f, 1.0f, liveGr / 18.0f) };
    const char* meterNames[] = { "IN", "OUT", "CLIP" };
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<float> track (848.0f + (float) i * 28.0f, 82.0f, 22.0f, 294.0f);
        g.setColour (C (t.screen));
        g.fillRoundedRectangle (track, 4.0f);
        const float height = (track.getHeight() - 6.0f) * fills[i];
        g.setColour (i == 2 ? C (0xffc4432f) : accent);
        g.fillRect (track.getX() + 3.0f, i == 2 ? track.getY() + 3.0f : track.getBottom() - 3.0f - height, 16.0f, height);
        g.setColour (text);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (meterNames[i], juce::Rectangle<float> (track.getX() - 3, 380.0f, 28.0f, 16.0f).toNearestInt(),
                    juce::Justification::centred);
    }

    if (value ("drums") < 0.5f)
    {
        g.setColour (text);
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText ("TRANSIENT SHAPER", 258, 486, 564, 26, juce::Justification::centred);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (juce::String::fromUTF8 ("Activa Drum Mode para dar forma al ataque y la cola antes del recorte."),
                    258, 514, 564, 22, juce::Justification::centred);
    }

    g.setColour (text);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("CALIDAD", 34, 610, 100, 30, juce::Justification::centredLeft);
    g.drawText ("SCOPE SPEED", 300, 610, 90, 30, juce::Justification::centredLeft);
}

void ClipperEditor::resized()
{
    auto knob = [this] (int i, int x, int y, int w, int h)
    {
        knobs[(size_t) i].label.setBounds (x, y, w, 16);
        knobs[(size_t) i].slider.setBounds (x, y + 16, w, h - 16);
    };

    for (int i = 0; i < 7; ++i)
        swatches[(size_t) i].setBounds (258 + i * 34, 18, 32, 32);
    toggles[1].button.setBounds (640, 18, 94, 34);
    toggles[2].button.setBounds (742, 18, 94, 34);
    toggles[3].button.setBounds (844, 18, 96, 34);

    knob (drive, 36, 74, 194, 190);
    knob (softness, 83, 264, 100, 100);
    for (int i = 0; i < 3; ++i)
        modes[(size_t) i].setBounds (30 + i * 69, 368, 68, 28);

    knob (clip, 24, 452, 88, 112);
    knob (ceiling, 154, 452, 88, 112);
    toggles[4].button.setBounds (103, 490, 60, 30);
    toggles[5].button.setBounds (93, 564, 80, 28);

    toggles[0].button.setBounds (470, 424, 140, 28);
    knob (transient, 266, 452, 124, 138);
    knob (attack, 390, 470, 72, 100);
    knob (sens, 466, 470, 74, 100);
    knob (drummix, 544, 470, 74, 100);
    knob (release, 622, 470, 72, 100);
    knob (sustain, 692, 452, 124, 138);

    knob (output, 840, 424, 94, 108);
    knob (link, 840, 532, 94, 108);

    os.setBounds (108, 612, 150, 26);
    speed.setBounds (390, 613, 150, 24);
    resetButton.setBounds (700, 609, 114, 32);
}
