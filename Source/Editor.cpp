#include "Editor.h"

using C = juce::Colour;

void Look::apply (const Theme& t)
{
    current = &t;
    const C text (t.text), panel (t.panel), accent (t.accent);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::backgroundColourId, C (t.ghost));
    setColour (juce::Slider::thumbColourId, accent);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

static juce::Path circle (juce::Point<float> c, float r)
{
    juce::Path p;
    p.addEllipse (c.x - r, c.y - r, r * 2, r * 2);
    return p;
}

static void disc (juce::Graphics& g, juce::Point<float> c, float r, C top, C bottom)
{
    g.setGradientFill ({ top, c.x - r * 0.5f, c.y - r * 0.8f, bottom, c.x + r * 0.5f, c.y + r * 0.9f, false });
    g.fillPath (circle (c, r));
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                             float a0, float a1, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const C base (current->knob), accent (current->accent);
    const bool big = r > 45.0f;

    // Anillo de valor y marcas.
    const float ringR = r * 0.91f, width = juce::jmax (2.5f, r * 0.065f);
    const juce::PathStrokeType stroke (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path back, value;
    back.addCentredArc (c.x, c.y, ringR, ringR, 0, a0, a1, true);
    g.setColour (C (current->text).withAlpha (0.13f));
    g.strokePath (back, stroke);

    // En controles bipolares el arco nace en cero.
    const bool bipolar = slider.getMinimum() < 0 && slider.getMaximum() > 0 && slider.getMinimum() == -slider.getMaximum();
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    value.addCentredArc (c.x, c.y, ringR, ringR, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (accent);
    g.strokePath (value, stroke);

    // Sombra proyectada.
    const float body = r * 0.77f;
    juce::DropShadow (C (current->text).withAlpha (0.45f), juce::roundToInt (r * 0.24f) + 2,
                      { 0, juce::roundToInt (r * 0.13f) + 1 }).drawForPath (g, circle (c, body));

    // Falda con bisel y estrías.
    disc (g, c, body, base.brighter (0.8f), base.darker (0.55f));
    const int ridges = big ? 60 : 32;
    for (int i = 0; i < ridges; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * (float) i / (float) ridges;
        g.setColour (C (current->text).withAlpha (0.22f));
        g.drawLine ({ c.getPointOnCircumference (body * 0.84f, a), c.getPointOnCircumference (body * 0.97f, a) },
                    juce::jmax (1.0f, r * 0.018f));
    }

    // Tapa: borde hundido, cúpula y brillo.
    disc (g, c, body * 0.82f, base.darker (0.4f), base.brighter (0.9f));
    const float cap = body * 0.75f;
    g.setGradientFill ({ base.brighter (0.95f), c.x - cap * 0.4f, c.y - cap * 0.5f,
                         base.darker (0.22f), c.x + cap * 0.6f, c.y + cap * 0.85f, true });
    g.fillPath (circle (c, cap));

    juce::Path shine;
    shine.addCentredArc (c.x, c.y, cap * 0.92f, cap * 0.92f, 0, -1.5f, 0.15f, true);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.strokePath (shine, juce::PathStrokeType (juce::jmax (1.0f, r * 0.03f), juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    // Indicador grabado.
    const juce::Line<float> mark (c.getPointOnCircumference (cap * 0.42f, angle), c.getPointOnCircumference (cap * 0.82f, angle));
    const float mw = juce::jmax (2.5f, r * 0.07f);
    juce::Path needle;
    needle.startNewSubPath (mark.getStart());
    needle.lineTo (mark.getEnd());
    const juce::PathStrokeType round (mw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (juce::Colours::white);
    g.strokePath (needle, round, juce::AffineTransform::translation (0.8f, 1.2f));
    g.setColour (accent.darker (0.15f));
    g.strokePath (needle, round);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f, 3.0f);
    const bool pressed = down || b.getToggleState();
    const float radius = 8.0f;

    if (! pressed)
    {
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        juce::DropShadow (C (current->text).withAlpha (0.3f), 4, { 0, 2 }).drawForPath (g, p);
    }

    const C fill = over ? colour.brighter (0.08f) : colour;
    g.setGradientFill ({ pressed ? fill.darker (0.2f) : fill.brighter (0.5f), 0, r.getY(),
                         pressed ? fill : fill.darker (0.07f), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, radius);
    g.setColour (C (current->text).withAlpha (0.18f));
    g.drawRoundedRectangle (r, radius, 1.0f);
}

void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    juce::TextButton dummy;
    dummy.setBounds (0, 0, w, h);
    drawButtonBackground (g, dummy, C (current->panel), box.isMouseOver(), false);
    juce::Path arrow;
    const float cx = (float) w - 17.0f, cy = (float) h * 0.5f;
    arrow.addTriangle (cx - 4.5f, cy - 2.0f, cx + 4.5f, cy - 2.0f, cx, cy + 3.5f);
    g.setColour (C (current->accent));
    g.fillPath (arrow);
}

// Panel elevado.
static void card (juce::Graphics& g, juce::Rectangle<float> r, const Theme& t)
{
    juce::Path p;
    p.addRoundedRectangle (r, 14.0f);
    juce::DropShadow (C (t.text).withAlpha (0.25f), 12, { 0, 4 }).drawForPath (g, p);
    g.setGradientFill ({ C (t.panel).brighter (0.35f), 0, r.getY(), C (t.panel).darker (0.04f), 0, r.getBottom(), false });
    g.fillPath (p);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.7f), 13.5f, 1.2f);
}

// Pantalla hundida.
static void well (juce::Graphics& g, juce::Rectangle<float> r, const Theme& t)
{
    g.setColour (C (t.screen));
    g.fillRoundedRectangle (r, 9.0f);
    juce::Graphics::ScopedSaveState state (g);
    juce::Path clip;
    clip.addRoundedRectangle (r, 9.0f);
    g.reduceClipRegion (clip);
    g.setGradientFill ({ C (t.text).withAlpha (0.16f), 0, r.getY(), juce::Colours::transparentBlack, 0, r.getY() + 12.0f, false });
    g.fillRect (r.withHeight (12.0f));
    g.setColour (C (t.text).withAlpha (0.2f));
    g.drawRoundedRectangle (r, 9.0f, 1.0f);
}

ClipperEditor::ClipperEditor (ClipperProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);

    const char* ids[]   = { "drive", "softness", "ceiling", "output", "link", "transient", "sustain", "attack", "release" };
    const char* names[] = { "DRIVE", "SOFTNESS", "CEILING", "OUTPUT", "STEREO LINK", "TRANSIENT", "SUSTAIN", "ATTACK", "RELEASE" };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
        addAndMakeVisible (k.label);
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<SA> (proc.apvts, ids[i], k.slider);
        k.slider.setTextValueSuffix (" " + proc.apvts.getParameter (ids[i])->getLabel());
        k.slider.setNumDecimalPlacesToDisplay (i == 0 || i == 2 || i == 3 ? 2 : 1);
        k.slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (ids[i])->convertFrom0to1 (
                                                      proc.apvts.getParameter (ids[i])->getDefaultValue()));
        k.slider.sendLookAndFeelChange();
        k.slider.updateText();
    }

    const char* tIds[]   = { "drums", "match", "delta", "bypass" };
    const char* tNames[] = { "DRUM MODE", "MATCH", "DELTA", "BYPASS" };
    for (size_t i = 0; i < toggles.size(); ++i)
    {
        auto& t = toggles[i];
        t.button.setButtonText (tNames[i]);
        t.button.setClickingTogglesState (true);
        addAndMakeVisible (t.button);
        t.attachment = std::make_unique<BA> (proc.apvts, tIds[i], t.button);
    }

    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    mode.addItemList ({ "Hard", "Soft", "Round" }, 1);
    os.addItemList ({ "OS Auto", "OS Off", "OS 2x", "OS 4x", "OS 8x" }, 1);
    addAndMakeVisible (mode);
    addAndMakeVisible (os);
    modeAtt = std::make_unique<CA> (proc.apvts, "mode", mode);
    osAtt   = std::make_unique<CA> (proc.apvts, "os", os);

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
        swatches[i].setMouseCursor (juce::MouseCursor::PointingHandCursor);
        swatches[i].setAlpha (0.0f); // el círculo se dibuja en paint
        swatches[i].onClick = [this, i] { setTheme ((int) i); };
        addAndMakeVisible (swatches[i]);
    }

    setSize (920, 660);
    setTheme (proc.apvts.state.getProperty ("theme", 0));
    startTimerHz (30);
}

