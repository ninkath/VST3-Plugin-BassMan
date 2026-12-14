#include "PluginEditor.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr float pi = MathConstants<float>::pi;
    constexpr float knobStart = pi * 1.25f, knobEnd = pi * 2.75f;

    Point<float> polar (Point<float> c, float angle, float r) { return { c.x + r * std::sin (angle), c.y - r * std::cos (angle) }; }

    // Layout (design pixels)
    const Rectangle<int> vuBounds { 40, 34, 300, 200 };
    const Point<float> programCentre { 640.0f, 146.0f };
    constexpr float programSize = 116.0f;
    constexpr float knobRowY = 374.0f, knobSize = 82.0f, titleY = 296.0f;
    constexpr float buttonTop = 318.0f;
    const Point<float> compLed { 862.0f, 200.0f }, powerLed { 952.0f, 200.0f };
    constexpr float bracketY = 462.0f, manualX0 = 686.0f, manualX1 = 1160.0f;

    void drawScrew (Graphics& g, Point<float> c)
    {
        const float r = 8.0f;
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillEllipse (Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c.translated (0.5f, 1.0f)));
        g.setGradientFill (ColourGradient (Colour (0xff6a6a6c), c.x - r * 0.6f, c.y - r * 0.8f, Colour (0xff141414), c.x + r, c.y + r, true));
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        Path hex;
        hex.addPolygon (c, 6, r * 0.45f, 0.3f);
        g.setColour (Colour (0xff050505));
        g.fillPath (hex);
    }
}

//==============================================================================
BassPanel::BassPanel (BassManProcessor& p) : processor (p)
{
    setLookAndFeel (&lookAndFeel);

    addKnob (input,     ParamIDs::input,     "INPUT GAIN",   "How hard the bass hits the valve and the compressor", false);
    addKnob (makeup,    ParamIDs::makeup,    "GAIN MAKE-UP", "Gain after the compressor", false);
    addKnob (output,    ParamIDs::output,    "OUTPUT GAIN",  "Final output level", false);
    addKnob (threshold, ParamIDs::threshold, "THRESHOLD",    "Compressor threshold (MANUAL only)", true);
    addKnob (ratio,     ParamIDs::ratio,     "RATIO",        "Compressor ratio (MANUAL only)", true);
    addKnob (programKnob, ParamIDs::program, "PROGRAM",      "Bass compressor programs, or MANUAL", false);
    programKnob.slider.setMouseDragSensitivity (180);
    programKnob.slider.setPopupDisplayEnabled (false, false, nullptr);

    // Scale legends: positions come from the parameters' own ranges
    auto at = [this] (const char* id, float v) { return processor.apvts.getParameter (id)->convertTo0to1 (v); };
    input.scale     = { { at (ParamIDs::input, -12.0f), "-12" }, { at (ParamIDs::input, 0.0f), "0" }, { at (ParamIDs::input, 12.0f), "+12" }, { at (ParamIDs::input, 24.0f), "+24" } };
    makeup.scale    = { { 0.0f, "0" }, { 0.5f, "+10" }, { 1.0f, "+20" } };
    output.scale    = { { 0.0f, "-24" }, { at (ParamIDs::output, 0.0f), "0" }, { 1.0f, "+15" } };
    threshold.scale = { { 0.0f, "-40" }, { at (ParamIDs::threshold, -20.0f), "-20" }, { 1.0f, "-5" } };
    ratio.scale     = { { 0.0f, "1.5" }, { at (ParamIDs::ratio, 4.0f), "4" }, { at (ParamIDs::ratio, 10.0f), "10" }, { 1.0f, "30" } };

    auto& ap = processor.apvts;
    compOn  = std::make_unique<PushButton> (*ap.getParameter (ParamIDs::compOn),  StringArray { "ON" });
    hpf     = std::make_unique<PushButton> (*ap.getParameter (ParamIDs::hpf),     StringArray { "35 Hz" });
    meter   = std::make_unique<PushButton> (*ap.getParameter (ParamIDs::meter),   StringArray { "OUT", "GR" });
    knee    = std::make_unique<PushButton> (*ap.getParameter (ParamIDs::knee),    StringArray { "HARD", "SOFT" });
    attack  = std::make_unique<PushButton> (*ap.getParameter (ParamIDs::attack),  StringArray { "SLOW", "FAST" });
    release = std::make_unique<PushButton> (*ap.getParameter (ParamIDs::release), StringArray { "SLOW", "FAST" });
    power   = std::make_unique<RockerSwitch> (*ap.getParameter (ParamIDs::bypass));

    compOn->setTooltip ("Compressor in or out");
    hpf->setTooltip ("Rumble filter at 35 Hz");
    meter->setTooltip ("VU shows output level or gain reduction");
    knee->setTooltip ("Knee (MANUAL only)");
    attack->setTooltip ("Attack: slow 20 ms, fast 2 ms (MANUAL only)");
    release->setTooltip ("Release: slow 600 ms, fast 100 ms (MANUAL only)");
    power->setTooltip ("POWER: off bypasses the unit (same as the host's bypass)");

    for (auto* c : std::initializer_list<Component*> { compOn.get(), hpf.get(), meter.get(), knee.get(), attack.get(), release.get(), power.get() })
        addAndMakeVisible (c);
    addAndMakeVisible (vu);

    compOn->onChange = [this] { repaint(); };
    power->onChange  = [this] { repaint(); };
    programKnob.slider.onValueChange = [this] { updateManualState(); };
    updateManualState();
}

