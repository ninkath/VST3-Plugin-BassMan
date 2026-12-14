#include "BassComponents.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr float scaleTop = 1.4125f;   // +3 VU in voltage terms
    constexpr float halfSweep = 0.82f;    // radians either side of centre
    constexpr float referenceDbfs = -18.0f;
    const Colour ink { 0xff1d1912 };
    const Colour vuRed { 0xffc12a1e };
}

//==============================================================================
Rectangle<float> BassVU::faceArea() const
{
    auto b = getLocalBounds().toFloat();
    return b.reduced (b.getWidth() * 0.05f, b.getHeight() * 0.08f);
}

float BassVU::radius() const { return faceArea().getWidth() * 0.5f; }

Point<float> BassVU::pivot() const
{
    const auto f = faceArea();
    return { f.getCentreX(), f.getY() + f.getHeight() * 0.28f + radius() };
}

float BassVU::positionForVU (float vu) { return std::pow (10.0f, vu / 20.0f) / scaleTop; }
float BassVU::angleFor (float p)       { return -halfSweep + 2.0f * halfSweep * p; }

void BassVU::update (bool showGr, float level, float grDb, float dt)
{
    float target;
    if (showGr)
        target = positionForVU (-jmax (0.0f, grDb));            // rests at 0 VU, falls with gain reduction
    else
        target = level * MathConstants<float>::halfPi / Decibels::decibelsToGain (referenceDbfs) / scaleTop;
    target = jlimit (0.0f, 1.12f, target);

    if (showGr != grMode) { grMode = showGr; face = {}; }

    constexpr float omega = 13.42f, zeta = 0.81f;
    const int steps = 10;
    const float h = jlimit (0.0f, 0.1f, dt) / (float) steps;
    for (int i = 0; i < steps; ++i)
    {
        vel += (omega * omega * (target - pos) - 2.0f * zeta * omega * vel) * h;
        pos += vel * h;
    }
    if (pos < -0.02f) { pos = -0.02f; vel = 0.0f; }
    if (pos >  1.13f) { pos =  1.13f; vel = 0.0f; }
    repaint();
}