ClipperEditor::~ClipperEditor() { setLookAndFeel (nullptr); }

void ClipperEditor::setTheme (int i)
{
    themeIndex = juce::jlimit (0, (int) themes.size() - 1, i);
    proc.apvts.state.setProperty ("theme", themeIndex, nullptr); // se guarda con el proyecto
    look.apply (themes[(size_t) themeIndex]);
    sendLookAndFeelChange();
    repaint();
}

void ClipperEditor::timerCallback()
{
    const int saved = proc.apvts.state.getProperty ("theme", 0);
    if (saved != themeIndex) setTheme (saved);

    const auto r = proc.scopeFifo.read (proc.scopeFifo.getNumReady());
    auto add = [this] (int start, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            std::move (history.begin() + 1, history.end(), history.begin());
            history.back() = proc.scopeData[(size_t) (start + i)];
        }
    };
    add (r.startIndex1, r.blockSize1);
    add (r.startIndex2, r.blockSize2);

    // Los valores se mantienen como máximos hasta pulsar RESET MAX.
    shownIn   = juce::jmax (shownIn,   proc.inPeak.exchange (0));
    shownOut  = juce::jmax (shownOut,  proc.outPeak.exchange (0));
    shownTp   = juce::jmax (shownTp,   proc.truePeak.exchange (0));
    shownClip = juce::jmax (shownClip, proc.maxClipDb.exchange (0));
    repaint();
}