BassPanel::~BassPanel()
{
    setLookAndFeel (nullptr);
}

void BassPanel::addKnob (Knob& k, const char* paramID, const String& title, const String& tooltip, bool manual)
{
    k.title = title;
    k.manual = manual;
    auto& s = k.slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (knobStart, knobEnd, true);
    s.setMouseDragSensitivity (240);
    s.setPopupDisplayEnabled (true, true, this);
    s.setTooltip (tooltip);
    s.setTitle (title);
    addAndMakeVisible (s);

    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramID, s);
    if (auto* param = processor.apvts.getParameter (paramID))
        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void BassPanel::updateManualState()
{
    const bool manual = roundToInt (programKnob.slider.getValue()) == BassEngine::manualProgram;
    if (manual == manualMode && background.isValid())
        return;

    manualMode = manual;
    for (auto* c : std::initializer_list<Component*> { &threshold.slider, &ratio.slider, knee.get(), attack.get(), release.get() })
    {
        c->setEnabled (manual);
        c->repaint();
    }
    repaint();
}

void BassPanel::resized()
{
    auto place = [] (Slider& s, float cx, float cy, float d) { s.setBounds (Rectangle<float> (d, d).withCentre ({ cx, cy }).toNearestInt()); };

    vu.setBounds (vuBounds);
    place (programKnob.slider, programCentre.x, programCentre.y, programSize);

    place (input.slider,     100.0f, knobRowY, knobSize);
    place (makeup.slider,    225.0f, knobRowY, knobSize);
    place (output.slider,    350.0f, knobRowY, knobSize);
    place (threshold.slider, 735.0f, knobRowY, knobSize);
    place (ratio.slider,     855.0f, knobRowY, knobSize);

    auto button = [] (PushButton& b, float cx) { b.setBounds (Rectangle<float> (78.0f, 76.0f).withCentre ({ cx, buttonTop + 38.0f }).toNearestInt()); };
    button (*compOn, 460.0f);
    button (*hpf,    535.0f);
    button (*meter,  610.0f);
    button (*knee,    960.0f);
    button (*attack, 1040.0f);
    button (*release, 1120.0f);

    power->setBounds (1060, 164, 84, 76);
    background = {};
}

void BassPanel::drawKnobLegend (Graphics& g, const Knob& k, bool dim) const
{
    const auto b = k.slider.getBounds().toFloat();
    const auto c = b.getCentre();
    const float R = b.getWidth() * 0.5f;
    const float a = dim ? 0.35f : 1.0f;

    g.setColour (BassColours::ink.withAlpha (a));
    g.setFont (BassColours::font (14.0f));
    g.drawText (k.title, Rectangle<float> (150.0f, 18.0f).withCentre ({ c.x, titleY }), Justification::centred, false);

    for (int i = 0; i <= 20; ++i)
    {
        const float ang = knobStart + (knobEnd - knobStart) * (float) i / 20.0f;
        g.setColour (BassColours::ink.withAlpha ((i % 5 == 0 ? 0.75f : 0.35f) * a));
        g.drawLine (Line<float> (polar (c, ang, R * 1.04f), polar (c, ang, R * (i % 5 == 0 ? 1.13f : 1.09f))), 1.1f);
    }

    g.setFont (BassColours::font (10.5f));
    g.setColour (BassColours::ink.withAlpha (0.85f * a));
    for (const auto& [pos, text] : k.scale)
    {
        const float ang = knobStart + pos * (knobEnd - knobStart);
        g.drawText (text, Rectangle<float> (34.0f, 12.0f).withCentre (polar (c, ang, R * 1.3f + 4.0f)), Justification::centred, false);
    }
}