void BassVU::renderStatic()
{
    face = Image (Image::ARGB, getWidth() * 2, getHeight() * 2, true);
    Graphics g (face);
    g.addTransform (AffineTransform::scale (2.0f));

    const auto b = getLocalBounds().toFloat();
    const auto f = faceArea();

    // Bezel: black with a thin satin edge
    g.setGradientFill (ColourGradient (Colour (0xff2b2b2d), 0.0f, b.getY(), Colour (0xff050505), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (Colour (0xff6a6a6a));
    g.drawRoundedRectangle (b.reduced (1.0f), 8.0f, 1.0f);

    // Backlit cream face
    g.setGradientFill (ColourGradient (Colour (0xfff8efd6), f.getCentreX(), f.getBottom(),
                                       Colour (0xffd8c9a2), f.getCentreX(), f.getY() - f.getHeight() * 0.4f, true));
    g.fillRoundedRectangle (f, 4.0f);

    const auto pv = pivot();
    const float R = radius();
    auto onArc = [pv] (float a, float r) { return Point<float> (pv.x + r * std::sin (a), pv.y - r * std::cos (a)); };

    {
        const float a20 = angleFor (positionForVU (-20.0f)), a0 = angleFor (positionForVU (0.0f)), a3 = angleFor (1.0f);
        Path black, red, band;
        black.addCentredArc (pv.x, pv.y, R, R, 0.0f, a20, a0, true);
        red.addCentredArc (pv.x, pv.y, R, R, 0.0f, a0, a3, true);
        band.addCentredArc (pv.x, pv.y, R + 3.0f, R + 3.0f, 0.0f, a0, a3, true);
        g.setColour (ink);
        g.strokePath (black, PathStrokeType (1.5f));
        g.setColour (vuRed);
        g.strokePath (band, PathStrokeType (6.0f));
        g.strokePath (red, PathStrokeType (1.5f));
    }

    struct Mark { float vu; const char* t; };
    const Mark marks[] = { { -20, "20" }, { -10, "10" }, { -7, "7" }, { -5, "5" }, { -3, "3" }, { -2, "2" }, { -1, "1" },
                           { 0, "0" }, { 1, "1" }, { 2, "2" }, { 3, "3" } };
    const float fontH = jmax (9.0f, f.getHeight() * 0.1f);
    g.setFont (BassColours::font (fontH));
    for (const auto& m : marks)
    {
        const float a = angleFor (positionForVU (m.vu));
        g.setColour (m.vu > 0 ? vuRed : ink);
        g.drawLine (Line<float> (onArc (a, R), onArc (a, R + 9.0f)), 1.5f);
        g.drawText (m.t, Rectangle<float> (fontH * 2.0f, fontH).withCentre (onArc (a, R + 9.0f + fontH * 0.75f)), Justification::centred, false);
    }
    for (float vu : { -15.0f, -6.0f, -4.0f, -0.5f, 0.5f })
    {
        const float a = angleFor (positionForVU (vu));
        g.setColour (vu > 0 ? vuRed : ink);
        g.drawLine (Line<float> (onArc (a, R), onArc (a, R + 5.0f)), 1.0f);
    }

    g.setColour (ink);
    g.setFont (BassColours::font (f.getHeight() * 0.18f));
    g.drawText ("VU", Rectangle<float> (f.getWidth(), f.getHeight() * 0.2f).withCentre ({ f.getCentreX(), f.getY() + f.getHeight() * 0.58f }),
                Justification::centred, false);
    g.setFont (BassColours::font (f.getHeight() * 0.075f));
    g.drawText (grMode ? "GAIN REDUCTION" : "OUTPUT", Rectangle<float> (f.getWidth(), f.getHeight() * 0.1f)
                    .withCentre ({ f.getCentreX(), f.getY() + f.getHeight() * 0.71f }), Justification::centred, false);
}

void BassVU::paint (Graphics& g)
{
    if (face.isNull())
        renderStatic();
    g.drawImage (face, getLocalBounds().toFloat());

    const auto f = faceArea();
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (f.toNearestInt());
        const auto pv = pivot();
        const float a = angleFor (pos), R = radius();
        const Point<float> tip  { pv.x + (R + 12.0f) * std::sin (a), pv.y - (R + 12.0f) * std::cos (a) };
        const Point<float> base { pv.x + R * 0.3f * std::sin (a), pv.y - R * 0.3f * std::cos (a) };
        g.setColour (Colours::black.withAlpha (0.18f));
        g.drawLine (Line<float> (base.translated (2.5f, 3.0f), tip.translated (2.5f, 3.0f)), 2.0f);
        g.setColour (Colour (0xff111111));
        g.drawLine (Line<float> (base, tip), 1.7f);
    }

    // Lower cover over the needle pivot, glass sheen, inner shadow
    auto cover = f.withTop (f.getBottom() - f.getHeight() * 0.16f);
    g.setGradientFill (ColourGradient (Colour (0xff2e2e2e), 0.0f, cover.getY(), Colour (0xff0e0e0e), 0.0f, cover.getBottom(), false));
    g.fillRect (cover);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.12f), f.getX(), f.getY(),
                                       Colours::transparentWhite, f.getX() + f.getWidth() * 0.5f, f.getBottom(), false));
    g.fillRoundedRectangle (f, 4.0f);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (f, 4.0f, 2.0f);
}