void ClipperEditor::paint (juce::Graphics& g)
{
    const auto& t = look.theme();
    const C bg (t.bg), text (t.text), accent (t.accent), wave (t.wave);

    g.setGradientFill ({ bg.brighter (0.15f), 0, 0, bg.darker (0.06f), 0, (float) getHeight(), false });
    g.fillAll();

    // Logo: destello de cuatro puntas.
    juce::Path star;
    const juce::Point<float> o (40.0f, 34.0f);
    star.startNewSubPath (o.x, o.y - 18);
    star.quadraticTo (o.x + 2, o.y - 2, o.x + 18, o.y);
    star.quadraticTo (o.x + 2, o.y + 2, o.x, o.y + 18);
    star.quadraticTo (o.x - 2, o.y + 2, o.x - 18, o.y);
    star.quadraticTo (o.x - 2, o.y - 2, o.x, o.y - 18);
    g.setColour (accent);
    g.fillPath (star);

    g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)).withExtraKerningFactor (0.08f));
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawText ("SUPER NOVA", 67, 18, 280, 34, juce::Justification::centredLeft);
    g.setColour (text);
    g.drawText ("SUPER NOVA", 66, 17, 280, 34, juce::Justification::centredLeft);

    // Muestras de tema.
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("TEMA", 338, 20, 46, 28, juce::Justification::centredRight);
    for (size_t i = 0; i < swatches.size(); ++i)
    {
        const auto r = swatches[i].getBounds().toFloat().reduced (4.0f);
        juce::Path p;
        p.addEllipse (r);
        juce::DropShadow (text.withAlpha (0.35f), 4, { 0, 2 }).drawForPath (g, p);
        g.setGradientFill ({ C (themes[i].swatch).brighter (0.3f), r.getX(), r.getY(),
                             C (themes[i].swatch).darker (0.1f), r.getRight(), r.getBottom(), false });
        g.fillPath (p);
        const bool on = (int) i == themeIndex;
        g.setColour (on ? text : juce::Colours::white);
        g.drawEllipse (r.expanded (on ? 2.5f : 0.0f), on ? 2.0f : 1.5f);
    }

    const juce::Rectangle<float> scope (20, 70, 644, 204), curve (678, 70, 222, 204),
                                 meters (20, 288, 880, 62), drumCard (20, 364, 222, 214),
                                 mainCard (256, 364, 488, 214), outCard (758, 364, 142, 214),
                                 bar (20, 592, 880, 52);
    for (auto r : { scope, curve, meters, drumCard, mainCard, outCard, bar })
        card (g, r, t);

    const float ceilDb = proc.apvts.getRawParameterValue ("ceiling")->load();
    const float ceil = juce::Decibels::decibelsToGain (ceilDb);

    // Osciloscopio: entrada con drive (tono claro) y salida (tono oscuro).
    const auto sw = scope.reduced (10.0f);
    well (g, sw, t);
    const auto s = sw.reduced (6.0f);
    const float mid = s.getCentreY(), half = s.getHeight() * 0.40f;
    auto yOf = [&] (float v) { return mid - juce::jlimit (-1.1f, 1.1f, v) * half; };
    g.setColour (text.withAlpha (0.09f));
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine ((int) (s.getX() + s.getWidth() * (float) i / 8.0f), s.getY(), s.getBottom());
    g.drawHorizontalLine ((int) mid, s.getX(), s.getRight());

    const float dx = s.getWidth() / (float) history.size();
    for (size_t i = 0; i < history.size(); ++i)
    {
        const float x = s.getX() + dx * (float) i;
        const auto& h = history[i];
        g.setColour (C (t.ghost));
        g.fillRect (x, yOf (h.preMax), dx, juce::jmax (1.0f, yOf (h.preMin) - yOf (h.preMax)));
        g.setColour (wave);
        g.fillRect (x, yOf (h.postMax), dx, juce::jmax (1.0f, yOf (h.postMin) - yOf (h.postMax)));
    }
    g.setColour (accent);
    const float dash[] = { 5.0f, 4.0f };
    for (float v : { ceil, -ceil })
        g.drawDashedLine ({ s.getX(), yOf (v), s.getRight(), yOf (v) }, dash, 2, 1.3f);
    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("PRE / POST", s.toNearestInt(), juce::Justification::topLeft);

    // Curva de transferencia.
    const auto cw = curve.reduced (10.0f);
    well (g, cw, t);
    g.setColour (text);
    g.drawText ("CURVA", cw.reduced (7.0f).toNearestInt(), juce::Justification::topLeft);
    const auto c = cw.reduced (12.0f);
    g.setColour (text.withAlpha (0.15f));
    g.drawHorizontalLine ((int) c.getCentreY(), c.getX(), c.getRight());
    g.drawVerticalLine ((int) c.getCentreX(), c.getY(), c.getBottom());
    const float soft = proc.apvts.getRawParameterValue ("softness")->load() * 0.01f;
    const int m = (int) proc.apvts.getRawParameterValue ("mode")->load();
    juce::Path path;
    for (int i = 0; i <= 200; ++i)
    {
        const float in = -1.6f + 3.2f * (float) i / 200.0f;
        const float out = dsp_core::shape (in, soft, m);
        const juce::Point<float> pt (c.getX() + c.getWidth() * (float) i / 200.0f,
                                     c.getCentreY() - out * c.getHeight() * 0.42f);
        if (i == 0) path.startNewSubPath (pt); else path.lineTo (pt);
    }
    g.setColour (accent.withAlpha (0.2f));
    g.strokePath (path, juce::PathStrokeType (8.0f));
    g.setColour (accent);
    g.strokePath (path, juce::PathStrokeType (2.8f));

    auto db = [] (float v) { return v < 1.0e-5f ? juce::String ("-inf") : juce::String (juce::Decibels::gainToDecibels (v), 1); };
    const juce::String titles[] = { "INPUT PEAK (dBFS)", "OUTPUT PEAK (dBFS)", "TRUE PEAK EST. (dBTP)", "CLIP MAX (dB)" };
    const juce::String values[] = { db (shownIn), db (shownOut), db (shownTp), juce::String (shownClip, 1) };
    for (int i = 0; i < 4; ++i)
    {
        const juce::Rectangle<int> cell (28 + i * 216, 294, 208, 50);
        well (g, cell.toFloat().reduced (2.0f, 0.0f), t);
        g.setColour (text);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (titles[i], cell.withTrimmedTop (4).withHeight (16), juce::Justification::centred);
        g.setColour (wave);
        g.setFont (juce::FontOptions (21.0f, juce::Font::bold));
        g.drawText (values[i], cell.withTrimmedTop (20), juce::Justification::centred);
    }

    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("SCOPE SPEED", 34, 603, 90, 30, juce::Justification::centredLeft);
}