void BassPanel::renderStatic()
{
    const int W = designWidth * 2, H = designHeight * 2;
    background = Image (Image::ARGB, W, H, true);

    // Black anodised plate with a fine horizontal grain
    {
        Image::BitmapData px (background, Image::BitmapData::writeOnly);
        Random rng (8);
        std::vector<float> rows ((size_t) H);
        for (auto& r : rows) r = rng.nextFloat() - 0.5f;
        for (int y = 0; y < H; ++y)
        {
            const auto base = BassColours::panelTop.interpolatedWith (BassColours::panelBottom, (float) y / (float) H);
            for (int x = 0; x < W; ++x)
            {
                const float n = 0.03f * rows[(size_t) y] + 0.02f * (rng.nextFloat() - 0.5f);
                px.setPixelColour (x, y, n >= 0 ? base.brighter (n * 4.0f) : base.darker (-n * 2.0f));
            }
        }
    }

    Graphics g (background);
    g.addTransform (AffineTransform::scale (2.0f));
    const auto b = getLocalBounds().toFloat();

    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (b.reduced (1.0f), 10.0f, 1.5f);
    g.setColour (Colours::black);
    g.drawRoundedRectangle (b.reduced (3.0f), 9.0f, 1.0f);

    for (auto p : { Point<float> { 18.0f, 18.0f }, Point<float> { b.getRight() - 18.0f, 18.0f },
                    Point<float> { 18.0f, b.getBottom() - 18.0f }, Point<float> { b.getRight() - 18.0f, b.getBottom() - 18.0f } })
        drawScrew (g, p);

    // Wordmark
    {
        const auto area = Rectangle<float> (790.0f, 30.0f, 400.0f, 76.0f);
        g.setFont (BassColours::font (72.0f));
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawText ("BASS MAN", area.translated (0.0f, 3.0f), Justification::centredRight, false);
        g.setColour (BassColours::ink);
        g.drawText ("BASS MAN", area, Justification::centredRight, false);

        g.setColour (BassColours::accent);
        g.fillRect (Rectangle<float> (900.0f, 110.0f, 290.0f, 4.0f));
        g.setColour (BassColours::ink.withAlpha (0.75f));
        g.setFont (BassColours::font (13.0f));
        g.drawText (String::fromUTF8 ("VALVE BASS PREAMP  \xc2\xb7  COMPRESSOR"), Rectangle<float> (790.0f, 120.0f, 400.0f, 18.0f),
                    Justification::centredRight, false);
    }

    // LED captions
    g.setFont (BassColours::font (12.0f));
    g.setColour (BassColours::ink);
    g.drawText ("COMP", Rectangle<float> (90.0f, 14.0f).withCentre (compLed.translated (0.0f, -22.0f)), Justification::centred, false);
    g.drawText ("POWER", Rectangle<float> (90.0f, 14.0f).withCentre (powerLed.translated (0.0f, -22.0f)), Justification::centred, false);
    for (auto led : { compLed, powerLed })
    {
        g.setColour (Colour (0xff4a4a4a));
        g.fillEllipse (Rectangle<float> (18.0f, 18.0f).withCentre (led));
    }

    // Program selector legends, one per detent
    {
        const int n = BassEngine::manualProgram + 1;
        const float R = programSize * 0.5f;
        g.setFont (BassColours::font (12.0f));
        for (int i = 0; i < n; ++i)
        {
            const float ang = knobStart + (knobEnd - knobStart) * (float) i / (float) (n - 1);
            const auto p = polar (programCentre, ang, R * 1.42f + 12.0f);
            const String name = i == BassEngine::manualProgram ? "MANUAL" : String (BassEngine::getPrograms()[(size_t) i].name).toUpperCase();
            const float s = std::sin (ang);
            const auto just = std::abs (s) < 0.2f ? Justification::centred : (s < 0.0f ? Justification::centredRight : Justification::centredLeft);
            auto box = Rectangle<float> (92.0f, 14.0f).withCentre (p);
            if (just == Justification::centredRight) box = box.withRightX (p.x + 16.0f);
            if (just == Justification::centredLeft)  box = box.withX (p.x - 16.0f);

            g.setColour (i == BassEngine::manualProgram ? BassColours::accent : BassColours::ink);
            g.drawText (name, box, just, false);
            g.setColour (BassColours::ink.withAlpha (0.8f));
            g.drawLine (Line<float> (polar (programCentre, ang, R * 1.05f), polar (programCentre, ang, R * 1.2f)), 1.6f);
        }
        g.setColour (BassColours::ink);
        g.setFont (BassColours::font (16.0f));
        g.drawText ("PROGRAM", Rectangle<float> (140.0f, 20.0f).withCentre (programCentre.translated (0.0f, R + 44.0f)), Justification::centred, false);
    }

    // Divider between the top section and the control row
    g.setColour (Colours::black.withAlpha (0.7f));
    g.fillRect (Rectangle<float> (30.0f, 262.0f, b.getWidth() - 60.0f, 1.5f));
    g.setColour (Colours::white.withAlpha (0.06f));
    g.fillRect (Rectangle<float> (30.0f, 263.5f, b.getWidth() - 60.0f, 1.0f));

    // Knob legends that never dim
    drawKnobLegend (g, input, false);
    drawKnobLegend (g, makeup, false);
    drawKnobLegend (g, output, false);

    g.setColour (BassColours::ink);
    g.setFont (BassColours::font (14.0f));
    for (auto [t, x] : { std::pair<const char*, float> { "COMP", 460.0f }, { "HPF", 535.0f }, { "METER", 610.0f } })
        g.drawText (t, Rectangle<float> (90.0f, 18.0f).withCentre ({ x, titleY }), Justification::centred, false);
}