//==============================================================================
PushButton::PushButton (RangedAudioParameter& p, StringArray l)
    : attachment (p, [this] (float v)
                  {
                      on = v > 0.5f;
                      repaint();
                      if (onChange) onChange();
                  }),
      legends (std::move (l))
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void PushButton::mouseDown (const MouseEvent&)
{
    pressed = true;
    attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

void PushButton::mouseUp (const MouseEvent&)
{
    pressed = false;
    repaint();
}

void PushButton::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    const bool twoLegends = legends.size() == 2;

    // LED: lit when on (on/off buttons) or when the second legend is active (two-state buttons)
    const auto led = Rectangle<float> (9.0f, 9.0f).withCentre ({ b.getCentreX(), b.getY() + 6.0f });
    if (twoLegends)
    {
        // no LED: the lit legend shows the state
    }
    else if (on)
    {
        g.setColour (BassColours::ledAmber.withAlpha (0.35f * alpha));
        g.fillEllipse (led.expanded (5.0f));
        g.setColour (BassColours::ledAmber.withAlpha (alpha));
    }
    if (! twoLegends)
    {
        if (! on)
            g.setColour (Colour (0xff3a2a12).withAlpha (alpha));
        g.fillEllipse (led);
    }

    // Button cap
    const float r = 15.0f;
    const auto c = Point<float> (b.getCentreX(), b.getY() + 34.0f + (pressed ? 1.0f : 0.0f));
    g.setColour (Colours::black.withAlpha (0.7f * alpha));
    g.fillEllipse (Rectangle<float> (r * 2.0f + 6.0f, r * 2.0f + 6.0f).withCentre (c.translated (0.0f, 1.0f)));
    g.setColour (Colour (0xff5a5a5a).withAlpha (alpha));
    g.fillEllipse (Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c));
    g.setGradientFill (ColourGradient (Colour (0xff333335).withAlpha (alpha), c.x, c.y - r,
                                       Colour (0xff070707).withAlpha (alpha), c.x, c.y + r, false));
    g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    g.setColour (Colours::white.withAlpha (0.12f * alpha));
    g.drawEllipse (Rectangle<float> (r * 1.4f, r * 1.4f).withCentre (c.translated (0.0f, -1.0f)), 1.0f);

    // Legends
    g.setFont (BassColours::font (10.5f));
    const float ly = b.getY() + 58.0f;
    if (twoLegends)
    {
        const auto left = Rectangle<float> (b.getX(), ly, b.getWidth() * 0.5f, 13.0f);
        const auto right = left.withX (b.getCentreX());
        g.setColour ((! on ? BassColours::accent : BassColours::inkDim).withAlpha (alpha));
        g.drawText (legends[0], left, Justification::centred, false);
        g.setColour ((on ? BassColours::accent : BassColours::inkDim).withAlpha (alpha));
        g.drawText (legends[1], right, Justification::centred, false);
    }
    else if (legends.size() == 1)
    {
        g.setColour (BassColours::ink.withAlpha (0.8f * alpha));
        g.drawText (legends[0], Rectangle<float> (b.getX(), ly, b.getWidth(), 13.0f), Justification::centred, false);
    }
}

//==============================================================================
RockerSwitch::RockerSwitch (RangedAudioParameter& p)
    : attachment (p, [this] (float v)
                  {
                      powered = v < 0.5f;   // bypass parameter: 0 = powered
                      repaint();
                      if (onChange) onChange();
                  })
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void RockerSwitch::mouseDown (const MouseEvent&)
{
    attachment.setValueAsCompleteGesture (powered ? 1.0f : 0.0f);
}

void RockerSwitch::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);

    // Chrome-edged bezel
    g.setGradientFill (ColourGradient (Colour (0xffbdbdbd), b.getX(), b.getY(), Colour (0xff3a3a3a), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 8.0f);
    const auto well = b.reduced (5.0f);
    g.setColour (Colour (0xff050505));
    g.fillRoundedRectangle (well, 6.0f);

    // Rocker: the pressed half is darker
    const auto rocker = well.reduced (4.0f);
    const auto top = rocker.withHeight (rocker.getHeight() * 0.5f);
    const auto bottom = top.withY (top.getBottom());
    g.setGradientFill (ColourGradient (Colour (powered ? 0xff1a1a1a : 0xff3a3a3c), 0.0f, top.getY(),
                                       Colour (powered ? 0xff101010 : 0xff202022), 0.0f, top.getBottom(), false));
    g.fillRoundedRectangle (top, 4.0f);
    g.setGradientFill (ColourGradient (Colour (powered ? 0xff3a3a3c : 0xff1a1a1a), 0.0f, bottom.getY(),
                                       Colour (powered ? 0xff222224 : 0xff0e0e0e), 0.0f, bottom.getBottom(), false));
    g.fillRoundedRectangle (bottom, 4.0f);
    g.setColour (Colours::black);
    g.drawLine (rocker.getX() + 3.0f, top.getBottom(), rocker.getRight() - 3.0f, top.getBottom(), 1.2f);

    // O and I symbols
    g.setColour (BassColours::ink.withAlpha (0.85f));
    g.drawEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (top.getCentre()), 1.6f);
    g.fillRect (Rectangle<float> (2.2f, 13.0f).withCentre (bottom.getCentre()));
}