void ClipperEditor::resized()
{
    auto knob = [this] (size_t i, int x, int y, int w, int h)
    {
        knobs[i].label.setBounds (x, y, w, 18);
        knobs[i].slider.setBounds (x, y + 18, w, h - 18);
    };

    for (int i = 0; i < 6; ++i)
        swatches[(size_t) i].setBounds (390 + i * 34, 18, 32, 32);

    mode.setBounds (660, 17, 112, 34);
    os.setBounds (782, 17, 118, 34);

    toggles[0].button.setBounds (30, 371, 202, 32);
    knob (5, 30, 404, 100, 86);  knob (7, 132, 404, 100, 86);
    knob (6, 30, 489, 100, 86);  knob (8, 132, 489, 100, 86);

    knob (1, 262, 386, 144, 172);
    knob (0, 404, 368, 210, 208);
    knob (4, 620, 408, 114, 126);
    knob (2, 772, 370, 114, 102);
    knob (3, 772, 474, 114, 102);

    speed.setBounds (122, 606, 140, 24);
    toggles[1].button.setBounds (486, 599, 90, 38);
    toggles[2].button.setBounds (584, 599, 90, 38);
    resetButton.setBounds (682, 599, 106, 38);
    toggles[3].button.setBounds (796, 599, 94, 38);
}