void BassPanel::paint (Graphics& g)
{
    if (background.isNull())
        renderStatic();
    g.drawImage (background, getLocalBounds().toFloat());

    // Manual group: legends dim when a program is selected
    const bool dim = ! manualMode;
    drawKnobLegend (g, threshold, dim);
    drawKnobLegend (g, ratio, dim);
    g.setFont (BassColours::font (14.0f));
    g.setColour (BassColours::ink.withAlpha (dim ? 0.35f : 1.0f));
    for (auto [t, x] : { std::pair<const char*, float> { "KNEE", 960.0f }, { "ATTACK", 1040.0f }, { "RELEASE", 1120.0f } })
        g.drawText (t, Rectangle<float> (90.0f, 18.0f).withCentre ({ x, titleY }), Justification::centred, false);

    // MANUAL bracket under the group
    g.setColour ((dim ? BassColours::inkDim : BassColours::accent).withAlpha (dim ? 0.6f : 1.0f));
    g.drawLine (manualX0, bracketY - 10.0f, manualX0, bracketY, 1.4f);
    g.drawLine (manualX1, bracketY - 10.0f, manualX1, bracketY, 1.4f);
    const float mid = (manualX0 + manualX1) * 0.5f;
    g.drawLine (manualX0, bracketY, mid - 44.0f, bracketY, 1.4f);
    g.drawLine (mid + 44.0f, bracketY, manualX1, bracketY, 1.4f);
    g.setFont (BassColours::font (13.0f));
    g.drawText ("MANUAL", Rectangle<float> (88.0f, 16.0f).withCentre ({ mid, bracketY }), Justification::centred, false);

    // Status LEDs
    auto led = [&g] (Point<float> c, bool lit, Colour col)
    {
        if (lit)
        {
            g.setGradientFill (ColourGradient (col.withAlpha (0.5f), c.x, c.y, col.withAlpha (0.0f), c.x + 18.0f, c.y, true));
            g.fillEllipse (Rectangle<float> (36.0f, 36.0f).withCentre (c));
        }
        g.setGradientFill (ColourGradient (lit ? col.brighter (0.6f) : col.darker (2.5f), c.x - 2.0f, c.y - 2.0f,
                                           lit ? col : col.darker (3.5f), c.x + 6.0f, c.y + 6.0f, true));
        g.fillEllipse (Rectangle<float> (13.0f, 13.0f).withCentre (c));
    };
    const bool powered = power->isPowered();
    led (compLed, powered && compOn->isOn(), BassColours::ledAmber);
    led (powerLed, powered, BassColours::ledRed);
}

void BassPanel::tick (float dt)
{
    const auto& e = processor.getEngine();
    vu.update (meter->isOn(), e.getOutputLevel(), e.getGainReductionDb(), dt);
    updateManualState();
}

//==============================================================================
BassManEditor::BassManEditor (BassManProcessor& p)
    : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, BassPanel::designWidth, BassPanel::designHeight);

    setResizable (true, false);
    setResizeLimits (BassPanel::designWidth / 2, BassPanel::designHeight / 2, BassPanel::designWidth * 2, BassPanel::designHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) BassPanel::designWidth / (double) BassPanel::designHeight);
    setSize (BassPanel::designWidth * 9 / 10, BassPanel::designHeight * 9 / 10);

    lastTick = Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

void BassManEditor::paint (Graphics& g)
{
    g.fillAll (BassColours::panelBottom);
}

void BassManEditor::resized()
{
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) BassPanel::designWidth));
}

void BassManEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = (float) ((now - lastTick) * 0.001);
    lastTick = now;
    panel.tick (dt);
}
